"""Run one predeclared NiCr pilot or validate the complete batch. See docs/PARTING.md."""

from __future__ import annotations

import argparse
import csv
import hashlib
import itertools
import json
import math
import re
from pathlib import Path
from typing import TYPE_CHECKING, BinaryIO

if TYPE_CHECKING or __package__:
    from . import strict_parting as strict
    from .parting_events import Events, partner
    from .parting_protocol import (
        Ini,
        Record,
        check_summary,
        count,
        decode,
        matches,
        number,
        parse_ini,
        read,
        real,
        sha,
        single,
        uint,
    )
    from .parting_run import check_identity, launch, observer_build, stage, verify_inputs
    from .slab_substrate_patch import CR, NI, VAC, Slab, builder_record, require
else:
    import strict_parting as strict
    from parting_events import Events, partner
    from parting_protocol import (
        check_summary,
        count,
        decode,
        matches,
        number,
        parse_ini,
        read,
        real,
        sha,
        single,
        uint,
    )
    from parting_run import check_identity, launch, observer_build, stage, verify_inputs
    from slab_substrate_patch import CR, NI, VAC, Slab, builder_record, require

ROOT = Path(__file__).resolve().parents[1]
MODELS = {
    "nicr_sharedhop_cr_" + name: n
    for name, n in (
        ("mehl001", 318),
        ("slope032", 318),
        ("mehl001_m3x141", 326),
        ("mehl001_m3x120", 326),
    )
}
CHANNELS = ["dissolution_cr", "hop_cr_cr", "hop_cr_ni"]
SWAPS = ["surface_exchange_cr_up", "surface_exchange_ni_up"]
LOG = ["step", "time_s", "dt_s", "n_vac", "k_tot", "k_event", "Ea_eV", "proc_id", "site"]
DET = ["n_det_Ni", "n_det_Fe", "n_det_Cr"]
KINDS = {
    "zero",
    "native",
    "target",
    "hit",
    "cleanup_hit",
    "cleanup_restored",
    "recross",
    "before_crossing",
    "before_bottom",
    "bottom",
    "stop",
}


def balance(
    initial: int, remaining: int, dissolved: int, removed: int, escaped: int, returned: int
) -> None:
    require(
        all(map(count, (initial, remaining, dissolved, removed, escaped, returned))),
        "invalid ledger",
    )
    require(initial + returned == remaining + dissolved + removed + escaped, "species imbalance")


def plan_runs(plan: Record) -> dict[str, Record]:
    """Require the declared Cartesian product, including completely absent groups."""
    require(
        set(plan)
        == {"commit", "models", "cr_pct", "bases", "seeds", "targets_s", "builds", "runs"},
        "unknown or missing plan fields",
    )
    require(
        set(plan["builds"]) == set(plan["models"])
        and all(set(build) == {"binary", "binary_sha256"} for build in plan["builds"].values()),
        "unknown or missing build fields",
    )
    require(re.fullmatch("[a-f0-9]{40}", plan["commit"]), "need a clean commit pin")
    axes = [plan[k] for k in ("models", "cr_pct", "bases", "seeds")]
    for axis in axes:
        require(
            isinstance(axis, list) and axis and len(axis) == len(set(axis)), "bad or duplicate axis"
        )
    require(
        set(axes[0]) <= MODELS.keys() and set(axes[2]) <= {"legacy", "frozen"}, "unknown model/base"
    )
    require(
        all(count(c) and 0 < c < 100 for c in axes[1]) and all(map(count, axes[3])),
        "invalid composition/seed",
    )
    targets = plan["targets_s"]
    require(
        all(number(t) and t > 0 for t in targets)
        and 2 in targets
        and sorted(set(targets)) == targets,
        "invalid targets",
    )
    expected = set(itertools.product(*axes))
    runs: dict[str, Record] = {}
    pairs: dict[tuple[int, int], tuple[str, str, int]] = {}
    physical: set[tuple[str, str, int, str]] = set()
    for r in plan["runs"]:
        require(
            set(r)
            == {
                "model",
                "base",
                "seed",
                "cr_pct",
                "tag",
                "base_seed",
                "slab_sha256",
                "builder_sha256",
                "input_sha256",
            },
            "unknown or missing run fields",
        )
        key = (r["model"], r["cr_pct"], r["base"], r["seed"])
        tag = r["tag"]
        require(
            re.fullmatch(r"[A-Za-z0-9_-]+", tag) and tag not in runs and key in expected,
            "unexpected/duplicate run",
        )
        expected.remove(key)
        require(
            count(r["base_seed"]) and count(r["seed"]) and count(r["cr_pct"]),
            "bad seed/composition",
        )
        identity = r["model"], r["base"], r["seed"], r["slab_sha256"]
        require(identity not in physical, "identical slab across composition groups")
        physical.add(identity)
        pair = (r["slab_sha256"], r["builder_sha256"], r["base_seed"])
        require(pairs.setdefault((r["cr_pct"], r["seed"]), pair) == pair, "unmatched slab/kinetics")
        runs[tag] = r
    require(not expected, f"missing declared runs {expected}")
    return runs


def preflight(root: Path, plan: Record, r: Record) -> tuple[Path, Slab, Ini]:
    run = root / r["tag"]
    require(run.is_dir() and not run.is_symlink(), "bad run directory")
    model = r["model"]
    build = plan["builds"][model]
    binary = (root / build["binary"]).resolve()
    inputs = {
        "binary_sha256": binary,
        "slab_sha256": run / "slab.kmcinit",
        "builder_sha256": run / "builder.json",
        "input_sha256": run / "input.ini",
    }
    for k, path in inputs.items():
        single(path)
        require(
            not path.is_symlink() and sha(path) == (build if k == "binary_sha256" else r)[k],
            f"wrong {k} pin",
        )
    bm = observer_build(binary)
    pins = {
        "commit": plan["commit"],
        "model": model,
        "binary_sha256": build["binary_sha256"],
        "PYLATKMC_INCREMENTAL": "ON",
        "PYLATKMC_OBSERVE": "ON",
        "PYLATKMC_REPLAY_ORDER": "ON",
        "PYLATKMC_INCREMENTAL_ORACLE": "OFF",
        "CMAKE_BUILD_TYPE": "Release",
    }
    for ext in ("c", "h"):
        pins[f"proclist_{ext}_sha256"] = sha(
            ROOT / "models" / model / "generated" / f"proclist.{ext}"
        )
    pins["reach_template_sha256"] = sha(binary.parent / "incremental/pt_reach_template.h")
    require(pins.items() <= bm.items(), "wrong build, model, flags or generated inputs")
    slab = Slab.read(run / "slab.kmcinit")
    record = read(run / "builder.json")
    require(matches(record, builder_record(slab, r["cr_pct"])), "wrong builder record")
    ini = parse_ini(run / "input.ini")
    settings, physics, obs = ini["run"], ini["physics"], ini["observe"]
    require(
        ini["paths"]["output_root"] == "." and ini["paths"]["initconfig_path"] == "slab.kmcinit",
        "wrong paths",
    )
    require(
        obs["parting"] == 1
        and not obs.get("fixed_clock_hz")
        and slab.header["seed"] == r["seed"]
        and settings["base_seed"] == r["base_seed"],
        "wrong observer/seeds",
    )
    require(
        obs.get("targets_s", [2]) == plan["targets_s"] and settings["sample_every"] > 0,
        "wrong targets/stride",
    )
    require(
        not settings.get("write_xyz", 1) or settings["sample_every"] == 1,
        "XYZ pilot requires stride 1",
    )
    require(settings.get("write_xyz", 1) or obs.get("snapshots"), "analysis requires snapshots")
    require(physics.get("frozen_base", 0) == int(r["base"] == "frozen"), "wrong base")
    require(
        physics["max_dissolution_events"] > slab.composition()["Cr"] > 0,
        "insufficient dissolution budget or missing Cr",
    )
    require(
        settings["max_steps"] > 0
        and settings["max_time_s"] >= plan["targets_s"][-1]
        and physics["temperature_K"] > 0
        and math.isfinite(physics["overpotential_phi_eV"]),
        "bad stopping limits or physics",
    )
    return binary, slab, ini


def check_layers(row: Record, slab: Slab, initial: list[list[int]], frozen: bool) -> None:
    layers = row["layers"]
    require(len(layers) == slab.layers, "missing layers")
    for z, (layer, orig) in enumerate(zip(layers, initial, strict=True)):
        require(
            isinstance(layer, list)
            and len(layer) == 12
            and all(map(count, layer[:10]))
            and all(type(v) is int for v in layer[10:]),
            "bad layer row",
        )
        require(
            sum(layer[:3]) == slab.area
            and layer[3] <= layer[2]
            and layer[4] <= layer[0]
            and layer[5] <= layer[1],
            "impossible layer",
        )
        for s in (0, 1):
            require(
                orig[s] + layer[10 + s] == layer[s] + layer[6 + s] + layer[8 + s],
                "layer transfer mismatch",
            )
        if frozen and z < 2:
            require(layer == orig, "frozen base changed")
    # Every path must cross the intervening planes. A completely
    # connected plane supports every matching site in the adjacent plane.
    solid = wet = slab.area
    for lower, upper in zip(layers, reversed(layers), strict=True):
        attached = lower[4] + lower[5]
        require(
            (solid or not attached) and (solid <= slab.area - 4 or attached == sum(lower[:2])),
            "impossible solid connectivity",
        )
        require(
            (wet or not upper[3]) and (wet <= slab.area - 4 or upper[3] == upper[2]),
            "impossible wet connectivity",
        )
        solid, wet = attached, upper[3]
    for s in (0, 1):
        # The four supported binaries have neither a return nor an escape family.
        balance(
            sum(layer[s] for layer in initial),
            sum(layer[s] for layer in layers),
            sum(layer[6 + s] for layer in layers),
            sum(layer[8 + s] for layer in layers),
            0,
            0,
        )
    require(
        sum(layer[6] for layer in layers) == 0
        and sum(layer[7] for layer in layers)
        == row["dissolved_cr"]
        == row["channels"]["dissolution_cr"],
        "chemistry mismatch",
    )
    require(
        strict.depth(slab, [layer[1] for layer in initial], [layer[1] for layer in layers])
        == row["depth"],
        "wrong depth",
    )
    facts = strict.structure(layers, slab.alloy)
    require(
        row["bottom_access"] == facts["bottom_access"]
        and row["breakup"] == (10 * facts["floating_ni"] > facts["ni_above"]),
        "bad topology flags",
    )


def check_cleanup(row: Record, cadence: int) -> None:
    # detach.c skips the pass only when no occupied bottom seed survives.
    layers = row["layers"]
    if cadence and row["step"] and row["step"] % cadence == 0 and sum(layers[0][:2]):
        require(
            all(layer[:2] == layer[4:6] for layer in layers), "disconnected metal after cleanup"
        )


def check_interval(prev: Record, row: Record, cadence: int) -> None:
    delta = {k: v - prev["channels"][k] for k, v in row["channels"].items()}
    swaps = sum(delta.get(name, 0) for name in SWAPS)
    due = cadence and row["step"] // cadence > prev["step"] // cadence
    pairs = list(zip(prev["layers"], row["layers"], strict=True))
    if not due:
        require(all(a[8:10] == b[8:10] for a, b in pairs), "unscheduled cleanup")
    # Net traffic across each horizontal cut is a lower bound on the
    # number of adjacent-plane moves. A swap moves one atom of each species.
    # Swaps cancel in net atom traffic. Only hops can move a vacancy.
    flux = vacancy_moves = 0
    for a, b in pairs:
        flux += sum(b[10:]) - sum(a[10:])
        vacancy_moves += abs(flux)
    require(vacancy_moves <= delta["hop_cr_ni"] + delta["hop_cr_cr"], "impossible vacancy transfer")
    # Each exchange moves Cr one plane and Ni one plane in the opposite
    # direction. The remaining signed displacement must come from hops.
    cr_up = delta.get("surface_exchange_cr_up", 0) - delta.get("surface_exchange_ni_up", 0)
    for idx, hop, exchange in ((10, "hop_cr_ni", -cr_up), (11, "hop_cr_cr", cr_up)):
        flux = moves = moment = 0
        for z, (a, b) in enumerate(pairs):
            transfer = b[idx] - a[idx]
            flux += transfer
            moves += abs(flux)
            moment += z * transfer
        require(flux == 0 and moves <= delta[hop] + swaps, "impossible layer transfer")
        require(abs(moment - exchange) <= delta[hop], "impossible signed layer transfer")
    if row["kind"] in ("cleanup_hit", "cleanup_restored"):
        removed = row["cleanup_cr"]
        require(
            due and len(removed) == len(pairs) and all(map(count, removed)) and sum(removed) > 0,
            "bad cleanup transition",
        )
        require(
            all(
                n <= b[9] - a[9] and (prev["step"] + 1 != row["step"] or n == b[9] - a[9])
                for n, (a, b) in zip(removed, pairs, strict=True)
            ),
            "bad cleanup deltas",
        )


def observations(
    rep: Path, slab: Slab, manifest: Record, summary: Record
) -> tuple[list[Record], list[Record]]:
    names = CHANNELS + (SWAPS if summary["n_procs"] == 326 else [])
    processes = process_channels(manifest["model"], names)
    events: dict[int, tuple[int, int]] = {}
    initial = [layer + [0] * 6 for layer in strict.topology(slab, slab.species)]
    rows: list[Record] = []
    seen = set()
    targets = []
    threshold = (46 * slab.alloy + 99) // 100
    for line in (rep / "parting.jsonl").open():
        require(line.endswith("\n"), "truncated observation")
        row = decode(line)
        kind, step, t = row["kind"], row["step"], row["time_s"]
        target, nxt = row["target_s"], row["next_s"]
        require(
            kind in KINDS
            and count(step)
            and number(t)
            and count(row["rejects"])
            and row["rejects"] == 0,
            "invalid kind, clock or rejected draw",
        )
        fields = {
            "schema",
            "kind",
            "step",
            "time_s",
            "target_s",
            "next_s",
            "rejects",
            "depth",
            "channels",
            "layers",
            "dissolved_cr",
            "bottom_access",
            "breakup",
        }
        if kind in ("bottom", "before_bottom"):
            fields.update(("attached_before", "wet_before"))
            require(
                all(count(row[k]) and row[k] <= 1 for k in ("attached_before", "wet_before")),
                "bad bottom flags",
            )
        if kind.startswith("cleanup_"):
            fields.add("cleanup_cr")
        if kind not in ("zero", "target", "stop"):
            fields.update(("site", "proc"))
        if manifest["snapshots"]:
            fields.add("snapshot")
            if kind == "cleanup_hit":
                fields.update(("before_snapshot", "before_time_s"))
        require(set(row) == fields and matches(row["schema"], 3), "bad checkpoint schema")
        key = (kind, step, target)
        require(
            key not in seen
            and all(count(row[k]) for k in ("depth", "dissolved_cr", "bottom_access", "breakup")),
            "duplicate/bad observation",
        )
        seen.add(key)
        channels = row["channels"]
        require(
            list(channels) == names
            and all(map(count, channels.values()))
            and sum(channels.values()) == step,
            "bad channel ledger",
        )
        if kind == "target":
            require(
                number(target)
                and t <= target
                and (
                    (number(nxt) and target < nxt)
                    or (nxt is None and t == target and step == summary["n_steps"])
                ),
                "bad target bracket",
            )
            targets.append(target)
        elif kind.startswith("before_"):
            require(
                target is None and number(nxt) and t <= nxt,
                "invalid pre-event",
            )
        else:
            require(target is None and nxt is None, "invalid time fields")
        if kind not in ("zero", "target", "stop"):
            require(
                count(row["site"])
                and row["site"] < len(slab.positions)
                and count(row["proc"])
                and row["proc"] < summary["n_procs"],
                "bad event identity",
            )
            event_step = step + int(kind.startswith("before_"))
            event = row["proc"], row["site"]
            require(events.setdefault(event_step, event) == event, "mismatched event identity")
        check_layers(row, slab, initial, manifest["base"] == "frozen")
        check_cleanup(row, manifest["detached_removal_every"])
        if not rows:
            require(kind == "zero" and t == step == 0 and row["layers"] == initial, "bad zero")
        else:
            prev = rows[-1]
            require(
                kind != "zero"
                and prev["kind"] != "stop"
                and t >= prev["time_s"]
                and step >= prev["step"],
                "bad order",
            )
            require(
                all(channels[k] >= prev["channels"][k] for k in names)
                and all(
                    a[j] <= b[j]
                    for a, b in zip(prev["layers"], row["layers"], strict=True)
                    for j in range(6, 10)
                ),
                "decreasing counter",
            )
            check_interval(prev, row, manifest["detached_removal_every"])
            if step in events and step > prev["step"]:
                proc, site = events[step]
                channel = processes[proc]
                require(channels[channel] > prev["channels"][channel], "event channel mismatch")
                if channel == "dissolution_cr":
                    z = site // slab.area
                    require(row["layers"][z][7] > prev["layers"][z][7], "wrong dissolution plane")
            if step == prev["step"]:
                require(
                    t == prev["time_s"] and row["layers"] == prev["layers"],
                    "inconsistent repeated state",
                )
            if prev["next_s"] is not None:
                if step == prev["step"]:
                    require(nxt == prev["next_s"], "inconsistent bracket")
                elif step == prev["step"] + 1:
                    require(t == prev["next_s"], "bad next time")
                else:
                    require(t >= prev["next_s"], "next time beyond sample")
        rows.append(row)
    require(targets == manifest["targets_s"], "incomplete target schedule")
    stop = rows[-1]
    require(
        stop["kind"] == "stop"
        and stop["step"] == summary["n_steps"] == summary["observe"]["total_events"]
        and stop["channels"] == summary["observe"]["channel_counts"]
        and stop["dissolved_cr"] == summary["n_dissolution"]
        and sum(layer[2] for layer in stop["layers"]) == summary["n_vac"]
        and float(f"{stop['time_s']:.9e}") == summary["total_time_s"],
        "stop mismatch",
    )
    for i, name in enumerate(("Ni", "Cr")):
        require(
            sum(layer[8 + i] for layer in stop["layers"])
            == summary.get(f"n_detached_removed_{name}", 0),
            "cleanup mismatch",
        )
    native = [row for row in rows if row["kind"] == "native"]
    stride = manifest["sample_every"]
    require(
        len(native) == stop["step"] // stride
        and all(row["step"] == i * stride for i, row in enumerate(native, 1)),
        "incomplete native schedule",
    )
    bottom = [r for r in rows if r["kind"] == "bottom"]
    before = [r for r in rows if r["kind"] == "before_bottom"]
    require(
        len(bottom) == len(before) and bool(bottom) == bool(stop["layers"][2][7]),
        "missing bottom checkpoint",
    )
    qualified = False
    for i, (a, b) in enumerate(zip(before, bottom, strict=True)):
        require(
            a["step"] + 1 == b["step"]
            and a["next_s"] == b["time_s"]
            and (a["proc"], a["site"]) == (b["proc"], b["site"])
            and processes[a["proc"]] == "dissolution_cr"
            and a["site"] // slab.area == 2
            and not qualified
            and a["layers"][2][7] == i
            and b["layers"][2][7] == i + 1
            and all(a[k] == b[k] and a[k] in (0, 1) for k in ("wet_before", "attached_before")),
            "bad bottom event",
        )
        qualified = bool(b["attached_before"] and b["wet_before"])
    require(qualified or len(bottom) == stop["layers"][2][7], "missing unqualified attack")
    pre = [r for r in rows if r["kind"] == "before_crossing"]
    post = [r for r in rows if r["kind"] in ("hit", "recross", "cleanup_restored")]
    require(len(pre) == len(post), "missing crossing pair")
    for a, b in zip(pre, post, strict=True):
        # Reconstruct the state immediately after the ordinary event and
        # before any cleanup from the per-plane removal deltas.
        event_cr = [y[1] + y[9] - x[9] for x, y in zip(a["layers"], b["layers"], strict=True)]
        require(
            (strict.depth(slab, [layer[1] for layer in initial], event_cr) >= threshold)
            == (b["kind"] == "hit"),
            "wrong ordinary crossing cause",
        )
        require(
            a["step"] + 1 == b["step"]
            and a["next_s"] == b["time_s"]
            and (a["proc"], a["site"]) == (b["proc"], b["site"]),
            "bad crossing pair",
        )
    above = False
    for row in rows:
        if row["kind"].startswith("cleanup_"):
            cr = [layer[1] + n for layer, n in zip(row["layers"], row["cleanup_cr"], strict=True)]
            require(
                strict.depth(slab, [layer[1] for layer in initial], cr) < threshold
                and above == (row["kind"] == "cleanup_restored"),
                "false cleanup crossing",
            )
            above = True
        elif row["kind"] in ("hit", "recross"):
            require(above != (row["kind"] == "hit"), "duplicate threshold transition")
            above = not above
        require(above == (row["depth"] >= threshold), "missing threshold transition")
    if manifest["max_time_s"]:
        check_stop(rows, manifest)
    return rows, native


def process_channels(model: str, names: list[str]) -> list[str]:
    """Map process IDs with the pinned channel dictionary emitted beside the rates."""
    header = (ROOT / "models" / model / "generated/proclist.h").read_text()
    labels = header.split("pylatkmc_channel_names[", 1)[1].split("};", 1)[0]
    require(re.findall(r'"(\w+)"', labels) == names, "bad generated channel names")
    table = header.rsplit("pylatkmc_proc_channel[", 1)[-1].split("{", 1)[1].split("}", 1)[0]
    indices = [int(i) for i in table.split(",") if i.strip()]
    require(
        len(indices) == MODELS[model] and all(0 <= i < len(names) for i in indices),
        "bad process dictionary",
    )
    return [names[i] for i in indices]


def check_stop(rows: list[Record], m: Record) -> None:
    """A bracket fixes the first eligible stop even between native samples."""
    last = rows[-1]
    limit = m["max_time_s"]
    stride = m["sample_every"] if m["stop_rule"] == "sample_after_max_time" else 1
    for row in rows:
        step, t, nxt = row["step"], row["time_s"], row["next_s"]
        if t >= limit:
            require(
                last["step"] <= ((step + stride - 1) // stride) * stride, "earlier eligible stop"
            )
        if t == limit or (t < limit and nxt is not None and nxt >= limit):
            first = step + int(t < limit)
            due = ((first + stride - 1) // stride) * stride
            require(
                last["step"] == due
                and (due != first or last["time_s"] == (t if t == limit else nxt)),
                "invalid stop bracket",
            )


def replay_action(
    slab: Slab,
    previous: bytearray,
    site: int,
    channel: str,
    direction: str | None,
    cleanup: bool,
) -> tuple[bytearray, list[list[int]]]:
    """Apply one eligible action and return the six ledger increments per plane."""
    expected = previous.copy()
    delta = [[0] * 6 for _ in range(slab.layers)]
    if channel == "dissolution_cr":
        require(previous[site] == CR, "wrong Cr dissolution site")
        expected[site] = VAC
        delta[site // slab.area][1] = 1
    else:
        if direction is None:
            raise ValueError("missing generated direction")
        other = partner(slab, site, direction)
        pair = {
            "hop_cr_cr": (VAC, CR),
            "hop_cr_ni": (VAC, NI),
            "surface_exchange_cr_up": (NI, CR),
            "surface_exchange_ni_up": (CR, NI),
        }[channel]
        require((previous[site], previous[other]) == pair, "wrong event endpoints")
        expected[site], expected[other] = pair[::-1]
        for src, dst in ((site, other), (other, site)):
            if previous[src] != VAC:
                column = 4 + int(previous[src] == CR)
                delta[src // slab.area][column] -= 1
                delta[dst // slab.area][column] += 1
    if cleanup:
        solid = strict.connected(slab, expected, 0, False)
        if solid:
            for i, sp in enumerate(expected):
                if sp and i not in solid:
                    delta[i // slab.area][2 + int(sp == CR)] += 1
                    expected[i] = VAC
    return expected, delta


def ledger_change(prior: Record, row: Record) -> list[list[int]]:
    return [
        [b[j] - a[j] for j in range(6, 12)]
        for a, b in zip(prior["layers"], row["layers"], strict=True)
    ]


def check_action(
    slab: Slab,
    previous: bytearray,
    state: bytearray,
    prior: Record | None,
    row: Record,
    channel: str,
    direction: str | None,
    manifest: Record,
) -> list[list[int]]:
    """Check an identified event after its process and frozen gates passed."""
    cadence = manifest["detached_removal_every"]
    expected, delta = replay_action(
        slab,
        previous,
        row["site"],
        channel,
        direction,
        bool(cadence and row["step"] % cadence == 0),
    )
    if channel == "dissolution_cr":
        require(state[row["site"]] == VAC, "wrong Cr dissolution site")
    require(state == expected, "wrong event or cleanup")
    if prior is not None:
        require(row["channels"][channel] == prior["channels"][channel] + 1, "wrong action channel")
        require(ledger_change(prior, row) == delta, "wrong per-layer action ledger")
    if row["kind"] == "cleanup_hit":
        require(row["cleanup_cr"] == [d[3] for d in delta], "wrong cleanup transition counts")
    return delta


def infer_action(
    previous: bytearray,
    state: bytearray,
    prior: Record,
    row: Record,
    channels: list[str],
    events: Events,
    cadence: int,
) -> None:
    """Find a witness for the incoming event when only its channel is recorded."""
    changed = [k for k, v in row["channels"].items() if v != prior["channels"][k]]
    require(len(changed) == 1, "ambiguous one-step channel")
    channel = changed[0]
    require(row["channels"][channel] == prior["channels"][channel] + 1, "wrong channel increment")
    slab = events.slab
    ledger = ledger_change(prior, row)
    cleanup = bool(cadence and row["step"] % cadence == 0)
    # A hop always vacates the mover. Its landing site may have been
    # emptied again by cleanup. Dissolution and swap anchors always change.
    changed_sites = {i for i, (a, b) in enumerate(zip(previous, state, strict=True)) if a != b}
    if channel in ("hop_cr_ni", "hop_cr_cr"):
        species = NI if channel == "hop_cr_ni" else CR
        anchors = {
            j
            for i in changed_sites
            if previous[i] == species and state[i] == VAC
            for j in slab.adjacency[i]
            if previous[j] == VAC and (cleanup or state[j] == species)
        }
    else:
        anchors = changed_sites
    for site in anchors:
        for proc in events.eligible(previous, site):
            if channels[proc] != channel or not events.rates[proc] > 0:
                continue
            direction = events.directions[proc]
            if direction and partner(slab, site, direction) not in changed_sites:
                continue
            expected, delta = replay_action(slab, previous, site, channel, direction, cleanup)
            if state == expected and ledger == delta:
                return
    raise ValueError(f"no eligible {channel} action for step {row['step']}")


def check_elapsed(dt: float, prior: Record, row: Record) -> None:
    elapsed = row["time_s"] - prior["time_s"]
    # The log prints dt with %.6e. A subtraction of successive full
    # precision state clocks can also lose up to one ulp of the later clock.
    half_unit = 0.5 * 10 ** (int(f"{dt:.6e}".split("e")[1]) - 6) if dt else 0
    tolerance = half_unit + math.ulp(row["time_s"])
    require(
        0 <= dt <= elapsed + tolerance
        and (row["step"] != prior["step"] + 1 or abs(dt - elapsed) <= tolerance),
        "impossible log dt",
    )


def unpack(fp: BinaryIO, index: Record, n: int) -> bytearray:
    """The JSONL row provides kind, step and time for its packed record."""
    offset = fp.tell()
    size = (n + 3) // 4
    data = fp.read(size)
    require(
        len(data) == size
        and matches(index, dict(offset=offset, sha256=hashlib.sha256(data).hexdigest())),
        "bad snapshot index or digest",
    )
    require(n % 4 == 0 or data[-1] >> (2 * (n % 4)) == 0, "nonzero snapshot padding")
    state = bytearray((value >> shift) & 3 for value in data for shift in (0, 2, 4, 6))
    del state[n:]
    require(3 not in state, "reserved snapshot species")
    return state.translate(bytes.maketrans(b"\x02", bytes([CR])))


def check_attack(slab: Slab, state: bytearray, row: Record) -> None:
    site = row["site"]
    bath = strict.connected(slab, state, slab.layers - 1, True)
    attached = strict.connected(slab, state, 0, False)
    require(
        state[site] == CR
        and row["attached_before"] == (site in attached)
        and row["wet_before"] == any(j in bath for j in slab.adjacency[site]),
        "bad pre-dissolution connectivity",
    )


def snapshot_interval(previous: bytearray, state: bytearray, prior: Record, row: Record) -> None:
    gap = row["step"] - prior["step"]
    if not gap:
        require(previous == state, "different snapshots at same step")
        return
    change = sum(a != b for a, b in zip(previous, state, strict=True))
    removed = sum(
        b[j] - a[j] for a, b in zip(prior["layers"], row["layers"], strict=True) for j in (8, 9)
    )
    dissolutions = row["dissolved_cr"] - prior["dissolved_cr"]
    require(change <= 2 * gap - dissolutions + removed, "snapshot exceeds action budget")
    delta = {k: v - prior["channels"][k] for k, v in row["channels"].items()}
    swaps = sum(delta.get(k, 0) for k in SWAPS)
    for species, hop in ((NI, "hop_cr_ni"), (CR, "hop_cr_cr")):
        arrivals = sum(a != species and b == species for a, b in zip(previous, state, strict=True))
        require(arrivals <= delta[hop] + swaps, "snapshot exceeds species moves")


def cleanup_pre_event(
    events: Events, pre: bytearray, prior: Record, row: Record, channel: str, delta: list[list[int]]
) -> Record:
    """Undo the known action ledger for an auxiliary cleanup-hit pre-snapshot."""
    layers = strict.topology(events.slab, pre)
    for a, b, d, layer in zip(prior["layers"], row["layers"], delta, layers, strict=True):
        layer.extend(b[6 + i] - v for i, v in enumerate(d))
        require(all(layer[j] >= a[j] for j in range(6, 10)), "wrong pre-cleanup losses")
    counters = row["channels"].copy()
    counters[channel] -= 1
    require(counters[channel] >= prior["channels"][channel], "wrong pre-cleanup channels")
    return dict(
        kind="before_cleanup",
        step=row["step"] - 1,
        time_s=row["before_time_s"],
        channels=counters,
        layers=layers,
        dissolved_cr=counters["dissolution_cr"],
    )


def check_snapshots(
    rep: Path,
    slab: Slab,
    manifest: Record,
    rows: list[Record],
    channels: list[str],
    events: Events,
    totals: dict[int, str],
) -> None:
    previous = bytearray(slab.species)
    prior = rows[0]
    cadence = manifest["detached_removal_every"]
    # An identity on a before_* row belongs to the following event. Repeated
    # records of that event were already required to agree in observations().
    incoming = {
        r["step"] + int(r["kind"].startswith("before_")): (r["proc"], r["site"])
        for r in rows
        if "proc" in r
    }
    with (rep / "snapshots.bin").open("rb") as fp:
        for row in rows:
            step = row["step"]
            state = unpack(fp, row["snapshot"], len(previous))
            require(
                strict.topology(slab, state) == [layer[:6] for layer in row["layers"]],
                "snapshot topology or inventory mismatch",
            )
            snapshot_interval(previous, state, prior, row)
            if step == prior["step"] + 1:
                if step in incoming:
                    proc, site = incoming[step]
                    events.check(previous, proc, site, totals.get(step))
                    check_action(
                        slab,
                        previous,
                        state,
                        prior,
                        dict(row, site=site),
                        channels[proc],
                        events.directions[proc],
                        manifest,
                    )
                else:
                    infer_action(previous, state, prior, row, channels, events, cadence)
            if row["kind"] == "before_bottom":
                check_attack(slab, state, row)
            if row["kind"].startswith("before_"):
                events.check(state, row["proc"], row["site"])
            elif "proc" in row:
                proc = row["proc"]
                if row["kind"] == "cleanup_hit":
                    pre = unpack(fp, row["before_snapshot"], len(previous))
                    require(
                        number(row["before_time_s"])
                        and prior["time_s"] <= row["before_time_s"] <= row["time_s"],
                        "bad pre-cleanup event time",
                    )
                    events.check(pre, proc, row["site"])
                    require(
                        strict.depth(
                            slab, strict.inventory(slab, slab.species), strict.inventory(slab, pre)
                        )
                        < (46 * slab.alloy + 99) // 100,
                        "false cleanup-only hit",
                    )
                    if step == prior["step"] + 1:
                        require(
                            previous == pre and row["before_time_s"] == prior["time_s"],
                            "bad cleanup pre-state",
                        )
                    else:
                        delta = check_action(
                            slab,
                            pre,
                            state,
                            None,
                            row,
                            channels[proc],
                            events.directions[proc],
                            manifest,
                        )
                        before = cleanup_pre_event(events, pre, prior, row, channels[proc], delta)
                        check_cleanup(before, cadence)
                        check_interval(prior, before, cadence)
                        snapshot_interval(previous, pre, prior, before)
                        if before["step"] == prior["step"] + 1:
                            infer_action(previous, pre, prior, before, channels, events, cadence)
                elif step > prior["step"] + 1:
                    # Without a removal pass the final event is reversible,
                    # even though the intervening trajectory was not recorded.
                    if not cadence or step % cadence:
                        site = row["site"]
                        direction = events.directions[proc]
                        pre = state.copy()
                        if direction:
                            other = partner(slab, site, direction)
                            pre[site], pre[other] = pre[other], pre[site]
                        else:
                            pre[site] = CR
                        events.check(pre, proc, site)
                        check_action(
                            slab, pre, state, None, row, channels[proc], direction, manifest
                        )
            previous, prior = state, row
        require(not fp.read(1), "extra snapshot data")


def check_streams(
    rep: Path,
    slab: Slab,
    manifest: Record,
    summary: Record,
    rows: list[Record],
    native: list[Record],
) -> None:
    names = list(rows[0]["channels"])
    with (rep / "event_counts.csv").open() as fp:
        reader = csv.reader(fp, strict=True)
        require(
            next(reader) == ["sample", "target_s", "step", "event_time_s", *names],
            "bad counter header",
        )
        for line, row in zip(reader, [*native, rows[-1]], strict=True):
            require(
                line[:1] == [row["kind"]]
                and len(line) == len(names) + 4
                and real(line[1]) == row["time_s"] == real(line[3])
                and uint(line[2]) == row["step"]
                and list(map(uint, line[4:])) == list(row["channels"].values()),
                "wrong counter row",
            )
    channels = process_channels(manifest["model"], names)
    events = Events(slab, manifest, summary["n_procs"])
    totals: dict[int, str] = {}
    for record in rows:
        if "proc" in record:
            events.geometry(record["proc"], record["site"])
    if manifest["write_log"]:
        prior = rows[0]
        with (rep / "pykmc.out").open() as fp:
            det = DET if "n_detached_removed" in summary else []
            require(fp.readline().split() == ["#", *LOG, *det], "bad log header")
            for log_line, row in zip(fp, native, strict=True):
                fields = log_line.split()
                require(log_line.endswith("\n"), "truncated log")
                require(
                    len(fields) == len(LOG) + len(det)
                    and uint(fields[0]) == row["step"]
                    and real(fields[1]) == float(f"{row['time_s']:.9e}")
                    and uint(fields[3]) == sum(layer[2] for layer in row["layers"])
                    and all(math.isfinite(real(v)) for v in fields)
                    and real(fields[2]) >= 0
                    and 0 < real(fields[5]) <= real(fields[4])
                    and 0 <= uint(fields[7]) < summary["n_procs"]
                    and 0 <= uint(fields[8]) < summary["n_sites"],
                    "bad log row",
                )
                check_elapsed(real(fields[2]), prior, row)
                events.check_rate(row["proc"], fields)
                totals[row["step"]] = fields[4]
                channel = channels[uint(fields[7])]
                require(
                    uint(fields[7]) == row["proc"]
                    and uint(fields[8]) == row["site"]
                    and row["channels"][channel] > prior["channels"][channel],
                    "process/channel mismatch",
                )
                prior = row
                if det:
                    require(
                        list(map(uint, fields[9:]))
                        == [
                            sum(layer[8] for layer in row["layers"]),
                            0,
                            sum(layer[9] for layer in row["layers"]),
                        ],
                        "bad cleanup log",
                    )
    if manifest["snapshots"]:
        check_snapshots(rep, slab, manifest, rows, channels, events, totals)
    if manifest["write_xyz"]:
        require(manifest["sample_every"] == 1, "XYZ pilot requires stride 1")
        directions = events.directions
        samples = [rows[0], *native]
        offline = strict.frames(
            rep / "trajkmc.xyz",
            slab,
            [r["step"] for r in samples],
            manifest["temperature_K"],
            cleanup=manifest["detached_removal_every"],
            summary=summary,
        )
        attacks = {r["step"]: r for r in rows if r["kind"] == "before_bottom"}
        previous = None
        prior = rows[0]
        for (_, t, state), row in zip(offline, samples, strict=True):
            require(
                t == float(f"{row['time_s']:.9e}")
                and strict.topology(slab, state) == [layer[:6] for layer in row["layers"]],
                "XYZ disagrees with observer",
            )
            if row["step"] in attacks:
                check_attack(slab, state, attacks[row["step"]])
            if previous is not None:
                proc = row["proc"]
                events.check(previous, proc, row["site"], totals.get(row["step"]))
                check_action(
                    slab, previous, state, prior, row, channels[proc], directions[proc], manifest
                )
            prior, previous = row, state


def outcome(rows: list[Record], slab: Slab) -> Record:
    target = next(r for r in rows if r["target_s"] == 2)
    through = [r for r in rows if r["time_s"] <= 2 and (r["target_s"] or 0) <= 2]
    native = [r for r in through if r["kind"] in ("zero", "native")]
    thr = (46 * slab.alloy + 99) // 100
    hit = None
    for prev, row in zip(native, native[1:]):
        if row["depth"] >= thr:
            hit = dict(
                strict.structure(row["layers"], slab.alloy),
                step=row["step"],
                depth=row["depth"],
                prev_depth=prev["depth"],
            )
            break
    legacy = strict.verdict(hit, thr, slab.area, slab.alloy)
    legacy["first_hit"] = hit
    legacy["samples_after_zero"] = len(native) - 1
    if len(native) == 1:
        legacy["strict"] = None

    def first(key: str) -> Record | None:
        return next(
            (
                {"step": r["step"], "time_s": r["time_s"], "kind": r["kind"]}
                for r in through
                if r[key]
            ),
            None,
        )

    bottom = next((r for r in through if r["kind"] == "bottom"), None)
    wet = next(
        (r for r in through if r["kind"] == "bottom" and r["attached_before"] and r["wet_before"]),
        None,
    )
    cr0 = slab.composition()["Cr"]
    eventual = rows[-1]["dissolved_cr"]
    step90 = next(
        (
            r["step"]
            for r in rows
            if r["kind"] == "native" and eventual and 10 * r["dissolved_cr"] >= 9 * eventual
        ),
        None,
    )
    first_hit = next((r for r in through if r["kind"] in ("hit", "cleanup_hit")), None)
    qualified = next(
        (
            r
            for r in through
            if r["depth"] >= thr
            and strict.verdict(
                dict(strict.structure(r["layers"], slab.alloy), depth=r["depth"], prev_depth=0),
                thr,
                slab.area,
                slab.alloy,
            )["strict"]
            == "PARTING_STRICT"
        ),
        None,
    )
    return dict(
        initial_alloy=slab.composition(),
        dissolved_cr=target["dissolved_cr"],
        chemical_loss=target["dissolved_cr"] / cr0 if cr0 else None,
        bottom_dissolved_cr=target["layers"][2][7],
        first_bottom=None
        if not bottom
        else {k: bottom[k] for k in ("step", "time_s", "wet_before", "attached_before")},
        first_wet_attached_bottom_s=wet["time_s"] if wet else None,
        first_hit_s=first_hit["time_s"] if first_hit else None,
        first_qualified_observed_s=qualified["time_s"] if qualified else None,
        stop_metrics={"first_native_step_at_90pct_eventual_dissolution": step90},
        first_access_observed=first("bottom_access"),
        first_breakup_observed=first("breakup"),
        legacy=legacy,
        retained=strict.structure(target["layers"], slab.alloy),
        channels=target["channels"],
    )


def check_summaries(s: Record, a: Record, m: Record, slab: Slab, ini: Ini) -> None:
    """Schema 2 is a singleton replica, so means and nested totals are exact."""
    check_summary(s, slab, ini)
    model = m["model"]
    names = CHANNELS + (SWAPS if MODELS[model] == 326 else [])
    channels = s["observe"]["channel_counts"]
    require(
        list(channels) == names
        and all(map(count, channels.values()))
        and sum(channels.values()) == s["n_steps"]
        and channels["dissolution_cr"] == s["n_dissolution"],
        "wrong summary channels",
    )
    require(number(s["mean_msd_A2"]), "bad MSD")
    shared = dict(
        parting_schema=3,
        base_seed=m["base_seed"],
        n_procs=MODELS[model],
        build_hash=m["commit"],
        rebuild_mode="incremental_replay_order",
        temperature_K=float(f"{m['temperature_K']:.3f}"),
    )
    replica = dict(
        rank=0,
        run_rc=0,
        n_steps=s["n_steps"],
        total_time_s=float(s["total_time_s"]),
        mean_msd_A2=float(s["mean_msd_A2"]),
        n_dissolution=s["n_dissolution"],
    )
    expected = dict(
        **shared,
        **replica,
        n_sites=len(slab.positions),
        n_vac=s["n_vac"],
        observe=dict(
            event_counts=1,
            fixed_clock_count=0,
            fixed_clock_hz=0.0,
            fixed_clock_written=0,
            n_channels=len(names),
            channel_counts=channels,
            total_events=s["n_steps"],
        ),
    )
    aggregate = dict(
        **shared,
        n_replicas=1,
        n_success=1,
        n_failed=0,
        total_dissolution=s["n_dissolution"],
        replicas=[replica],
    )
    for k in ("n_steps", "total_time_s", "mean_msd_A2"):
        aggregate[k + "_mean"] = float(s[k])
        aggregate[k + "_std"] = 0.0
    if m["stop_rule"] != "max_time":
        expected["stop_rule"] = m["stop_rule"]
    if m["detached_removal_every"]:
        replica["n_detached_removed"] = aggregate["total_detached_removed"] = s[
            "n_detached_removed"
        ]
        expected["n_detached_removed"] = s["n_detached_removed"]
        for name in ("Ni", "Cr", "Fe"):
            key = "n_detached_removed_" + name
            expected[key] = s[key]
    require(matches(s, expected), "wrong replica summary schema or values")
    require(matches(a, aggregate), "wrong aggregate summary schema or values")


def validate(root: Path, plan: Record, r: Record, slab: Slab, ini: Ini) -> Record:
    run = root / r["tag"]
    rep = run / "replica_0000"
    require(
        rep.is_dir() and not rep.is_symlink() and list(run.glob("replica_*")) == [rep],
        "expected one replica",
    )
    m = read(rep / "manifest.json")
    model = r["model"]
    settings, phys = ini["run"], ini["physics"]
    cleanup = phys.get("detached_removal_every", 0)
    budget = phys["max_dissolution_events"]
    capacity = len(slab.positions)
    if not cleanup:
        capacity = min(capacity, slab.species.count(VAC) + max(4, budget))
    prefactor = phys.get("dissolution_prefactor_Hz", 0.0)
    expected = dict(
        schema=3,
        snapshots=ini["observe"].get("snapshots", 0),
        launch_id=read(run / "started.json")["launch_id"],
        model=model,
        commit=plan["commit"],
        rank=0,
        run_rc=0,
        parting=1,
        incremental=1,
        replay=1,
        oracle=0,
        base=r["base"],
        rng="xoshiro256++",
        base_seed=r["base_seed"],
        slab_seed=r["seed"],
        targets_s=list(map(float, plan["targets_s"])),
        alloy=slab.composition(),
        shape=[slab.header["nx"], slab.header["ny"], slab.layers],
        n_alloy=slab.alloy,
        binary_sha256=plan["builds"][model]["binary_sha256"],
        input_sha256=r["input_sha256"],
        slab_sha256=r["slab_sha256"],
        write_log=settings.get("write_log", 1),
        write_xyz=settings.get("write_xyz", 1),
        sample_every=settings["sample_every"],
        max_steps=settings["max_steps"],
        max_time_s=settings["max_time_s"],
        temperature_K=phys["temperature_K"],
        phi_eV=phys["overpotential_phi_eV"],
        detached_removal_every=cleanup,
        max_dissolution_events=budget,
        vacancy_capacity=capacity,
        dissolution_prefactor_Hz=prefactor,
        # All four pinned generated tables use 10 kHz for every Cr loss.
        effective_prefactor_Hz=prefactor or 1.0e4,
        stop_rule=settings.get("stop_rule", "max_time"),
    )
    require(set(m) == set(expected) | {"files"}, "wrong manifest schema")
    for key, v in expected.items():
        require(matches(m[key], v), f"wrong {key}")
    files = {"parting.jsonl", "event_counts.csv", "summary.json"}
    if m["snapshots"]:
        files.add("snapshots.bin")
    if m["write_log"]:
        files.add("pykmc.out")
    if m["write_xyz"]:
        files.add("trajkmc.xyz")
    require(
        set(m["files"]) == files and {p.name for p in rep.iterdir()} == files | {"manifest.json"},
        "missing/extra files",
    )
    for name in files:
        f = rep / name
        require(
            f.is_file()
            and not f.is_symlink()
            and f.stat().st_nlink == 1
            and matches(m["files"][name], dict(bytes=f.stat().st_size, sha256=sha(f))),
            f"stale or linked {name}",
        )
    s = read(rep / "summary.json")
    a = read(run / "aggregate_summary.json")
    check_summaries(s, a, m, slab, ini)
    rows, native = observations(rep, slab, m, s)
    stop = rows[-1]
    require(
        m["max_time_s"] <= stop["time_s"]
        and (m["stop_rule"] == "max_time" or s["n_steps"] % m["sample_every"] == 0),
        "incomplete run",
    )
    for row in rows:
        if row["step"] < stop["step"] and (
            m["stop_rule"] == "max_time" or row["step"] % m["sample_every"] == 0
        ):
            require(row["time_s"] < m["max_time_s"], "continued beyond stopping rule")
    check_streams(rep, slab, m, s, rows, native)
    verified = (
        "temperature_K",
        "phi_eV",
        "dissolution_prefactor_Hz",
        "effective_prefactor_Hz",
        "detached_removal_every",
        "max_dissolution_events",
        "vacancy_capacity",
        "stop_rule",
        "max_steps",
        "max_time_s",
        "sample_every",
        "write_xyz",
        "write_log",
        "snapshots",
        "targets_s",
    )
    return {**outcome(rows, slab), "settings": {k: m[k] for k in verified}}


def receipt(run: Path, plan_hash: str) -> Record:
    return dict(
        plan_sha256=plan_hash,
        tag=run.name,
        launch_id=read(run / "started.json")["launch_id"],
        exit_code=0,
        manifest_sha256=sha(run / "replica_0000/manifest.json"),
        aggregate_sha256=sha(run / "aggregate_summary.json"),
    )


def paired_settings(root: Path, runs: dict[str, Record]) -> None:
    """Read every declared INI before starting any arm, including pending partners."""
    reference = None
    for tag, r in runs.items():
        path = root / tag / "input.ini"
        single(path)
        require(sha(path) == r["input_sha256"], "wrong input_sha256 pin")
        ini = parse_ini(path)
        run, phys, obs = ini["run"], ini["physics"], ini["observe"]
        require(
            phys.pop("frozen_base", 0) == int(r["base"] == "frozen")
            and run.pop("base_seed") == r["base_seed"],
            "wrong base or kinetic seed",
        )
        for k, default in (("stop_rule", "max_time"), ("write_xyz", 1), ("write_log", 1)):
            run.setdefault(k, default)
        phys.setdefault("detached_removal_every", 0)
        phys.setdefault("dissolution_prefactor_Hz", 0.0)
        obs.setdefault("snapshots", 0)
        obs.setdefault("event_counts", 1)
        obs.setdefault("targets_s", [2.0])
        if reference is None:
            reference = ini
        require(ini == reference, "unmatched effective settings across arms")


def execute(plan_path: Path, tag: str | None = None) -> dict[str, Record]:
    single(plan_path)
    plan_hash = sha(plan_path)
    plan = read(plan_path)
    root = plan_path.resolve().parent
    runs = plan_runs(plan)
    paired_settings(root, runs)
    if not tag:
        observed = {p.parent.name for p in root.glob("*/receipt.json")}
        require(observed == set(runs), "missing or unexpected run receipts")
    results = {}
    ids: set[str] = set()
    for key in [tag] if tag else runs:
        r = runs[key]
        run = root / key
        binary, slab, ini = preflight(root, plan, r)
        build = observer_build(binary)
        done = run / "receipt.json"
        pins = {
            "input.ini": r["input_sha256"],
            "slab.kmcinit": r["slab_sha256"],
            "builder.json": r["builder_sha256"],
        }
        marker = dict(plan_sha256=plan_hash, tag=key)
        if tag:
            require({p.name for p in run.iterdir()} == set(pins), "run directory is not fresh")
            check_identity(binary, build)
            stage(run, marker, pins)
            launch(binary, run)
        allowed = set(pins) | {"inputs", "started.json", "replica_0000", "aggregate_summary.json"}
        if not tag:
            allowed.add("receipt.json")
        require({p.name for p in run.iterdir()} == allowed, "unexpected or missing run files")
        started = run / "started.json"
        start = read(started)
        uid = start["launch_id"]
        require(
            re.fullmatch("[0-9a-f]{32}", uid)
            and uid not in ids
            and start == {**marker, "launch_id": uid}
            and started.stat().st_mtime_ns >= plan_path.stat().st_mtime_ns,
            "stale start marker",
        )
        ids.add(uid)
        outputs = [run / "aggregate_summary.json", *(run / "replica_0000").iterdir()]
        for path in outputs:
            single(path)
            require(path.stat().st_mtime_ns >= started.stat().st_mtime_ns, "stale output")
        expected = receipt(run, plan_hash)
        if not tag:
            require(matches(read(done), expected), "bad receipt")
            require(
                done.stat().st_mtime_ns >= max(p.stat().st_mtime_ns for p in outputs),
                "stale receipt",
            )
        result = validate(root, plan, r, slab, ini)
        verify_inputs(run, pins)
        single(plan_path)
        require(
            sha(plan_path) == plan_hash
            and observer_build(binary) == build
            and build["binary_sha256"] == plan["builds"][r["model"]]["binary_sha256"]
            and read(started) == start
            and receipt(run, plan_hash) == expected,
            "launch identities changed",
        )
        if tag:
            tmp = run / "receipt.tmp"
            with tmp.open("x") as fp:
                json.dump(expected, fp)
            tmp.rename(done)
        results[key] = {**r, **result}
    return results


def aggregate(results: dict[str, Record]) -> list[Record]:
    """Keep endpoints separate. A missing native observation has its own denominator."""
    groups: dict[tuple[str, int, str], list[Record]] = {}
    for run in results.values():
        key = run["model"], run["cr_pct"], run["base"]
        groups.setdefault(key, []).append(run)
    return [
        dict(
            model=model,
            cr_pct=pct,
            base=base,
            seeds=sorted(r["seed"] for r in group),
            n=len(group),
            bottom=sum(r["bottom_dissolved_cr"] > 0 for r in group),
            wet_attached_bottom=sum(r["first_wet_attached_bottom_s"] is not None for r in group),
            mean_chemical_loss=sum(r["chemical_loss"] for r in group) / len(group),
            n_legacy=sum(r["legacy"]["strict"] is not None for r in group),
            strict_resolved=sum(
                r["legacy"]["strict"] == "PARTING_STRICT" and r["legacy"]["resolved"] for r in group
            ),
            mean_attached_ni=sum(r["retained"]["attached_ni"] for r in group) / len(group),
        )
        for (model, pct, base), group in sorted(groups.items())
    ]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument(
        "--run", metavar="TAG", help="launch just this run in its fresh input directory"
    )
    args = parser.parse_args()
    accepted = execute(args.plan, args.run)
    output: Record = {"runs": accepted}
    if not args.run:
        output["groups"] = aggregate(accepted)
    print(json.dumps(output, indent=2, allow_nan=False))
