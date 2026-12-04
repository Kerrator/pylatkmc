"""Rejected draws in incremental builds (PYLATKMC_INCREMENTAL).

kmc_step_once deletes a draw that state_apply_actions rejects from the live
table and draws the step again. A full rebuild restores the pair on the next
step; an incremental build must too, and a replay-order build must pick the
same sites as the full rebuild's swap-last deletions.

The model is the B1 spec with two hand-built Processes: a guarded hop and an
unguarded one, whose vacated site has no Condition (legal IR; translator.py
never emits it). Both move an atom up into the vacuum; the unguarded hop is
rejected whenever its site is not Ni. A third, guarded hop moves atoms down.

* Oracle at every step: 0 failures over 2000 steps with rejections.
* Replay order: the same (proc, site, dt) draws and final state as the full
  rebuild over 2000 steps with rejections.
"""

from __future__ import annotations

import ctypes
from pathlib import Path

import pytest

from pylatkmc import codegen, load
from pylatkmc.processes import Action, Condition, CoordOffset, Process

from ._incremental_helpers import B1, FIXTURES, Sim, make_slab, runtime_lib

ON = "-DPYLATKMC_INCREMENTAL"
MODEL = "unguarded"
N_STEPS = 2000
NOTE = "was rejected"


def _processes() -> list[Process]:
    anchor, pp, mm, up = (
        CoordOffset(code=f"NC_{c}") for c in ("ANCHOR", "NN1_DOWN_PP", "NN1_DOWN_MM", "NN1_UP_PP")
    )
    # A vacant site above an Ni atom (the starting slab's vacancies are all vacuum).
    above_ni = (Condition(coord=anchor, species="Vacant"), Condition(coord=pp, species="Ni"))

    def hop(name: str, rate: float, conditions: tuple, vacated: CoordOffset) -> Process:
        return Process(
            name=name,
            family_id=name,
            Ea_eV=0.0,
            rate_constant=rate,
            prefactor_Hz=rate,
            conditions=conditions,
            actions=(
                Action(coord=anchor, before="Vacant", after="Ni"),
                Action(coord=vacated, before="Ni", after="Vacant"),
            ),
        )

    return [
        hop("hop_pp", 1.0, above_ni, pp),
        # mm is not checked: rejected where it is Fe or vacant.
        hop("blind_mm", 1.0, above_ni, mm),
        # Brings atoms back down, so the run does not trap.
        hop(
            "hop_down",
            1.0,
            (Condition(coord=anchor, species="Vacant"), Condition(coord=up, species="Ni")),
            up,
        ),
    ]


@pytest.fixture(scope="module")
def generated(tmp_path_factory: pytest.TempPathFactory) -> Path:
    out = tmp_path_factory.mktemp(MODEL)
    spec, procs = load(FIXTURES / B1 / f"{B1}.kmcspec.toml"), _processes()
    (out / "proclist.c").write_text(codegen._build_proclist_c(procs, spec))
    (out / "proclist.h").write_text(codegen._build_proclist_h(spec, procs))
    return out


@pytest.fixture(scope="module")
def slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
    return make_slab(tmp_path_factory.mktemp("slab") / "slab.kmcinit")


def _draw(sim: Sim) -> tuple[int, int, int, float]:
    proc, site, dt = ctypes.c_int32(), ctypes.c_int32(), ctypes.c_double()
    rc = sim.lib.inc_test_draw(sim.h, ctypes.byref(proc), ctypes.byref(site), ctypes.byref(dt))
    return rc, proc.value, site.value, dt.value


def test_oracle_holds_across_rejected_draws(
    generated: Path, slab: Path, tmp_path: Path, capfd: pytest.CaptureFixture
) -> None:
    """A rejected pair left out of the next step's table is a missing pair."""
    lib = runtime_lib(
        tmp_path, model=MODEL, defines=(ON, "-DPYLATKMC_INCREMENTAL_ORACLE"), generated=generated
    )
    with Sim(lib, slab) as sim:
        for step in range(N_STEPS):
            assert _draw(sim)[0] == 0, step
        assert lib.inc_test_oracle_checks(sim.h) == N_STEPS
        assert lib.inc_test_oracle_failures(sim.h) == 0
    assert NOTE in capfd.readouterr().err


def test_replay_order_matches_full_draws_across_rejections(
    generated: Path, slab: Path, tmp_path: Path, capfd: pytest.CaptureFixture
) -> None:
    """Each redraw must select from the full rebuild's order after its
    swap-last deletions, not from a fresh traversal order."""
    full = runtime_lib(tmp_path / "full", model=MODEL, generated=generated)
    ordered = runtime_lib(
        tmp_path / "ordered",
        model=MODEL,
        defines=(ON, "-DPYLATKMC_REPLAY_ORDER"),
        generated=generated,
    )
    with Sim(ordered, slab) as live, Sim(full, slab) as ref:
        for step in range(N_STEPS):
            expected = _draw(ref)
            assert expected[0] == 0, step
            assert _draw(live) == expected, step
        assert live.species() == ref.species()
    assert capfd.readouterr().err.count(NOTE) == 2  # once per library
