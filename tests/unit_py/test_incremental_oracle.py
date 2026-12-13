"""The per-step oracle of the incremental rebuild (PYLATKMC_INCREMENTAL_ORACLE).

* 1e4 steps on a small B1 slab with detached removal at K = 1, a check at
  every step: 0 failures, and the trajectory is the on-build's.
* Negative control: with K = changed sites + their nn1 it fails.
* It finds each kind of damage, stops at the first and says where.
* CMake: the options, and the two summary.json keys of oracle builds.
"""

from __future__ import annotations

import ctypes
import errno
import json
import math
import re
from array import array
from pathlib import Path

import pytest

from ._incremental_helpers import (
    B1_STRESS_K,
    SP_VACANT,
    TEST_HASH,
    Kmcinit,
    Sim,
    build,
    configure,
    make_slab,
    run_kmc,
    runtime_lib,
    skip_unless_launchable,
    source_tree,
    write_1nn_only_template,
)

ON = "-DPYLATKMC_INCREMENTAL"
ORACLE = "-DPYLATKMC_INCREMENTAL_ORACLE"
EILSEQ = -errno.EILSEQ
N_STEPS = 10_000


@pytest.fixture(scope="module")
def slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
    return make_slab(tmp_path_factory.mktemp("slab") / "slab.kmcinit")


@pytest.fixture(scope="module")
def lasting_slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
    """16x16x20 + 3: with K = 1 on this ungated model smaller slabs evaporate
    and trap before 1e4 steps (8x8x10 at about 1500, 16x16x16 at about 9400)."""
    return make_slab(tmp_path_factory.mktemp("lasting") / "slab.kmcinit", "b1_16x16x20")


@pytest.fixture(scope="module")
def oracle_lib(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    return runtime_lib(tmp_path_factory.mktemp("oracle_lib"), defines=(ON, ORACLE))


def test_every_step_oracle_1e4_steps_with_removal(
    oracle_lib: ctypes.CDLL, lasting_slab: Path
) -> None:
    lib = oracle_lib
    with Sim(lib, lasting_slab, removal_every=1, temperature=B1_STRESS_K) as sim:
        assert lib.inc_test_run(sim.h, N_STEPS) == 0
        assert lib.inc_test_steps(sim.h) == N_STEPS
        assert lib.inc_test_oracle_checks(sim.h) == N_STEPS
        assert lib.inc_test_oracle_failures(sim.h) == 0
        assert lib.inc_test_n_detached_removed(sim.h) > 0


def test_oracle_does_not_change_the_trajectory(
    oracle_lib: ctypes.CDLL, slab: Path, tmp_path: Path
) -> None:
    on = runtime_lib(tmp_path, defines=(ON,))
    with (
        Sim(oracle_lib, slab, removal_every=1, temperature=B1_STRESS_K) as a,
        Sim(on, slab, removal_every=1, temperature=B1_STRESS_K) as b,
    ):
        for step in range(100, 1401, 100):
            assert oracle_lib.inc_test_run(a.h, step) == 0
            assert on.inc_test_run(b.h, step) == 0
            assert a.species() == b.species(), step
            assert oracle_lib.inc_test_r_tot(a.h) == on.inc_test_r_tot(b.h), step


def test_negative_control_1nn_only_k_fails(
    slab: Path, tmp_path: Path, capfd: pytest.CaptureFixture
) -> None:
    template_dir = write_1nn_only_template(tmp_path / "template").parent
    lib = runtime_lib(tmp_path, defines=(ON, ORACLE), template_dir=template_dir)
    with Sim(lib, slab, removal_every=1) as sim:
        assert lib.inc_test_run(sim.h, N_STEPS) == EILSEQ
        assert lib.inc_test_oracle_failures(sim.h) == 1
        stopped_at = lib.inc_test_steps(sim.h)
        assert 0 < stopped_at < N_STEPS
        assert lib.inc_test_oracle_checks(sim.h) == stopped_at + 1
    err = capfd.readouterr().err
    assert f"[oracle] step {stopped_at}:" in err
    assert re.search(r"first (missing|extra) pair: process \d+ at site \d+", err)


def test_oracle_cadence(slab: Path, tmp_path: Path) -> None:
    lib = runtime_lib(tmp_path, defines=(ON, ORACLE, "-DPYLATKMC_ORACLE_EVERY=7"))
    with Sim(lib, slab) as sim:
        assert lib.inc_test_run(sim.h, 100) == 0
        assert lib.inc_test_oracle_checks(sim.h) == 15  # steps 0, 7, ..., 98


def _last_diagnostic(capfd: pytest.CaptureFixture) -> str:
    err = capfd.readouterr().err
    assert "[oracle] step 1:" in err
    return err


def test_extra_pair_is_found_and_named(
    oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    lib, init = oracle_lib, Kmcinit.read(slab)
    with Sim(lib, slab) as sim:
        assert lib.inc_test_step(sim.h) == 0
        # A bottom-layer site away from the first event: not in K, so not repaired.
        site = max(s for s in range(init.n) if init.layer[s] == 0)
        lib.inc_test_add_pair(sim.h, 3, site)
        assert lib.inc_test_step(sim.h) == EILSEQ
        assert lib.inc_test_steps(sim.h) == 1, "the failed step must not be applied"
        assert lib.inc_test_oracle_failures(sim.h) == 1
    err = _last_diagnostic(capfd)
    assert "0 missing, 1 extra" in err
    assert f"first extra pair: process 3 at site {site}" in err


def test_missing_pairs_are_found(
    oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    with Sim(oracle_lib, slab) as sim:
        assert oracle_lib.inc_test_step(sim.h) == 0
        oracle_lib.inc_test_clear_table(sim.h)
        assert oracle_lib.inc_test_step(sim.h) == EILSEQ
    err = _last_diagnostic(capfd)
    assert re.search(r" [1-9]\d* missing, 0 extra", err)
    assert re.search(r"first missing pair: process \d+ at site \d+", err)


def test_wrong_r_tot_alone_is_found(
    oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    lib = oracle_lib
    with Sim(lib, slab) as sim:
        assert lib.inc_test_step(sim.h) == 0
        for proc in range(sim.n_procs):  # the oracle's table keeps the rates it started with
            lib.inc_test_set_rate(sim.h, proc, 1.0)
        assert lib.inc_test_step(sim.h) == EILSEQ
    err = _last_diagnostic(capfd)
    assert "0 missing, 0 extra" in err
    assert "r_tot" in err


def _far_from_the_last_event(lib: ctypes.CDLL, sim: Sim, init: Kmcinit) -> list[int]:
    """Sites outside the reach of the last step's changed sites, so never repaired."""
    buf = (ctypes.c_int32 * init.n)()
    near = set(buf[: lib.inc_test_changed(sim.h, buf)])
    for _ in range(4):  # the longest reach is nn1 of a coord-code site
        near |= {t for s in near for t in init.nn1(s)}
    return [s for s in range(init.n) if s not in near]


def test_swapped_pair_with_equal_r_tot_is_found(
    oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    """One stale and one missing pair of the same Process: only the pairs show it."""
    lib, init = oracle_lib, Kmcinit.read(slab)
    with Sim(lib, slab) as sim:
        assert lib.inc_test_step(sim.h) == 0
        P = sim.n_procs
        table = (ctypes.c_uint8 * (init.n * P))()
        lib.inc_test_table(sim.h, table)
        far = _far_from_the_last_event(lib, sim, init)
        p, lost = next((p, s) for s in far for p in range(P) if table[s * P + p])
        stale = next(s for s in far if not table[s * P + p])
        lib.inc_test_del_pair(sim.h, p, lost)
        lib.inc_test_add_pair(sim.h, p, stale)
        assert lib.inc_test_step(sim.h) == EILSEQ
    err = _last_diagnostic(capfd)
    assert "1 missing, 1 extra" in err
    r_tot = re.search(r"r_tot (\S+), full rebuild (\S+)", err)
    assert r_tot.group(1) == r_tot.group(2), "this case must leave r_tot equal"
    assert f"first missing pair: process {p} at site {lost}" in err
    assert f"first extra pair: process {p} at site {stale}" in err


@pytest.mark.parametrize("damage", ["missing", "extra"])
def test_zero_rate_pair_is_found(
    damage: str, oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    """A wrong pair of a zero-rate Process cannot move r_tot: each side must be compared."""
    lib, init = oracle_lib, Kmcinit.read(slab)
    with Sim(lib, slab) as sim:
        P = sim.n_procs
        table = (ctypes.c_uint8 * (init.n * P))()
        lib.inc_test_full_rebuild(sim.h, table)
        n_sites_of = [sum(table[s * P + p] for s in range(init.n)) for p in range(P)]
        # A Process with several sites, not the busiest, so the first step still finds an event.
        p = sorted((n, p) for p, n in enumerate(n_sites_of) if n)[-2][1]
        lib.inc_test_set_rate(sim.h, p, 0.0)  # before the first check, so in both tables
        assert lib.inc_test_step(sim.h) == 0
        lib.inc_test_table(sim.h, table)
        wanted = damage == "missing"
        far = _far_from_the_last_event(lib, sim, init)
        site = next(s for s in far if bool(table[s * P + p]) == wanted)
        (lib.inc_test_del_pair if wanted else lib.inc_test_add_pair)(sim.h, p, site)
        assert lib.inc_test_step(sim.h) == EILSEQ
    err = _last_diagnostic(capfd)
    assert ("1 missing, 0 extra" if wanted else "0 missing, 1 extra") in err


@pytest.mark.parametrize("every", [1, 5])
def test_wrongly_empty_table_is_a_failure_not_a_trap(
    every: int, slab: Path, tmp_path: Path
) -> None:
    lib = runtime_lib(tmp_path, defines=(ON, ORACLE, f"-DPYLATKMC_ORACLE_EVERY={every}"))
    with Sim(lib, slab) as sim:
        assert lib.inc_test_step(sim.h) == 0
        lib.inc_test_clear_table(sim.h)
        lib.inc_test_forget_changes(sim.h)  # nothing is re-matched: r_tot = 0 at step 1
        assert lib.inc_test_step(sim.h) == EILSEQ
        assert lib.inc_test_oracle_checks(sim.h) == 2
        assert lib.inc_test_oracle_failures(sim.h) == 1


def test_removal_batch_of_thousands_in_one_step(
    oracle_lib: ctypes.CDLL, lasting_slab: Path, tmp_path: Path
) -> None:
    """A piece that disconnects is one batch (Au-Ag Ag75 lost pieces of > 2,000 atoms)."""
    init = Kmcinit.read(lasting_slab)
    cut = array("B", init.species)
    for s in range(init.n):
        if init.layer[s] in (4, 5):  # both, so that no atom bridges the cut
            cut[s] = SP_VACANT
    above = sum(1 for s in range(init.n) if init.layer[s] > 5 and cut[s] != SP_VACANT)
    assert above > 3000
    path = init.write(tmp_path / "cut.kmcinit", cut)
    lib = oracle_lib
    with Sim(lib, path, removal_every=1) as sim:
        assert lib.inc_test_run(sim.h, 1) == 0
        assert lib.inc_test_n_detached_removed(sim.h) >= above - 2
        assert lib.inc_test_run(sim.h, 50) == 0
        assert lib.inc_test_oracle_checks(sim.h) == 50
        assert lib.inc_test_oracle_failures(sim.h) == 0


def test_lost_changed_site_is_found_in_the_active_set(
    oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    """The prototype's failure: a change that never reached the changed-site set."""
    lib, init = oracle_lib, Kmcinit.read(slab)
    with Sim(lib, slab) as sim:
        assert lib.inc_test_step(sim.h) == 0
        deep = next(s for s in range(init.n) if init.layer[s] == 4)
        assert lib.inc_test_set_species(sim.h, deep, SP_VACANT) == 0
        lib.inc_test_forget_changes(sim.h)
        assert lib.inc_test_step(sim.h) == EILSEQ
    assert re.search(r"first active-set difference at site \d+", _last_diagnostic(capfd))


# ---------------------------------------------------------------------------
# One kind of damage at a time, to a settled table (nothing repairs it first)
# ---------------------------------------------------------------------------


@pytest.fixture(scope="module")
def internals_lib(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    out = tmp_path_factory.mktemp("internals_lib")
    return runtime_lib(out, defines=(ON, ORACLE), internals=True)


def _table(sim: Sim) -> bytes:
    buf = (ctypes.c_uint8 * (sim.n_sites * sim.n_procs))()
    sim.lib.inc_test_table(sim.h, buf)
    return bytes(buf)


def _r_tots(err: str) -> tuple[float, float]:
    live, full = re.search(r"r_tot (\S+), full rebuild (\S+)", err).groups()
    return float(live), float(full)


@pytest.mark.parametrize("where", ["first", "middle", "last"])
def test_active_set_alone_is_compared_at_every_site(
    where: str, internals_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    lib = internals_lib
    with Sim(lib, slab) as sim:
        site = {"first": 0, "middle": sim.n_sites // 2, "last": sim.n_sites - 1}[where]
        assert lib.inc_test_settle(sim.h) == 0
        lib.inc_test_flip_active(lib.inc_test_inc(sim.h), site)
        assert lib.inc_test_oracle(sim.h) == EILSEQ
    err = capfd.readouterr().err
    assert "0 missing, 0 extra pairs; 1 active-set differences" in err
    assert f"first active-set difference at site {site}" in err
    live, full = _r_tots(err)
    assert live == full, "this case must leave r_tot equal"


@pytest.mark.parametrize("damage", ["missing", "extra"])
def test_pair_past_the_other_lists_last_key_is_found(
    damage: str, oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    """Zero rate, so r_tot cannot show it: the merge must run both lists to their ends."""
    lib = oracle_lib
    with Sim(lib, slab) as sim:
        P, n = sim.n_procs, sim.n_sites
        assert lib.inc_test_settle(sim.h) == 0
        table = _table(sim)
        if damage == "missing":  # the largest enrolled key, gone from the live list
            p, s = max((p, s) for s in range(n) for p in range(P) if table[s * P + p])
        else:  # the largest possible key, in the live list only
            p, s = P - 1, n - 1
            assert not table[s * P + p]
        lib.inc_test_set_rate(sim.h, p, 0.0)  # before the first check, so in both tables
        (lib.inc_test_del_pair if damage == "missing" else lib.inc_test_add_pair)(sim.h, p, s)
        assert lib.inc_test_oracle(sim.h) == EILSEQ
    err = capfd.readouterr().err
    assert ("1 missing, 0 extra" if damage == "missing" else "0 missing, 1 extra") in err
    assert f"first {damage} pair: process {p} at site {s}" in err
    live, full = _r_tots(err)
    assert live == full, "this case must leave r_tot equal"


def test_one_ulp_of_r_tot_is_a_failure(
    oracle_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    lib = oracle_lib
    with Sim(lib, slab) as sim:
        P, n = sim.n_procs, sim.n_sites
        assert lib.inc_test_settle(sim.h) == 0
        table = _table(sim)
        counts = [sum(table[s * P + p] for s in range(n)) for p in range(P)]
        # One Process carries r_tot. A power-of-two count keeps count * rate exact.
        one = next(p for p, c in enumerate(counts) if c and not c & (c - 1))
        for p in range(P):
            lib.inc_test_set_rate(sim.h, p, float(p == one))
        assert lib.inc_test_oracle(sim.h) == 0  # the second table takes these rates
        lib.inc_test_set_rate(sim.h, one, math.nextafter(1.0, 2.0))
        assert lib.inc_test_oracle(sim.h) == EILSEQ
    live, full = _r_tots(capfd.readouterr().err)
    assert live == math.nextafter(full, math.inf)


@pytest.mark.parametrize("which", [1, 2], ids=["second table", "pair lists"])
def test_failed_oracle_allocation_is_not_a_pass(
    which: int, internals_lib: ctypes.CDLL, slab: Path, capfd: pytest.CaptureFixture
) -> None:
    lib = internals_lib
    with Sim(lib, slab) as sim:
        lib.inc_test_fail_alloc(which)
        try:
            assert lib.inc_test_run(sim.h, 10) == -errno.ENOMEM
        finally:
            lib.inc_test_fail_alloc(0)
        assert lib.inc_test_steps(sim.h) == 0
        assert lib.inc_test_oracle_checks(sim.h) == 0
    assert "[oracle] cannot allocate" in capfd.readouterr().err


def test_stamp_wrap_resets_the_marks(internals_lib: ctypes.CDLL, slab: Path) -> None:
    lib = internals_lib
    with Sim(lib, slab) as sim:
        assert lib.inc_test_step(sim.h) == 0
        lib.inc_test_before_stamp_wrap(lib.inc_test_inc(sim.h))
        assert lib.inc_test_step(sim.h) == 0  # its check compares with a full rebuild
        assert lib.inc_test_oracle_checks(sim.h) == 2


def test_batch_of_all_sites_but_one(
    oracle_lib: ctypes.CDLL, lasting_slab: Path, tmp_path: Path
) -> None:
    """Default 4: no cap below n_sites (the prototype's failure, at any size)."""
    lib, full = oracle_lib, runtime_lib(tmp_path)
    with Sim(lib, lasting_slab) as live, Sim(full, lasting_slab) as ref:
        n = live.n_sites
        assert n - 1 > 4096
        assert lib.inc_test_settle(live.h) == 0  # the set is empty now
        start = live.species()
        kept = n // 2
        for s in range(n):
            if s == kept:
                continue
            after = 1 if start[s] == SP_VACANT else SP_VACANT
            assert lib.inc_test_set_species(live.h, s, after) == 0
            assert full.inc_test_set_species(ref.h, s, after) == 0
        changed = (ctypes.c_int32 * n)()
        assert lib.inc_test_changed(live.h, changed) == n - 1
        assert sorted(changed[: n - 1]) == [s for s in range(n) if s != kept]

        want = (ctypes.c_uint8 * (n * live.n_procs))()
        full.inc_test_full_rebuild(ref.h, want)
        assert lib.inc_test_step(live.h) == 0  # oracle included: pairs, active set, r_tot
        assert _table(live) == bytes(want)
        assert lib.inc_test_r_tot(live.h) == full.inc_test_r_tot(ref.h)
        assert lib.inc_test_oracle_checks(live.h) == 1


# ---------------------------------------------------------------------------
# CMake and replica.c
# ---------------------------------------------------------------------------

CMAKE_ORACLE = (
    "-DPYLATKMC_INCREMENTAL=ON",
    "-DPYLATKMC_INCREMENTAL_ORACLE=ON",
    f"-DPYLATKMC_BUILD_HASH={TEST_HASH}",
)


def test_oracle_option_needs_incremental(tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    res = configure(tree, tmp_path / "build", "-DPYLATKMC_INCREMENTAL_ORACLE=ON")
    assert res.returncode != 0
    assert "PYLATKMC_INCREMENTAL=ON" in res.stderr


@pytest.mark.parametrize("every", ["0", "-1", "often", "1.5", "1000000000", "18446744073709551616"])
def test_bad_cadence_fails_configure(every: str, tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    res = configure(tree, tmp_path / "build", *CMAKE_ORACLE, f"-DPYLATKMC_ORACLE_EVERY={every}")
    assert res.returncode != 0
    assert "PYLATKMC_ORACLE_EVERY" in res.stderr


def test_nine_digit_cadence_is_accepted(tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    res = configure(tree, tmp_path / "build", *CMAKE_ORACLE, "-DPYLATKMC_ORACLE_EVERY=999999999")
    assert res.returncode == 0, res.stderr


def test_oracle_build_writes_the_keys(slab: Path, tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    binary = build(tree, tmp_path / "build", *CMAKE_ORACLE, "-DPYLATKMC_ORACLE_EVERY=3")
    manifest = (binary.parent / "BUILD-MANIFEST.txt").read_text()
    assert "PYLATKMC_INCREMENTAL_ORACLE: ON\n" in manifest
    assert "PYLATKMC_ORACLE_EVERY: 3\n" in manifest

    skip_unless_launchable(binary)
    proc, out = run_kmc(binary, slab, tmp_path / "run", steps=10, removal_every=1)
    assert proc.returncode == 0, proc.stderr
    text = (out / "replica_0000" / "summary.json").read_text()
    assert text.endswith('  "oracle_checks": 4,\n  "oracle_failures": 0\n}\n')
    summary = json.loads(text)
    assert summary["build_hash"] == TEST_HASH
    assert summary["run_rc"] == 0
    assert "oracle_checks" not in (out / "aggregate_summary.json").read_text()


def test_failed_oracle_shows_in_the_summary(slab: Path, tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    # A test tree whose tool writes the 1NN-only template.
    header = write_1nn_only_template(tmp_path / "template")
    (tree / "tools" / "gen_reach_template.py").write_text(
        "import shutil, sys\n"
        "from pathlib import Path\n"
        "Path(sys.argv[2]).parent.mkdir(parents=True, exist_ok=True)\n"
        f"shutil.copy({str(header)!r}, sys.argv[2])\n"
    )
    binary = build(tree, tmp_path / "build", *CMAKE_ORACLE)
    skip_unless_launchable(binary)
    proc, out = run_kmc(binary, slab, tmp_path / "run", steps=N_STEPS, removal_every=1)
    assert proc.returncode == 1, proc.stderr  # a failed replica fails the job; run_rc says why
    assert "[oracle] step" in proc.stderr
    summary = json.loads((out / "replica_0000" / "summary.json").read_text())
    assert summary["oracle_failures"] == 1
    assert summary["run_rc"] != 0
    assert summary["n_steps"] < N_STEPS
