"""Codegen — turn a ModelSpec into the runtime's `proclist.c`.

In v0.2 the codegen has a single responsibility: emit
`generated/proclist.c` (and a small companion `proclist.h`) for a given
model spec. The proclist bundles four pieces of generated C that the
M-B emitters produce from a list[Process]:

1. **Process enum** (`emit_process_enum`) — `enum { P_<name>, ...,
   N_PROCS };`
2. **Rate table** (`emit_rate_table`) — `static const RateConst
   rate_table[N_PROCS] = { ... };` storing per-Process `{prefactor_Hz,
   Ea_eV}`. The Arrhenius rate is computed by the runtime at startup from
   the *runtime* temperature (`physics.temperature_K`) — NOT baked at
   codegen time, so one compiled binary runs at any T.
3. **Apply functions + dispatch table** (`emit_apply_actions`) — one
   `apply_actions_<name>` per Process; `apply_table[N_PROCS]` indexed
   by P_<name>.
4. **Decision tree** (`compile_decision_tree`) — `void touchup_a(lat,
   st, as, site)` that calls `avail_sites_add` for every eligible
   Process at the given anchor site.

The pipeline:

  spec.rate_data.family_table (CSV)
    → translator.load_family_rate_table → list[FamilyBucketRow]
    → translator.translate_all           → list[Process]
    → emit_*                             → string
    → write generated/proclist.{c,h}

This replaces the M1-era cube codegen which emitted four separate
templates (events.h, ratetable.h, ratetable.c, avail.c). The cube
files and templates are scheduled for deletion in M-D.2.
"""

from __future__ import annotations

import re
from collections.abc import Callable
from pathlib import Path
from typing import Any

from pylatkmc.decision_tree import (
    compile_decision_tree,
    emit_apply_actions,
    emit_process_enum,
    emit_rate_table,
)
from pylatkmc.dissolution_rate import DissolutionParams, load_params
from pylatkmc.exchange import translate_exchange_family
from pylatkmc.processes import ANCHOR_COORD, OCCUPIED, Process
from pylatkmc.rate_expression import KB_EV_PER_K
from pylatkmc.spec import DissolutionSpec, ModelSpec
from pylatkmc.translator import (
    landing_gate_threshold,
    load_family_rate_table,
    observation_channel_collisions,
    translate_all,
    translate_dissolution_family,
)

# ---------------------------------------------------------------------------
# kmos-style #@-prefixed template preprocessor (kept for backwards compat;
# unused by the new generate() but referenced by some legacy tests until
# M-E cleanup).
# ---------------------------------------------------------------------------

_TEMPLATES_DIR = Path(__file__).resolve().parent / "templates"
_PREFIX = "#@"


def evaluate_template(template: str, **context: Any) -> str:
    """kmos-style preprocessor (legacy; superseded by string-builder
    M-B emitters). See git history for the original docstring; kept
    around for tests that still reference it."""
    namespace: dict[str, Any] = dict(context)
    namespace["result"] = ""

    python_src: list[str] = []
    for raw_line in template.splitlines(keepends=True):
        lstripped = raw_line.lstrip()
        indent_len = len(raw_line) - len(lstripped)
        indent = raw_line[:indent_len]

        if lstripped.startswith(_PREFIX + " "):
            literal = lstripped[len(_PREFIX) + 1 :]
            if literal.endswith("\n"):
                literal = literal[:-1]
            emit = "f" + repr(literal)
            python_src.append(f"{indent}result += {emit}\n")
            python_src.append(f'{indent}result += "\\n"\n')
        elif lstripped.rstrip("\n") == _PREFIX:
            python_src.append(f'{indent}result += "\\n"\n')
        else:
            python_src.append(raw_line)

    compiled_src = "".join(python_src)
    try:
        exec(compile(compiled_src, "<template>", "exec"), namespace)
    except Exception as e:
        raise RuntimeError(
            f"evaluate_template failed: {e}\n\n"
            f"----- compiled Python -----\n{compiled_src}\n"
            f"---------------------------"
        ) from e
    result = namespace["result"]
    if not isinstance(result, str):
        raise TypeError("template result must be a string")
    return result


def render_template_file(template_name: str, spec: ModelSpec, **extra: Any) -> str:
    """Legacy: render a .tmpl file. Kept for back-compat; new pipeline
    in `generate()` doesn't use templates."""
    path = _TEMPLATES_DIR / f"{template_name}.tmpl"
    if not path.is_file():
        raise FileNotFoundError(f"template not found: {path}")
    return evaluate_template(path.read_text(), spec=spec, **extra)


# ---------------------------------------------------------------------------
# proclist.c emission
# ---------------------------------------------------------------------------


_PROCLIST_C_PREAMBLE = """\
/* proclist.c — GENERATED from {spec_name}.kmcspec.toml.
 *
 * DO NOT EDIT. Regenerate with `pylatkmc-gen build {spec_name}.kmcspec.toml`.
 *
 * This file is the heart of the pylatkmc v2 pattern-DB runtime: it
 * bundles the per-model Process catalogue (translated from the curated
 * FCC family CSV) into a single C compilation unit consumed by the
 * runtime backbone in `runtime/src/core/`.
 *
 * Contents (in order):
 *   1. enum {{ P_<name>, ..., N_PROCS }}      — Process IDs
 *   2. static const RateConst rate_table[]   — per-proc {{prefactor_Hz, Ea_eV}}.
 *      The Arrhenius rate is computed by the runtime at startup from the
 *      *runtime* temperature (physics.temperature_K), NOT baked here. The
 *      prefactor is the per-family Vineyard ν₀ (style=htst) or the global
 *      k0 = {k0_Hz:.3e} Hz fallback. Spec reference T = {temperature_K} K.
 *   3. static HopOutcome apply_actions_<name>(...)  — one per Process
 *      (calls state_apply_actions on a StateAction[] from each Process's
 *      actions list)
 *   4. static const ApplyFn apply_table[N_PROCS]    — dispatch table
 *   5. void touchup_a(lat, st, as, site)            — decision tree
 *
 * The runtime calls `touchup_a(...)` for each active site in
 * active_filter to enrol firing Processes via avail_sites_add. After
 * BKL selects (proc, site), the runtime calls apply_table[proc](st, lat,
 * site) to apply the actions atomically.
 */
#include <stdint.h>

#include "events_base.h"     /* SP_VACANT, SP_NI, SP_FE, SP_CR */
#include "coord_codes.h"     /* NeighbourCode enum, N_NEIGHBOUR_CODES */
#include "lattice.h"         /* struct Lattice */
#include "state.h"           /* struct State, StateAction, state_apply_actions */
#include "avail_sites.h"     /* AvailSites, avail_sites_add */

"""


_PROCLIST_H_TEMPLATE = """\
/* proclist.h — GENERATED from {spec_name}.kmcspec.toml.
 *
 * DO NOT EDIT. Regenerate with `pylatkmc-gen build {spec_name}.kmcspec.toml`.
 *
{rate_law_comment} * Public interface: just enough symbols for the runtime backbone
 * (kmc.c, replica.c, main.c) to call into proclist.c. Internal
 * symbols (apply_actions_<name>, the decision-tree helpers) stay
 * `static` inside proclist.c.
 *
 * The N_PROCS macro and the rate_table sizing are exposed so the
 * runtime can configure avail_sites at startup.
 */
#ifndef PYLATKMC_PROCLIST_H
#define PYLATKMC_PROCLIST_H

#include <stdint.h>
#include <math.h>

#include "lattice.h"
#include "state.h"
#include "avail_sites.h"

/* Boltzmann constant in eV/K. GENERATED from
 * pylatkmc.rate_expression.KB_EV_PER_K — the single source of truth shared
 * by the Python codegen and this C runtime, so the two cannot drift. */
#define PYLATKMC_KB_EV_PER_K {kb_ev_per_k:.10e}

{ceiling_block}{hop_gate_block}/* Number of Processes in this model. Defined by the generated enum
 * in proclist.c; exposed here as a const for sizeof / loop bounds. */
extern const int32_t pylatkmc_n_procs;

/* Rate table: per-Process Arrhenius **prefactor** (Hz = s^-1) + activation
 * energy (eV). The rate k = prefactor_Hz * exp(-Ea_eV / (kB * T)) is computed
 * by the runtime at startup from the *runtime* temperature
 * (physics.temperature_K in input.ini) via rateconst_eval() below — NOT baked
 * at codegen time. One compiled binary therefore runs at any temperature.
 *
 * Declared as a pointer (not an array) so the storage in proclist.c can
 * be a `const RateConst *const` alias to a file-static array.
 *
 * NOTE: this typedef MUST stay layout-identical to the copy emitted by
 * pylatkmc.decision_tree.emit_rate_table into proclist.c (which does not
 * include this header). The _Static_assert below guards against drift. */
typedef struct {{ double prefactor_Hz; double Ea_eV; int32_t is_electrochemical; int32_t _pad; }} RateConst;
_Static_assert(sizeof(RateConst) == 24, "RateConst layout drift vs proclist.c");
extern const RateConst *const pylatkmc_rate_table;

{rateconst_eval_block}
/* HopOutcome: returned by every apply function. The runtime uses
 * v_origin / v_dest to update unwrapped_xyz for MSD tracking on simple
 * hops; multi-vacancy concerted events return -1 in both fields and
 * the runtime skips the MSD update. */
typedef struct {{ int v_origin; int v_dest; }} HopOutcome;

typedef HopOutcome (*ApplyFn)(struct State *st, const struct Lattice *lat, int site);
extern const ApplyFn *const pylatkmc_apply_table;

/* Decision tree: enrol every eligible Process at `site` into `as`. */
void touchup_a(const struct Lattice *lat, const struct State *st,
               struct AvailSites *as, int site);

{channel_block}#endif /* PYLATKMC_PROCLIST_H */
"""


def _build_proclist_c(processes: list[Process], spec: ModelSpec) -> str:
    """Bundle the M-B emitters into a single proclist.c source string."""
    rd = spec.rate_data
    preamble = _PROCLIST_C_PREAMBLE.format(
        spec_name=spec.name,
        temperature_K=rd.temperature_K,
        k0_Hz=rd.k0_Hz,
    )
    body = (
        emit_process_enum(processes)
        + "\n"
        + emit_rate_table(processes)
        + "\n"
        + emit_apply_actions(processes)
        + "\n"
        + compile_decision_tree(processes, "touchup_a")
    )
    # Expose pylatkmc_n_procs / pylatkmc_rate_table / pylatkmc_apply_table
    # as `extern`-able linkage. The internal `rate_table` / `apply_table`
    # arrays are file-static; we re-export them through public wrappers.
    n_procs = max(1, len(processes))  # avoid `[0]` arrays — C forbids
    public_glue = """

/* ---- Public linkage (mirrored in proclist.h) ----
 *
 * The internal `rate_table` / `apply_table` are file-static. The runtime
 * accesses them through these `pylatkmc_*` aliases, decoupling the
 * call site from the static-storage symbols.
 */
const int32_t pylatkmc_n_procs = (int32_t)N_PROCS;
const RateConst *const pylatkmc_rate_table = rate_table;
const ApplyFn   *const pylatkmc_apply_table = apply_table;
"""
    if not processes:
        # Empty case: rate_table / apply_table aren't emitted, fall back to NULL.
        public_glue = """

const int32_t pylatkmc_n_procs = 0;
const RateConst *const pylatkmc_rate_table = NULL;
const ApplyFn   *const pylatkmc_apply_table = NULL;
"""
    _ = n_procs  # silence unused
    return preamble + body + public_glue


_HOP_GATE_BLOCK = """\
/* Hop landing-site gate. GENERATED because every hop Process in proclist.c
 * carries it: a hop fires only if its mover keeps >= this many occupied 1NN
 * at the landing site, excluding its own origin. Absent = ungated model
 * (atoms can hop to unsupported sites). */
#define PYLATKMC_HOP_MIN_FINAL_COORDINATION {m}

"""


def _hop_min_final_coordination(processes: list[Process]) -> int:
    """The landing-site gate m that the EMITTED Processes actually enforce.

    A hop is a Process that fills the vacant anchor from exactly one other
    coord (its origin). Its enforced m is its largest ``ANCHOR 1nn Occupied >=``
    count minus the origin's own contribution (1 for a 1NN origin, 0 for 2NN).
    Returns the minimum over all hops, or 0 if there are no hops or any hop is
    ungated: the guarantee holds only if EVERY hop carries the gate. Derived
    from the Processes, not the spec, so a generator that forgets to pass
    ``min_final_coordination`` is detectable from proclist.h.
    """
    enforced: list[int] = []
    for p in processes:
        fills_anchor = any(a.coord == ANCHOR_COORD and a.before == "Vacant" for a in p.actions)
        origins = [
            a.coord
            for a in p.actions
            if a.coord != ANCHOR_COORD and a.before != "Vacant" and a.after == "Vacant"
        ]
        if not (fills_anchor and len(origins) == 1):
            continue  # not a hop (e.g. dissolution)
        gates = [
            sc.count
            for sc in p.shell_conditions
            if sc.op == "ge"
            and sc.species == OCCUPIED
            and sc.shell == "1nn"
            and sc.coord == ANCHOR_COORD
        ]
        if not gates:
            return 0
        enforced.append(max(gates) - landing_gate_threshold(origins[0], 0))
    return max(0, min(enforced)) if enforced else 0


# ---------------------------------------------------------------------------
# Dissolution rate law ([dissolution].rate_law).
#
# The law fills three slots of _PROCLIST_H_TEMPLATE: {rate_law_comment} (a
# header-comment tag), {ceiling_block} (the ceiling #define, directly before
# {hop_gate_block}) and {rateconst_eval_block}. Under the default law
# ("clamped") the first two are empty and the third is the pre-rate_law
# rateconst_eval, so the default proclist.h is unchanged byte for byte. The
# RateConst typedef is NOT a slot: it has one layout under every law (and must
# stay identical to decision_tree.emit_rate_table's copy in proclist.c).
# proclist.c is law-independent.
# ---------------------------------------------------------------------------

_RATE_LAW_DEFAULT = "clamped"

# Rendered verbatim (not .format()-ed), so braces are single.
_RATECONST_EVAL_CLAMPED = """\
/* Evaluate one Process's rate (Hz) at temperature T_K (Kelvin) and applied
 * overpotential phi_eV (eV). This is the single place the runtime un-bakes a
 * rate from a prefactor.
 *
 * For an electrochemical dissolution Process, the overpotential lowers the
 * baked bare barrier: k = prefactor * exp(-(Ea - phi) / (kB*T)), clamped at a
 * barrierless floor (Ea - phi >= 0). Non-electrochemical Processes ignore phi,
 * recovering the plain Arrhenius rate (so existing models are unaffected when
 * phi = 0). */
static inline double rateconst_eval(RateConst rc, double T_K, double phi_eV) {
    double Ea = rc.Ea_eV - (rc.is_electrochemical ? phi_eV : 0.0);
    if (Ea < 0.0) Ea = 0.0;
    return rc.prefactor_Hz * exp(-Ea / (PYLATKMC_KB_EV_PER_K * T_K));
}
"""

_RATECONST_EVAL_TAFEL_CEILING = """\
/* Evaluate one Process's rate (Hz) at temperature T_K (Kelvin) and applied
 * overpotential phi_eV (eV). This is the single place the runtime un-bakes a
 * rate from a prefactor.
 *
 * Dissolution rate law "tafel_ceiling" ([dissolution].rate_law): for an
 * electrochemical dissolution Process the overpotential lowers the baked bare
 * barrier with NO barrierless floor, and the rate is capped at
 * PYLATKMC_DISSOLUTION_CEILING_HZ:
 *     k = min(ceiling, prefactor * exp(-(Ea - phi) / (kB*T))).
 * Non-electrochemical Processes ignore phi and keep the plain Arrhenius rate
 * with the same Ea >= 0 floor as the default "clamped" law (bit-identical
 * hop rates under either law). */
static inline double rateconst_eval(RateConst rc, double T_K, double phi_eV) {
    if (rc.is_electrochemical) {
        double k = rc.prefactor_Hz * exp(-(rc.Ea_eV - phi_eV) / (PYLATKMC_KB_EV_PER_K * T_K));
        return (k < PYLATKMC_DISSOLUTION_CEILING_HZ) ? k : PYLATKMC_DISSOLUTION_CEILING_HZ;
    }
    double Ea = rc.Ea_eV;
    if (Ea < 0.0) Ea = 0.0;
    return rc.prefactor_Hz * exp(-Ea / (PYLATKMC_KB_EV_PER_K * T_K));
}
"""

_TAFEL_CEILING_COMMENT = """\
 * Dissolution rate law: tafel_ceiling ([dissolution].rate_law in the spec;
 * ceiling_Hz = {ceiling}). Electrochemical Processes run
 * k = min(PYLATKMC_DISSOLUTION_CEILING_HZ, prefactor*exp(-(Ea - phi)/(kB*T)))
 * with no barrierless floor; see rateconst_eval() below.
 *
"""

_TAFEL_CEILING_BLOCK = """\
/* Dissolution rate ceiling (Hz) for rate_law = tafel_ceiling. GENERATED from
 * [dissolution].ceiling_Hz in the spec. */
#define PYLATKMC_DISSOLUTION_CEILING_HZ {ceiling}

"""


_CHANNEL_BLOCK = """\
/* Observation channels. GENERATED from each Process's `channel` label
 * (hops: <family_id>_<mover>, dissolution: dissolution_<mover>, otherwise the
 * family_id; always a C identifier): one channel per distinct label, numbered in
 * sorted label order. Read only by runtime/src/core/observe.c in
 * PYLATKMC_OBSERVE builds, which defines PYLATKMC_OBSERVE_TABLES before
 * including this header; every other translation unit skips the block, so
 * builds without the option are unchanged. pylatkmc_proc_channel[p] is the
 * channel of Process p; PYLATKMC_N_PROC_CHANNELS must equal pylatkmc_n_procs. */
#ifdef PYLATKMC_OBSERVE_TABLES
#define PYLATKMC_N_CHANNELS {n_channels}
#define PYLATKMC_N_PROC_CHANNELS {n_procs}
static const char *const pylatkmc_channel_names[{names_len}] = {{
{names}
}};
static const uint16_t pylatkmc_proc_channel[{procs_len}] = {{
{proc_channel}
}};
#endif /* PYLATKMC_OBSERVE_TABLES */

"""


def _ceiling_override_warning(d: DissolutionSpec) -> str:
    """The codegen warning for a ``tafel_ceiling`` spec: the spec validator
    checked ``ceiling_Hz > nu_E_Hz``, but the runtime override
    ``physics.dissolution_prefactor_Hz`` replaces nu_E without that check."""
    return (
        f"pylatkmc-gen: warning: the ceiling check (ceiling_Hz {d.ceiling_Hz!r} > nu_E_Hz "
        f"{d.nu_E_Hz!r}) covers the spec only; a run with physics.dissolution_prefactor_Hz "
        f">= {d.ceiling_Hz!r} bypasses it. The ceiling caps the rate after the exponential, "
        f"so such a prefactor pins at the ceiling every dissolution whose barrier Ea - phi "
        f"is at most kB*T*ln(prefactor/ceiling_Hz), not only barrierless ones; larger "
        f"barriers still give prefactor*exp(-(Ea - phi)/(kB*T)) below it"
    )


def dissolution_rate_law(spec: ModelSpec) -> tuple[str, float | None]:
    """The ``(rate_law, ceiling_Hz)`` the generated ``rateconst_eval`` applies.

    ``("clamped", None)`` when the spec has no ``[dissolution]`` block.
    """
    d = spec.dissolution
    if d is None:
        return _RATE_LAW_DEFAULT, None
    return d.rate_law, d.ceiling_Hz


def _rate_law_slots(spec: ModelSpec) -> dict[str, str]:
    """The three rate-law slot values of _PROCLIST_H_TEMPLATE for ``spec``."""
    rate_law, ceiling_Hz = dissolution_rate_law(spec)
    if rate_law == _RATE_LAW_DEFAULT:
        return {
            "rate_law_comment": "",
            "ceiling_block": "",
            "rateconst_eval_block": _RATECONST_EVAL_CLAMPED,
        }
    if rate_law != "tafel_ceiling" or ceiling_Hz is None:
        raise ValueError(f"unsupported dissolution rate_law {rate_law!r} (ceiling {ceiling_Hz!r})")
    ceiling = repr(float(ceiling_Hz))  # shortest round-trip literal, valid C
    return {
        "rate_law_comment": _TAFEL_CEILING_COMMENT.format(ceiling=ceiling),
        "ceiling_block": _TAFEL_CEILING_BLOCK.format(ceiling=ceiling),
        "rateconst_eval_block": _RATECONST_EVAL_TAFEL_CEILING,
    }


def channel_table(processes: list[Process]) -> tuple[list[str], list[int]]:
    """(channel names, channel id of each Process). IDs index the sorted
    distinct labels, so they depend only on the label set, never on hashing
    or on the order of `processes`."""
    names = sorted({p.channel for p in processes})
    index = {name: i for i, name in enumerate(names)}
    return names, [index[p.channel] for p in processes]


_C_IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*\Z")


def _channel_block(processes: list[Process]) -> str:
    names, ids = channel_table(processes)
    # The names go into C string literals unescaped. Process validates the
    # label, but model_construct / model_copy(update=...) skip validation.
    bad = [n for n in names if not isinstance(n, str) or not _C_IDENTIFIER.match(n)]
    if bad:
        raise ValueError(f"observation channel labels must be C identifiers: {bad!r}")
    # Sanitising labels into identifiers can merge distinct families' channels.
    collisions = observation_channel_collisions(processes)
    if collisions:
        raise ValueError(
            "distinct families/movers would share one observation channel after "
            f"translator.observation_channel made them C identifiers: {collisions!r}; "
            "rename a family_id or give its Processes an explicit channel"
        )
    if len(names) > 0xFFFF:
        raise ValueError(f"{len(names)} observation channels; the table holds at most 65535")
    per_line = 20
    id_lines = [
        "    " + ", ".join(str(i) for i in ids[k : k + per_line]) + ","
        for k in range(0, len(ids), per_line)
    ]
    return _CHANNEL_BLOCK.format(
        n_channels=len(names),
        n_procs=len(ids),
        # C forbids zero-length arrays; an empty model gets one unused entry.
        names_len=max(1, len(names)),
        procs_len=max(1, len(ids)),
        names="\n".join(f'    "{n}",' for n in names) or '    "",',
        proc_channel="\n".join(id_lines) or "    0,",
    )


def _build_proclist_h(spec: ModelSpec, processes: list[Process] | None = None) -> str:
    """Render proclist.h. `processes` (the list emitted into proclist.c) decides
    whether `PYLATKMC_HOP_MIN_FINAL_COORDINATION` is defined and fills the
    observation channel table; omitted (as in older out-of-repo generators)
    means no macro, i.e. an ungated model, and no channel table, so a
    PYLATKMC_OBSERVE build of that header fails to compile. The dissolution
    rate law comes from the spec (see `_rate_law_slots`)."""
    m = _hop_min_final_coordination(processes) if processes else 0
    return _PROCLIST_H_TEMPLATE.format(
        spec_name=spec.name,
        kb_ev_per_k=KB_EV_PER_K,
        hop_gate_block=_HOP_GATE_BLOCK.format(m=m) if m > 0 else "",
        **_rate_law_slots(spec),
        channel_block=_channel_block(processes) if processes is not None else "",
    )


# ---------------------------------------------------------------------------
# Public entry point
# ---------------------------------------------------------------------------


def _resolve_family_csv(spec: ModelSpec, spec_path: Path | None) -> Path:
    """Resolve `spec.rate_data.family_table` (which may be relative to the
    spec file's parent directory)."""
    csv = spec.rate_data.family_table
    if csv is None:
        raise ValueError(
            f"Spec {spec.name!r} has no rate_data.family_table; pylatkmc v0.2 "
            f"requires the curated FCC family CSV to translate Processes."
        )
    csv = Path(csv)
    if not csv.is_absolute() and spec_path is not None:
        csv = (spec_path.parent / csv).resolve()
    if not csv.is_file():
        raise FileNotFoundError(
            f"Spec {spec.name!r}: rate_data.family_table not found at {csv}. "
            f"Vendor the curated rate_lookup_table_family.csv under the model's "
            f"data/ directory (as models/ni_example does) or point family_table "
            f"at an existing file."
        )
    return csv


def _build_dissolution_processes(spec: ModelSpec, diss_spec: DissolutionSpec) -> list[Process]:
    """Load the ε table, build DissolutionParams from the spec, validate that
    every occupied species pair has a per-bond energy, and translate the
    analytical dissolution family into Processes.

    The spec fields (nu_E_Hz, min/max_coordination) are authoritative over the
    ε table's [meta]; the table is consulted only for the per-bond ε values.
    The rate law (``rate_law``/``ceiling_Hz``) is deliberately NOT passed: it
    lives only in the generated C ``rateconst_eval`` (proclist.h). Its only
    Python-side reach would be the diagnostic ``Process.rate_constant``, which
    the translator evaluates at phi = 0, where both laws agree (E_bare >= 0
    gives k <= nu_E_Hz < ceiling_Hz, the latter enforced by the spec validator).
    """
    table = load_params(diss_spec.epsilon_table)
    params = DissolutionParams(
        epsilon=table.epsilon,
        nu_E_Hz=diss_spec.nu_E_Hz,
        phi_eV=diss_spec.default_phi_eV,
        min_coordination=diss_spec.min_coordination,
        max_coordination=diss_spec.max_coordination,
    )
    occupied = [s for s in spec.species if s != "Vacant"]
    missing = sorted(
        {
            tuple(sorted((a, b)))
            for i, a in enumerate(occupied)
            for b in occupied[i:]
            if tuple(sorted((a, b))) not in params.epsilon
        }
    )
    if missing:
        raise ValueError(
            f"dissolution: epsilon_table {diss_spec.epsilon_table} is missing "
            f"per-bond energies for species pairs {missing} (model species: "
            f"{occupied}). Add them to the [epsilon_eV_per_bond] table."
        )
    return translate_dissolution_family(
        params,
        spec.species,
        T_K=spec.rate_data.temperature_K,
        shell=diss_spec.shell,
    )


def build_processes(
    spec: ModelSpec,
    spec_path: Path | None = None,
    log: Callable[[str], None] = print,
) -> list[Process]:
    """The Processes `generate` emits for `spec`, in emission order: the
    translated catalogue hops, then the dissolution family if enabled, then
    the exchange family if enabled.
    `log` receives the progress lines `pylatkmc-gen build` prints."""
    family_csv = _resolve_family_csv(spec, spec_path)

    rows = load_family_rate_table(family_csv)
    m = spec.rate_data.hop_min_final_coordination
    processes = translate_all(
        rows,
        k0_Hz=spec.rate_data.k0_Hz,
        T_K=spec.rate_data.temperature_K,
        style=spec.rate_data.prefactor_style,
        on_unknown_family=lambda f: log(f"pylatkmc-gen: skipping unknown family {f!r}"),
        on_gated_family=lambda f, nb, ne: log(
            f"pylatkmc-gen: skipping gated family {f!r} ({nb} buckets, {ne} catalogue events)"
        ),
        min_final_coordination=m,
    )
    if m > 0:
        log(
            f"pylatkmc-gen: hop landing-site gate ON: rate_data.hop_min_final_coordination = {m} "
            f"({len(processes)} hop Processes gated; proclist.h defines "
            f"PYLATKMC_HOP_MIN_FINAL_COORDINATION {_hop_min_final_coordination(processes)})"
        )

    # Append the analytical electrochemical dissolution family (if enabled).
    if spec.dissolution is not None and spec.dissolution.enabled:
        diss = _build_dissolution_processes(spec, spec.dissolution)
        log(f"pylatkmc-gen: + {len(diss)} dissolution Processes")
        if spec.dissolution.rate_law != _RATE_LAW_DEFAULT:
            log(
                f"pylatkmc-gen: dissolution rate_law = {spec.dissolution.rate_law} "
                f"(ceiling_Hz = {spec.dissolution.ceiling_Hz!r})"
            )
            log(_ceiling_override_warning(spec.dissolution))
        processes = processes + diss

    # Append the surface place-exchange family (if enabled; opt-in, off by default).
    if spec.exchange is not None and spec.exchange.enabled:
        exch = translate_exchange_family(spec.exchange, spec.rate_data.temperature_K)
        log(
            f"pylatkmc-gen: + {len(exch)} exchange Processes "
            f"({'/'.join(spec.exchange.species)}, Ea_eV = {spec.exchange.Ea_eV!r}, "
            f"prefactor_Hz = {spec.exchange.prefactor_Hz!r})"
        )
        processes = processes + exch

    return processes


def generate(spec: ModelSpec, out_dir: str | Path, spec_path: Path | None = None) -> list[Path]:
    """Render `proclist.c` + `proclist.h` for `spec` and write them to
    `out_dir`. Returns the list of written paths.

    Pipeline:
      1. Load the family-rate-table CSV (path from spec.rate_data.family_table,
         resolved relative to `spec_path` if given).
      2. translate_all → list[Process].
      3. emit_process_enum + emit_rate_table + emit_apply_actions +
         compile_decision_tree → C source string.
      4. Wrap with the proclist.c preamble + public-linkage glue.
      5. Write proclist.c and proclist.h, overwriting any existing files.

    `spec_path` is used to resolve relative paths in
    `spec.rate_data.family_table`. Pass it from `pylatkmc-gen build` so
    relative CSV paths stay anchored at the spec file's directory.
    """
    out = Path(out_dir).resolve()
    out.mkdir(parents=True, exist_ok=True)

    processes = build_processes(spec, spec_path)

    written: list[Path] = []

    proclist_c = _build_proclist_c(processes, spec)
    proclist_c_path = out / "proclist.c"
    proclist_c_path.write_text(proclist_c)
    written.append(proclist_c_path)

    proclist_h = _build_proclist_h(spec, processes)
    proclist_h_path = out / "proclist.h"
    proclist_h_path.write_text(proclist_h)
    written.append(proclist_h_path)

    return written
