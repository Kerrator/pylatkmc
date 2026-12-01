"""Tests for the decision-tree codegen (M-B + M-D-Prep updates)."""

from __future__ import annotations

import re
import subprocess
import sys

import pytest

from pylatkmc.decision_tree import (
    compile_decision_tree,
    emit_apply_actions,
    emit_process_enum,
    emit_rate_table,
)
from pylatkmc.processes import Action, Condition, CoordOffset, Process

ANCHOR = CoordOffset(code="NC_ANCHOR")
PX = CoordOffset(code="NC_NN1_PX")
MX = CoordOffset(code="NC_NN1_MX")
PY = CoordOffset(code="NC_NN1_PY")
NN2_PX = CoordOffset(code="NC_NN2_PX")


def _vac_to(direction: CoordOffset, mover: str = "Ni", name_suffix: str = "") -> Process:
    """Vacancy at anchor + mover at `direction` → swap. Process name is
    derived from the direction's NeighbourCode for stable C identifiers."""
    code = direction.code.removeprefix("NC_").lower()
    name = f"hop_{code}{name_suffix}"
    return Process(
        name=name,
        family_id="testfam",
        Ea_eV=0.6,
        rate_constant=1.0e7,
        conditions=(
            Condition(coord=ANCHOR, species="Vacant"),
            Condition(coord=direction, species=mover),
        ),
        actions=(
            Action(coord=ANCHOR, before="Vacant", after=mover),
            Action(coord=direction, before=mover, after="Vacant"),
        ),
    )


# ---------------------------------------------------------------------------
# emit_process_enum
# ---------------------------------------------------------------------------


def test_enum_includes_n_procs() -> None:
    procs = [_vac_to(PX), _vac_to(PY)]
    out = emit_process_enum(procs)
    assert "P_hop_nn1_px" in out
    assert "P_hop_nn1_py" in out
    assert "N_PROCS" in out


def test_enum_empty_list() -> None:
    assert "N_PROCS = 0" in emit_process_enum([])


# ---------------------------------------------------------------------------
# emit_rate_table
# ---------------------------------------------------------------------------


def test_rate_table_has_one_entry_per_process() -> None:
    procs = [_vac_to(PX), _vac_to(PY)]
    out = emit_rate_table(procs)
    assert out.count("[P_hop") == 2
    assert ".prefactor_Hz = 1.0000000000e+07" in out
    assert ".Ea_eV = 0.600000" in out


def test_rate_table_rejects_string_expression() -> None:
    """Bystander-modulated rates aren't supported yet (planned: M-A++)."""
    p = Process(
        name="boost",
        family_id="x",
        Ea_eV=0.5,
        rate_constant="k0 * exp(-Ea/kT) * boost",
        conditions=(Condition(coord=ANCHOR, species="Vacant"),),
        actions=(Action(coord=ANCHOR, before="Vacant", after="Ni"),),
    )
    with pytest.raises(NotImplementedError, match="Bystander"):
        emit_rate_table([p])


# ---------------------------------------------------------------------------
# emit_apply_actions
# ---------------------------------------------------------------------------


def test_apply_actions_one_function_per_process() -> None:
    procs = [_vac_to(PX), _vac_to(PY)]
    out = emit_apply_actions(procs)
    assert (
        "static HopOutcome apply_actions_hop_nn1_px(State *st, const Lattice *lat, int site)" in out
    )
    assert (
        "static HopOutcome apply_actions_hop_nn1_py(State *st, const Lattice *lat, int site)" in out
    )
    assert "static const ApplyFn apply_table[N_PROCS]" in out


def test_apply_actions_anchor_uses_site_directly() -> None:
    """The anchor coord (NC_ANCHOR) → `site` in the StateAction.site
    field; the +x direction uses `coord_table` lookup."""
    procs = [_vac_to(PX)]
    out = emit_apply_actions(procs)
    # The anchor StateAction's .site field is `site` (not a coord_table lookup).
    assert ".site = site," in out
    # The +x StateAction's .site field uses coord_table.
    assert "coord_table[site * N_NEIGHBOUR_CODES + NC_NN1_PX]" in out


def test_apply_actions_multi_site_emits_n_assignments() -> None:
    """A 3-action Process emits a StateAction[3] array."""
    p = Process(
        name="triple",
        family_id="x",
        Ea_eV=0.9,
        rate_constant=1e10,
        conditions=(
            Condition(coord=ANCHOR, species="Vacant"),
            Condition(coord=PX, species="Ni"),
            Condition(coord=PY, species="Ni"),
        ),
        actions=(
            Action(coord=ANCHOR, before="Vacant", after="Ni"),
            Action(coord=PX, before="Ni", after="Vacant"),
            Action(coord=PY, before="Ni", after="Vacant"),
        ),
    )
    out = emit_apply_actions([p])
    body_match = re.search(
        r"apply_actions_triple\(State \*st, const Lattice \*lat, int site\) \{(.*?)^}",
        out,
        re.DOTALL | re.MULTILINE,
    )
    assert body_match is not None
    body = body_match.group(1)
    assert "StateAction acts[3]" in body
    # 3 .site = ... lines (one per action).
    assert body.count(".site = ") == 3


def test_apply_actions_returns_hop_outcome_for_simple_hop() -> None:
    """A 1-vacancy-out + 1-vacancy-in pattern should populate v_origin and v_dest."""
    procs = [_vac_to(PX)]
    out = emit_apply_actions(procs)
    assert "v_origin = acts[0].site" in out  # action 0 is V→Ni at anchor
    assert "v_dest = acts[1].site" in out  # action 1 is Ni→V at +x


def test_apply_actions_returns_neg1_for_non_hop() -> None:
    """A pure species swap (no vacancy involved) returns v_origin=-1, v_dest=-1."""
    p = Process(
        name="exchange",
        family_id="x",
        Ea_eV=0.5,
        rate_constant=1e10,
        conditions=(
            Condition(coord=ANCHOR, species="Ni"),
            Condition(coord=PX, species="Fe"),
        ),
        actions=(
            Action(coord=ANCHOR, before="Ni", after="Fe"),
            Action(coord=PX, before="Fe", after="Ni"),
        ),
    )
    out = emit_apply_actions([p])
    assert ".v_origin = -1, .v_dest = -1" in out


# ---------------------------------------------------------------------------
# compile_decision_tree — structural tests
# ---------------------------------------------------------------------------


def test_compile_empty_returns_stub() -> None:
    out = compile_decision_tree([], "touchup_a")
    assert "void touchup_a(const Lattice *lat, const State *st," in out
    assert "no processes" in out


def test_compile_single_process_emits_switch() -> None:
    procs = [_vac_to(PX)]
    out = compile_decision_tree(procs, "touchup_a")
    assert "void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site)" in out
    assert "switch (st->species[site])" in out  # anchor uses st->species[site]
    assert "case SP_VACANT:" in out
    assert "avail_sites_add(as, P_hop_nn1_px, site);" in out


def test_compile_multiple_processes_share_anchor_branch() -> None:
    """Multiple Processes whose anchor is `Vacant @ NC_ANCHOR` should
    nest under a single `case SP_VACANT:` branch (greedy partitioning
    on the most-shared coord)."""
    procs = [_vac_to(PX), _vac_to(MX), _vac_to(PY)]
    out = compile_decision_tree(procs, "touchup_a")
    # Only one switch on the anchor's species (not 3 separate ones)
    assert out.count("switch (st->species[site])") == 1
    # All three Processes appear as avail_sites_add calls
    assert out.count("avail_sites_add(as, P_") == 3


def test_compile_rejects_duplicate_names() -> None:
    """Translator should never emit duplicates, but compile_decision_tree
    has its own check."""
    p1 = _vac_to(PX, name_suffix="_a")
    p2 = _vac_to(PX, name_suffix="_a")  # same name as p1
    with pytest.raises(ValueError, match="duplicate"):
        compile_decision_tree([p1, p2], "touchup_a")


def test_compile_disjoint_anchor_species_partitioned() -> None:
    """Two Processes with different anchor species (Vacant vs Ni) end
    up in separate case branches."""
    p_vac = _vac_to(PX)
    # Process with Ni at anchor (atomic motion driven from a Ni site)
    p_ni = Process(
        name="from_ni",
        family_id="testfam",
        Ea_eV=0.7,
        rate_constant=1.0e6,
        conditions=(
            Condition(coord=ANCHOR, species="Ni"),
            Condition(coord=PX, species="Vacant"),
        ),
        actions=(
            Action(coord=ANCHOR, before="Ni", after="Vacant"),
            Action(coord=PX, before="Vacant", after="Ni"),
        ),
    )
    out = compile_decision_tree([p_vac, p_ni], "touchup_a")
    assert "case SP_VACANT:" in out
    assert "case SP_NI:" in out
    # Both Processes' avail_sites_add lines present
    assert "avail_sites_add(as, P_hop_nn1_px" in out
    assert "avail_sites_add(as, P_from_ni" in out


# ---------------------------------------------------------------------------
# Compilability: the emitted C should compile under a stub harness
# ---------------------------------------------------------------------------


@pytest.mark.skipif(
    subprocess.run(["which", "cc"], capture_output=True).returncode != 0,
    reason="C compiler not available",
)
def test_compile_output_compiles_under_stub_harness(tmp_path) -> None:
    """End-to-end: emit C for a 4-Process tree, splice it into a stub
    harness, compile with cc -c, expect no errors.

    The stub harness provides the runtime symbols the codegen references:
    Lattice, State, AvailSites, StateAction, SP_*, NC_*, N_NEIGHBOUR_CODES,
    avail_sites_add, state_apply_actions.
    """
    procs = [_vac_to(PX), _vac_to(MX), _vac_to(PY)]

    harness = """
#include <stddef.h>
#include <stdint.h>

/* Species enum */
typedef enum { SP_VACANT = 0, SP_NI = 1, SP_FE = 2, SP_CR = 3 } Species;

/* NeighbourCode enum (mirror of coord_codes.h) */
typedef enum {
    NC_ANCHOR = 0,
    NC_NN1_PX, NC_NN1_MX, NC_NN1_PY, NC_NN1_MY,
    NC_NN1_DOWN_PP, NC_NN1_DOWN_PM, NC_NN1_DOWN_MP, NC_NN1_DOWN_MM,
    NC_NN1_UP_PP, NC_NN1_UP_PM, NC_NN1_UP_MP, NC_NN1_UP_MM,
    NC_NN2_DIAG_PP, NC_NN2_DIAG_PM, NC_NN2_DIAG_MP, NC_NN2_DIAG_MM,
    NC_NN2_PX, NC_NN2_MX, NC_NN2_PY, NC_NN2_MY, NC_NN2_PZ, NC_NN2_MZ,
    N_NEIGHBOUR_CODES
} NeighbourCode;

/* Minimal Lattice / State shims sufficient for the codegen's references. */
typedef struct Lattice {
    int32_t  *coord_table;
} Lattice;

typedef struct State {
    uint8_t  *species;
} State;

/* AvailSites is opaque to the codegen — only avail_sites_add() touches it. */
typedef struct AvailSites AvailSites;

/* StateAction matches the runtime's state.h definition. */
typedef struct StateAction {
    int32_t site;
    uint8_t before;
    uint8_t after;
} StateAction;

/* Stub APIs: signatures the codegen calls. */
void avail_sites_add(AvailSites *as, int32_t proc, int32_t site) {
    (void)as; (void)proc; (void)site;
}

int state_apply_actions(State *st, const StateAction *acts, int32_t n,
                        uint8_t vacant_sp) {
    (void)st; (void)acts; (void)n; (void)vacant_sp;
    return 0;
}
"""

    program = (
        harness
        + emit_process_enum(procs)
        + emit_rate_table(procs)
        + emit_apply_actions(procs)
        + compile_decision_tree(procs, "touchup_a")
    )
    # Reference apply_table + rate_table so -Wunused-const-variable doesn't
    # flag them.
    program += """
int main(void) {
    Lattice lat = { 0 };
    State st = { 0 };
    AvailSites *as = (AvailSites *)(uintptr_t)0;
    HopOutcome ho = apply_table[0](&st, &lat, 0);
    touchup_a(&lat, &st, as, 0);
    return (int)rate_table[0].prefactor_Hz + ho.v_origin + ho.v_dest;
}
"""

    src = tmp_path / "test_proclist.c"
    src.write_text(program)

    obj = tmp_path / "test_proclist.o"
    result = subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-c", str(src), "-o", str(obj)],
        capture_output=True,
        text=True,
    )
    assert result.returncode == 0, (
        f"emitted C did not compile:\n"
        f"--- stderr ---\n{result.stderr}\n"
        f"--- source ({len(program)} bytes) ---\n"
        f"{program}"
    )
    assert obj.exists()


# ---------------------------------------------------------------------------
# Reproducibility: two runs with identical input produce byte-identical C
# ---------------------------------------------------------------------------


def test_compile_is_deterministic_across_processes(tmp_path) -> None:
    """Codegen must NOT depend on PYTHONHASHSEED. Two subprocess invocations
    with the same input must produce byte-identical proclist content.

    Regression test for the M-E hash-randomisation bug: `_most_shared_coord`
    used to break ties via `-hash(coord)`, which depends on the
    randomly-seeded Python hash and changed across invocations.
    """
    procs_pickle = tmp_path / "procs.json"
    procs_pickle.write_text("dummy")

    snippet = r"""
import json, sys
from pylatkmc.decision_tree import (compile_decision_tree, emit_apply_actions,
                                     emit_process_enum, emit_rate_table)
from pylatkmc.processes import Action, Condition, CoordOffset, Process

ANCHOR = CoordOffset(code="NC_ANCHOR")
PX = CoordOffset(code="NC_NN1_PX")
MX = CoordOffset(code="NC_NN1_MX")
PY = CoordOffset(code="NC_NN1_PY")
MY = CoordOffset(code="NC_NN1_MY")

def hop(d):
    return Process(
        name=f"hop_{d.code.removeprefix('NC_').lower()}",
        family_id="x", Ea_eV=0.6, rate_constant=1.0e7,
        conditions=(Condition(coord=ANCHOR, species="Vacant"),
                    Condition(coord=d, species="Ni")),
        actions=(Action(coord=ANCHOR, before="Vacant", after="Ni"),
                 Action(coord=d, before="Ni", after="Vacant")),
    )

procs = [hop(PX), hop(MX), hop(PY), hop(MY)]
out = (emit_process_enum(procs)
       + emit_rate_table(procs)
       + emit_apply_actions(procs)
       + compile_decision_tree(procs, "touchup_a"))
sys.stdout.write(out)
"""

    import os

    # Run twice with DIFFERENT PYTHONHASHSEEDs — this is the actual
    # threat. With the bug, these two invocations would produce
    # different output.
    env_a = {**os.environ, "PYTHONHASHSEED": "1"}
    env_b = {**os.environ, "PYTHONHASHSEED": "424242"}

    r1 = subprocess.run(
        [sys.executable, "-c", snippet], env=env_a, capture_output=True, text=True, check=True
    )
    r2 = subprocess.run(
        [sys.executable, "-c", snippet], env=env_b, capture_output=True, text=True, check=True
    )

    assert r1.stdout == r2.stdout, (
        "decision_tree codegen is non-deterministic across PYTHONHASHSEEDs. "
        f"len(r1)={len(r1.stdout)}, len(r2)={len(r2.stdout)}, "
        f"first divergence at char {next((i for i, (a, b) in enumerate(zip(r1.stdout, r2.stdout)) if a != b), None)}"
    )


# ===========================================================================
# v0.3: ShellCondition leaf-gating codegen + Bystander expansion stub
# ===========================================================================


from pylatkmc.decision_tree import _expand_bystanders, _shell_var_name  # noqa: E402
from pylatkmc.processes import ShellCondition  # noqa: E402


def _vac_to_with_shell(
    direction: CoordOffset, nv1: int, nv2: int, mover: str = "Ni", name_suffix: str = ""
) -> Process:
    """Like _vac_to but with explicit (nv1, nv2) ShellConditions at the mover."""
    code = direction.code.removeprefix("NC_").lower()
    name = f"hop_{code}__nv1_{nv1}_nv2_{nv2}{name_suffix}"
    return Process(
        name=name,
        family_id="testfam",
        Ea_eV=0.6,
        rate_constant=1.0e7,
        conditions=(
            Condition(coord=ANCHOR, species="Vacant"),
            Condition(coord=direction, species=mover),
        ),
        actions=(
            Action(coord=ANCHOR, before="Vacant", after=mover),
            Action(coord=direction, before=mover, after="Vacant"),
        ),
        shell_conditions=(
            ShellCondition(coord=direction, shell="1nn", species="Vacant", count=nv1),
            ShellCondition(coord=direction, shell="2nn", species="Vacant", count=nv2),
        ),
    )


def test_compile_emits_count_loop_for_shell_conditions() -> None:
    """A Process with ShellConditions yields a count-loop in proclist.c."""
    procs = [_vac_to_with_shell(PX, nv1=4, nv2=1)]
    out = compile_decision_tree(procs, "touchup_a")
    # Count loop variable name follows the deterministic shell-naming scheme.
    assert "nr_1nn_vacant_at_nn1_px" in out
    assert "nr_2nn_vacant_at_nn1_px" in out
    # The actual CSR walk pattern.
    assert "lat->nn1_offsets[_m]" in out
    assert "lat->nn2_offsets[_m]" in out
    # Gate predicate.
    assert "nr_1nn_vacant_at_nn1_px == 4" in out
    assert "nr_2nn_vacant_at_nn1_px == 1" in out


def test_compile_dedups_count_loops_across_processes() -> None:
    """Multiple Processes sharing the same (coord, shell, species) get
    a single count loop, with multiple gate-checks."""
    procs = [
        _vac_to_with_shell(PX, nv1=0, nv2=0),
        _vac_to_with_shell(PX, nv1=4, nv2=1),
        _vac_to_with_shell(PX, nv1=2, nv2=1),
    ]
    out = compile_decision_tree(procs, "touchup_a")
    # Only ONE 1NN count loop and ONE 2NN count loop, not three each.
    assert out.count("nr_1nn_vacant_at_nn1_px = 0;") == 1
    assert out.count("nr_2nn_vacant_at_nn1_px = 0;") == 1
    # Three distinct gate predicates.
    assert out.count("avail_sites_add(") == 3


def test_compile_no_shell_conditions_emits_bare_add() -> None:
    """v0.2 backward compat: empty shell_conditions → no count loops."""
    procs = [_vac_to(PX)]
    out = compile_decision_tree(procs, "touchup_a")
    # No count loop machinery for plain v0.2-style Processes.
    assert "nr_1nn_" not in out
    assert "nr_2nn_" not in out
    assert "for (int _i" not in out
    # Plain enrolment (name follows _vac_to's convention: hop_<code>).
    assert "avail_sites_add(as, P_hop_nn1_px, site);" in out


def test_compile_mixes_gated_and_bare_processes() -> None:
    """A leaf can have a mix of Processes with/without shell_conditions."""
    procs = [
        _vac_to(PX, name_suffix="_bare"),  # no shell gate
        _vac_to_with_shell(PX, nv1=4, nv2=1, name_suffix="_gated"),  # gated
    ]
    out = compile_decision_tree(procs, "touchup_a")
    # Bare process: no `if` wrapping
    bare_pat = "avail_sites_add(as, P_hop_nn1_px_bare, site);"
    assert bare_pat in out
    # Gated process: `if (...)` wrapper
    assert (
        "if (nr_1nn_vacant_at_nn1_px == 4 && nr_2nn_vacant_at_nn1_px == 1) "
        "avail_sites_add(as, P_hop_nn1_px__nv1_4_nv2_1_gated, site);" in out
    )


def test_expand_bystanders_passes_through_when_empty() -> None:
    """Processes without bystanders are returned unchanged."""
    procs = [_vac_to(PX), _vac_to_with_shell(PX, nv1=2, nv2=0)]
    out = _expand_bystanders(procs)
    assert out == procs


def test_expand_bystanders_raises_for_non_empty() -> None:
    """Stub: clear NotImplementedError points to v0.4 expansion."""
    from pylatkmc.processes import Bystander

    p = Process(
        name="hop_with_bystander",
        family_id="x",
        Ea_eV=0.5,
        rate_constant="k0 * boost_Fe^nr_Fe_1nn",
        conditions=(Condition(coord=ANCHOR, species="Vacant"),),
        actions=(Action(coord=ANCHOR, before="Vacant", after="Ni"),),
        bystanders=(Bystander(coord=PX, allowed_species=("Fe",), flag="1nn"),),
    )
    with pytest.raises(NotImplementedError, match="v0.4"):
        _expand_bystanders([p])


def test_shell_var_name_is_stable_and_distinct() -> None:
    """The C identifier from (coord, shell, species) is unique and stable."""
    px = CoordOffset(code="NC_NN1_PX")
    mx = CoordOffset(code="NC_NN1_MX")
    assert _shell_var_name(px, "1nn", "Vacant") == "nr_1nn_vacant_at_nn1_px"
    assert _shell_var_name(px, "2nn", "Vacant") == "nr_2nn_vacant_at_nn1_px"
    assert _shell_var_name(mx, "1nn", "Vacant") == "nr_1nn_vacant_at_nn1_mx"
    assert _shell_var_name(px, "1nn", "Fe") == "nr_1nn_fe_at_nn1_px"


def test_compile_shell_gated_output_is_deterministic() -> None:
    """Two compile_decision_tree calls on the same input must produce
    byte-identical output (regression for the M-E fix + new code path)."""
    procs = [
        _vac_to_with_shell(PX, nv1=0, nv2=0),
        _vac_to_with_shell(PX, nv1=4, nv2=1),
        _vac_to_with_shell(MX, nv1=2, nv2=0),
    ]
    out1 = compile_decision_tree(procs, "touchup_a")
    out2 = compile_decision_tree(procs, "touchup_a")
    assert out1 == out2


def test_compile_shell_gated_output_compiles_under_stub_harness(tmp_path) -> None:
    """End-to-end: emit C for ShellCondition-gated Processes, splice
    into a stub harness with Lattice + State, compile with cc -Werror,
    expect no errors. Catches typos in the count-loop emission and
    validates the symbol contract (nn1_offsets, nn1_indices, n_sites)."""
    import shutil
    import subprocess

    if not shutil.which("cc"):
        import pytest

        pytest.skip("cc not on PATH")

    procs = [
        _vac_to_with_shell(PX, nv1=0, nv2=0),
        _vac_to_with_shell(PX, nv1=4, nv2=1),
        _vac_to_with_shell(MX, nv1=2, nv2=0),
        _vac_to(PY, name_suffix="_bare"),  # mixed: a bare Process at PY
    ]

    harness = """
#include <stddef.h>
#include <stdint.h>

typedef enum { SP_VACANT = 0, SP_NI = 1, SP_FE = 2, SP_CR = 3 } Species;

#define N_NEIGHBOUR_CODES 23
typedef enum {
    NC_ANCHOR,
    NC_NN1_PX, NC_NN1_MX, NC_NN1_PY, NC_NN1_MY,
    NC_NN1_DOWN_PP, NC_NN1_DOWN_PM, NC_NN1_DOWN_MP, NC_NN1_DOWN_MM,
    NC_NN1_UP_PP, NC_NN1_UP_PM, NC_NN1_UP_MP, NC_NN1_UP_MM,
    NC_NN2_DIAG_PP, NC_NN2_DIAG_PM, NC_NN2_DIAG_MP, NC_NN2_DIAG_MM,
    NC_NN2_PX, NC_NN2_MX, NC_NN2_PY, NC_NN2_MY, NC_NN2_PZ, NC_NN2_MZ
} NeighbourCode;

typedef struct {
    int32_t  n_sites;
    int32_t *nn1_offsets, *nn1_indices;
    int32_t *nn2_offsets, *nn2_indices;
    int32_t *coord_table;
} Lattice;

typedef struct { uint8_t *species; } State;

typedef struct AvailSites AvailSites;

void avail_sites_add(AvailSites *as, int proc, int site) { (void)as; (void)proc; (void)site; }
"""
    program = (
        harness
        + emit_process_enum(procs)
        + emit_rate_table(procs)
        + compile_decision_tree(procs, "touchup_a")
        + """
int main(void) {
    Lattice lat = {0}; State st = {0};
    touchup_a(&lat, &st, NULL, 0);
    /* Reference rate_table to silence -Wunused-const-variable. */
    return (int)rate_table[0].prefactor_Hz;
}
"""
    )
    src = tmp_path / "test_v03.c"
    src.write_text(program)
    obj = tmp_path / "test_v03.o"
    res = subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-c", str(src), "-o", str(obj)],
        capture_output=True,
        text=True,
    )
    assert res.returncode == 0, (
        f"v0.3 ShellCondition codegen did not compile:\n"
        f"--- stderr ---\n{res.stderr}\n"
        f"--- source ({len(program)} bytes) ---\n{program}"
    )
    assert obj.exists()


# ===========================================================================
# op="ge" anchor gates (hop landing-site gate): Occupied counting + hoisting
# ===========================================================================


from pylatkmc.processes import OCCUPIED  # noqa: E402

NN2_MX = CoordOffset(code="NC_NN2_MX")
OCC_VAR = "nr_1nn_occupied_at_anchor"


def _gated_hop(direction: CoordOffset, threshold: int, nv1: int | None = None) -> Process:
    """A hop gated by `>= threshold` occupied 1NN at the anchor (pre-hop),
    optionally also carrying the usual exact nv1 gate at the mover."""
    code = direction.code.removeprefix("NC_").lower()
    scs: list[ShellCondition] = []
    if nv1 is not None:
        scs.append(ShellCondition(coord=direction, shell="1nn", species="Vacant", count=nv1))
    scs.append(
        ShellCondition(coord=ANCHOR, shell="1nn", species=OCCUPIED, count=threshold, op="ge")
    )
    return Process(
        name=f"hop_{code}" + (f"__nv1_{nv1}" if nv1 is not None else ""),
        family_id="testfam",
        Ea_eV=0.6,
        rate_constant=1.0e7,
        conditions=(
            Condition(coord=ANCHOR, species="Vacant"),
            Condition(coord=direction, species="Ni"),
        ),
        actions=(
            Action(coord=ANCHOR, before="Vacant", after="Ni"),
            Action(coord=direction, before="Ni", after="Vacant"),
        ),
        shell_conditions=tuple(scs),
    )


def _dissolution_like(n_ni: int) -> Process:
    """Anchor-Ni 1-action Process with an EXACT anchor gate (like dissolution)."""
    return Process(
        name=f"diss_ni{n_ni}",
        family_id="dissolution",
        Ea_eV=1.0,
        rate_constant=1.0e4,
        conditions=(Condition(coord=ANCHOR, species="Ni"),),
        actions=(Action(coord=ANCHOR, before="Ni", after="Vacant"),),
        shell_conditions=(ShellCondition(coord=ANCHOR, shell="1nn", species="Ni", count=n_ni),),
    )


def _gated_fixture() -> list[Process]:
    """m=1: 1NN hops need >= 2 (the mover is one of the anchor's 1NN), 2NN
    hops need >= 1; plus dissolution-like exact gates on Ni anchors."""
    return [
        _gated_hop(PX, 2, nv1=1),
        _gated_hop(PX, 2, nv1=2),
        _gated_hop(MX, 2, nv1=1),
        _gated_hop(PY, 2, nv1=3),
        _gated_hop(NN2_PX, 1, nv1=0),
        _gated_hop(NN2_MX, 1, nv1=4),
        _dissolution_like(3),
        _dissolution_like(4),
    ]


def test_occupied_count_walks_present_neighbours_and_excludes_void() -> None:
    """Golden string: Occupied is counted over the CSR shell (present
    neighbours only) AND guarded by `< SP_COUNT`, so the void/stub species
    255 at species[n_sites] can never count as occupied."""
    out = compile_decision_tree([_gated_hop(PX, 2)], "touchup_a")
    assert f"int {OCC_VAR} = -1;" in out
    assert "int _m = site;" in out
    assert "for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {" in out
    assert "const int _sp = st->species[lat->nn1_indices[_i]];" in out
    assert f"if (_sp != SP_VACANT && _sp < SP_COUNT) {OCC_VAR}++;" in out
    # No naive variant that would count 255 as occupied, no coord_table walk.
    assert f"!= SP_VACANT) {OCC_VAR}++" not in out
    assert "SP_OCCUPIED" not in out


def test_eq_only_processes_emit_no_hoist() -> None:
    """Exact (eq) gates — every existing model, incl. dissolution's anchor
    gates — take the unchanged leaf path: nothing is hoisted."""
    out = compile_decision_tree(
        [_vac_to_with_shell(PX, nv1=1, nv2=0), _dissolution_like(3)], "touchup_a"
    )
    assert "occupied" not in out
    assert "hoisted" not in out
    assert not re.search(r"nr_\w+ >= ", out)
    assert "nr_1nn_ni_at_anchor == 3" in out


def test_gated_fixture_hoists_one_occupied_count_per_function() -> None:
    out = compile_decision_tree(_gated_fixture(), "touchup_a")
    # Exactly one declaration (computed once per anchor) in the function.
    assert out.count(f"int {OCC_VAR} = -1;") == 1
    # It sits at the top of `case SP_VACANT:`, before any direction switch.
    i_case = out.index("case SP_VACANT:")
    i_decl = out.index(f"int {OCC_VAR} = -1;")
    i_dir_switch = out.index("switch (st->species[lat->coord_table[")
    assert i_case < i_decl < i_dir_switch
    # One subtree guard per threshold group (1NN >= 2, 2NN >= 1) ...
    assert out.count(f"if ({OCC_VAR} >= 2) {{") == 1
    assert out.count(f"if ({OCC_VAR} >= 1) {{") == 1
    # ... and the hoisted gate is NOT re-tested per leaf.
    assert out.count(f"{OCC_VAR} >=") == 2
    # Leaf gates keep their exact mover counts.
    assert (
        "if (nr_1nn_vacant_at_nn1_px == 1) avail_sites_add(as, P_hop_nn1_px__nv1_1, site);" in out
    )
    assert (
        "if (nr_1nn_vacant_at_nn2_mx == 4) avail_sites_add(as, P_hop_nn2_mx__nv1_4, site);" in out
    )
    # Dissolution-like exact anchor gates are untouched (not hoisted).
    assert "nr_1nn_ni_at_anchor == 3" in out and "nr_1nn_ni_at_anchor == 4" in out
    assert out.count("avail_sites_add(") == len(_gated_fixture())


def test_ge_gate_without_anchor_switch_falls_back_to_leaf() -> None:
    """A ge anchor gate on a Process with no anchor Condition is not hoisted
    (there is no anchor case to hoist into) but is still enforced at the leaf."""
    p = Process(
        name="no_anchor_cond",
        family_id="x",
        Ea_eV=0.5,
        rate_constant=1.0,
        conditions=(Condition(coord=PX, species="Ni"),),
        actions=(Action(coord=PX, before="Ni", after="Vacant"),),
        shell_conditions=(
            ShellCondition(coord=ANCHOR, shell="1nn", species=OCCUPIED, count=3, op="ge"),
        ),
    )
    out = compile_decision_tree([p], "touchup_a")
    assert "hoisted" not in out
    assert out.count(f"int {OCC_VAR} = -1;") == 1
    assert f"if ({OCC_VAR} >= 3) avail_sites_add(as, P_no_anchor_cond, site);" in out


def test_gated_fixture_is_deterministic_across_hash_seeds() -> None:
    snippet = r"""
import sys
sys.path.insert(0, sys.argv[1])
from tests.unit_py.test_decision_tree import _gated_fixture
from pylatkmc.decision_tree import compile_decision_tree
sys.stdout.write(compile_decision_tree(_gated_fixture(), "touchup_a"))
"""
    import os
    from pathlib import Path

    root = str(Path(__file__).resolve().parents[2])
    outs = [
        subprocess.run(
            [sys.executable, "-c", snippet, root],
            env={**os.environ, "PYTHONHASHSEED": seed},
            capture_output=True,
            text=True,
            check=True,
        ).stdout
        for seed in ("1", "424242")
    ]
    assert outs[0] == outs[1]
    assert f"int {OCC_VAR} = -1;" in outs[0]


_GATE_HARNESS = """
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum { SP_VACANT = 0, SP_NI = 1, SP_FE = 2, SP_CR = 3, SP_COUNT } Species;

typedef enum {
    NC_ANCHOR,
    NC_NN1_PX, NC_NN1_MX, NC_NN1_PY, NC_NN1_MY,
    NC_NN1_DOWN_PP, NC_NN1_DOWN_PM, NC_NN1_DOWN_MP, NC_NN1_DOWN_MM,
    NC_NN1_UP_PP, NC_NN1_UP_PM, NC_NN1_UP_MP, NC_NN1_UP_MM,
    NC_NN2_DIAG_PP, NC_NN2_DIAG_PM, NC_NN2_DIAG_MP, NC_NN2_DIAG_MM,
    NC_NN2_PX, NC_NN2_MX, NC_NN2_PY, NC_NN2_MY, NC_NN2_PZ, NC_NN2_MZ,
    N_NEIGHBOUR_CODES
} NeighbourCode;

typedef struct {
    int32_t  n_sites;
    int32_t *nn1_offsets, *nn1_indices;
    int32_t *nn2_offsets, *nn2_indices;
    int32_t *coord_table;
} Lattice;

typedef struct { uint8_t *species; } State;

typedef struct AvailSites AvailSites;

static int g_added[64];
static int g_n_added = 0;
void avail_sites_add(AvailSites *as, int proc, int site) {
    (void)as; (void)site;
    g_added[g_n_added++] = proc;
}
"""


@pytest.mark.skipif(
    subprocess.run(["which", "cc"], capture_output=True).returncode != 0,
    reason="C compiler not available",
)
def test_gated_fixture_compiles_werror(tmp_path) -> None:
    procs = _gated_fixture()
    program = (
        _GATE_HARNESS
        + emit_process_enum(procs)
        + emit_rate_table(procs)
        + compile_decision_tree(procs, "touchup_a")
        + """
int main(void) {
    Lattice lat = {0}; State st = {0};
    touchup_a(&lat, &st, NULL, 0);
    return (int)rate_table[0].prefactor_Hz + g_added[0];
}
"""
    )
    src = tmp_path / "gated.c"
    src.write_text(program)
    res = subprocess.run(
        [
            "cc",
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-c",
            str(src),
            "-o",
            str(tmp_path / "g.o"),
        ],
        capture_output=True,
        text=True,
    )
    assert res.returncode == 0, f"{res.stderr}\n--- source ---\n{program}"


@pytest.mark.skipif(
    subprocess.run(["which", "cc"], capture_output=True).returncode != 0,
    reason="C compiler not available",
)
def test_occupied_gate_runtime_ignores_void_neighbour(tmp_path) -> None:
    """Compile-and-run: the anchor's occupied count excludes the void species
    (255 at species[n_sites]) even if a CSR entry points at the stub site,
    and excludes Vacant neighbours. 1NN hop needs >= 2, 2NN hop needs >= 1."""
    procs = [_gated_hop(PX, 2), _gated_hop(NN2_PX, 1)]
    program = (
        _GATE_HARNESS
        + emit_process_enum(procs)
        + compile_decision_tree(procs, "touchup_a")
        + """
/* Sites: 0 = anchor (Vacant), 1 = its NN1_PX (Ni), 2 = its NN2_PX (Ni),
 * 3 = another 1NN of the anchor; n_sites = 4, species[4] = 255 (void). */
static void run(const char *label, int32_t second_nn1, uint8_t sp3) {
    uint8_t species[5] = { SP_VACANT, SP_NI, SP_NI, sp3, 255 };
    int32_t nn1_off[5] = { 0, 2, 2, 2, 2 };
    int32_t nn1_idx[2] = { 1, second_nn1 };
    int32_t nn2_off[5] = { 0, 1, 1, 1, 1 };
    int32_t nn2_idx[1] = { 2 };
    int32_t ct[4 * N_NEIGHBOUR_CODES];
    for (int i = 0; i < 4 * N_NEIGHBOUR_CODES; ++i) ct[i] = 4;
    ct[NC_ANCHOR] = 0; ct[NC_NN1_PX] = 1; ct[NC_NN2_PX] = 2;
    Lattice lat = { 4, nn1_off, nn1_idx, nn2_off, nn2_idx, ct };
    State st = { species };
    g_n_added = 0;
    touchup_a(&lat, &st, NULL, 0);
    printf("%s:", label);
    for (int i = 0; i < g_n_added; ++i)
        printf(" %s", g_added[i] == P_hop_nn1_px ? "nn1" : "nn2");
    printf("\\n");
}
int main(void) {
    run("void", 4, SP_NI);      /* 2nd CSR entry -> stub (255): count 1 */
    run("vacant", 3, SP_VACANT); /* 2nd neighbour vacant:        count 1 */
    run("occupied", 3, SP_FE);   /* 2nd neighbour Fe:            count 2 */
    return 0;
}
"""
    )
    src = tmp_path / "gate_run.c"
    src.write_text(program)
    exe = tmp_path / "gate_run"
    res = subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)],
        capture_output=True,
        text=True,
    )
    assert res.returncode == 0, f"{res.stderr}\n--- source ---\n{program}"
    run = subprocess.run([str(exe)], capture_output=True, text=True, check=True)
    enrolled = {
        label: sorted(rest.split())
        for label, rest in (ln.split(":") for ln in run.stdout.splitlines())
    }
    assert enrolled == {"void": ["nn2"], "vacant": ["nn2"], "occupied": ["nn1", "nn2"]}
