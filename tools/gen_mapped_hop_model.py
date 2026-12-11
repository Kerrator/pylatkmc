#!/usr/bin/env python3
"""Generate proclist.{c,h} for a model whose hop families map to mover species explicitly.

``pylatkmc-gen build`` emits diffusion hops for mover ``'Ni'`` only (``translate_all``
default) and dissolution for every occupied species. Dealloying models need every
species to hop and only the less-noble species to dissolve, so they are generated
here instead, from the same library calls the Pub 3 / Pub 4 drivers
(``auag_generate.py``, ``tier1_generate.py``) use:

* each ``--hop FAMILY=SP[,SP...]`` translates ``FAMILY`` over all 12 FCC 1NN
  directions once per listed mover, in the order given. Listing several movers
  under one family gives them the same barrier table (a shared hop rate).
* dissolution Processes are kept for the ``--dissolver`` species only.
* an enabled ``[exchange]`` section appends the place-exchange family
  (``pylatkmc.exchange``) after dissolution; specs without one are unchanged.
* ``proclist.h`` gets the Process list, so it carries the observation channel
  table and, when the spec gates hops, the landing-site macro.
* each mover gets exactly one hop family, and every non-Vacant species must get one
  (so propensities never add across families and no species is silently frozen).
* the "Regenerate with" line of both files names this command, not ``pylatkmc-gen``
  (which skips unknown families such as ``hop_ni``, emitting no hops, and lets
  every species dissolve). Both files are rendered before either is written.

Examples::

    # shared hop rate: Ni and Fe both use the Ni table; only Fe dissolves
    python tools/gen_mapped_hop_model.py models/nife_sharedhop/nife_sharedhop.kmcspec.toml \\
        --hop hop_ni=Ni,Fe --dissolver Fe
    # species-split hops (tier1_nife_w9): Fe uses hop_fe, Ni uses hop_ni
    python tools/gen_mapped_hop_model.py <spec> --hop hop_fe=Fe --hop hop_ni=Ni --dissolver Fe
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from pylatkmc import codegen, loader
from pylatkmc.exchange import translate_exchange_family
from pylatkmc.translator import BULK_1NN_DIRS, load_family_rate_table, translate_simple_hop_family


def _parse_hop(arg: str) -> tuple[str, list[str]]:
    family, sep, movers = arg.partition("=")
    species = [s.strip() for s in movers.split(",") if s.strip()]
    if not sep or not family.strip() or not species:
        raise argparse.ArgumentTypeError(f"--hop expects FAMILY=SP[,SP...], got {arg!r}")
    return family.strip(), species


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("spec", type=Path)
    ap.add_argument("--hop", type=_parse_hop, action="append", required=True)
    ap.add_argument("--dissolver", required=True)
    ap.add_argument("--out", type=Path, default=None, help="default: <spec_dir>/generated")
    args = ap.parse_args(argv)

    spec = loader.load(args.spec.resolve())
    hoppers = [s for s in spec.species if s != "Vacant"]
    if args.dissolver not in hoppers:
        ap.error(f"--dissolver {args.dissolver!r} is not a spec species {hoppers}")
    if spec.dissolution is None or not spec.dissolution.enabled:
        ap.error("spec has no enabled [dissolution] section")
    if spec.rate_data.family_table is None:
        ap.error("spec has no rate_data.family_table")

    rows = load_family_rate_table(spec.rate_data.family_table)
    known = {r.family_id for r in rows}
    procs = []
    family_of: dict[str, str] = {}
    for family, movers in args.hop:
        if family not in known:
            ap.error(f"family {family!r} not in {spec.rate_data.family_table} ({sorted(known)})")
        for mover in movers:
            if mover not in hoppers:
                ap.error(f"mover {mover!r} is not a spec species {hoppers}")
            if mover in family_of:
                ap.error(f"mover {mover!r} mapped twice ({family_of[mover]}, {family})")
            family_of[mover] = family
            hop = translate_simple_hop_family(
                rows,
                family,
                BULK_1NN_DIRS,
                mover_species=mover,
                k0_Hz=spec.rate_data.k0_Hz,
                T_K=spec.rate_data.temperature_K,
                style=spec.rate_data.prefactor_style,
                on_scatter_warn=lambda m: print(f"warn: {m}"),
                min_final_coordination=spec.rate_data.hop_min_final_coordination,
            )
            print(f"hops[{family}/{mover}]: {len(hop)} Processes")
            procs += hop
    missing = [s for s in hoppers if s not in family_of]
    if missing:
        ap.error(f"species {missing} have no hop family (map each with --hop)")

    diss_all = codegen._build_dissolution_processes(spec, spec.dissolution)
    diss = [p for p in diss_all if p.actions[0].before == args.dissolver]
    print(f"dissolution[{args.dissolver} only]: {len(diss)} (dropped {len(diss_all) - len(diss)})")
    procs += diss

    # Opt-in [exchange] family (its own Processes and channels, after dissolution).
    if spec.exchange is not None and spec.exchange.enabled:
        exch = translate_exchange_family(spec.exchange, spec.rate_data.temperature_K)
        print(f"exchange[{'/'.join(spec.exchange.species)}]: {len(exch)} Processes")
        procs += exch

    names = [p.name for p in procs]
    if len(names) != len(set(names)):
        ap.error("duplicate Process names")
    hop_args = " ".join(f"--hop {f}={','.join(m)}" for f, m in args.hop)
    template_note = f"Regenerate with `pylatkmc-gen build {spec.name}.kmcspec.toml`."
    repo = Path(__file__).resolve().parents[1]
    spec_file = args.spec.resolve()
    shown = spec_file.relative_to(repo) if spec_file.is_relative_to(repo) else spec_file
    note = (
        f"Regenerate from the repo root with `python tools/gen_mapped_hop_model.py {shown} "
        f"{hop_args} --dissolver {args.dissolver}`; NOT pylatkmc-gen."
    )
    rendered = {}
    for name, text in (
        ("proclist.c", codegen._build_proclist_c(procs, spec)),
        ("proclist.h", codegen._build_proclist_h(spec, procs)),
    ):
        if text.count(template_note) != 1:
            ap.error(f"{name}: expected one {template_note!r} line to rewrite")
        rendered[name] = text.replace(template_note, note)
    out_dir = args.out or args.spec.resolve().parent / "generated"
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, text in rendered.items():
        (out_dir / name).write_text(text)
    print(f"{spec.name}: {len(procs)} total Processes -> {out_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
