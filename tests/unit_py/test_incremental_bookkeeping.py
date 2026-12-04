"""PYLATKMC_INCREMENTAL bookkeeping: per-site enrolment index and changed-site set.

* The index matches the dense table after 1e5 random add / delete / clear /
  delete-site operations.
* The 65th enrolment at one site stops the process with the site and count.
* Through kmc_step_once and the generated apply functions, the set holds
  exactly the last step's changed sites.

test_state_apply_actions.py and test_state_remove_detached.py cover the
set's writers one at a time.
"""

from __future__ import annotations

import ctypes
import random
import subprocess
import sys
from pathlib import Path

import pytest

from ._incremental_helpers import RUNTIME, Sim, make_slab, runtime_lib, shared_lib

ON = "-DPYLATKMC_INCREMENTAL"
CAP = 64  # AVAIL_SITES_MAX_PER_SITE


@pytest.fixture(scope="module")
def index_lib_path(tmp_path_factory: pytest.TempPathFactory) -> Path:
    src = RUNTIME / "core" / "avail_sites.c"
    return shared_lib(tmp_path_factory.mktemp("site_index"), "site_index", [src], ON)


@pytest.fixture(scope="module")
def index_lib(index_lib_path: Path) -> ctypes.CDLL:
    lib = ctypes.CDLL(str(index_lib_path))
    h, i32 = ctypes.c_void_p, ctypes.c_int32
    for name, restype, argtypes in (
        ("alloc", ctypes.c_int, [ctypes.POINTER(h), i32, i32]),
        ("free", None, [h]),
        ("clear", None, [h]),
        ("add", None, [h, i32, i32]),
        ("del", None, [h, i32, i32]),
        ("del_site", i32, [h, i32]),
        ("count", i32, [h, i32]),
        ("is_enrolled", i32, [h, i32, i32]),
        ("site_at", i32, [h, i32, i32]),
        ("count_at_site", i32, [h, i32]),
        ("proc_at_site", i32, [h, i32, i32]),
    ):
        getattr(lib, f"avail_sites_{name}").restype = restype
        getattr(lib, f"avail_sites_{name}").argtypes = argtypes
    return lib


def test_index_matches_dense_table_after_random_ops(index_lib: ctypes.CDLL) -> None:
    lib, n_procs, n_sites = index_lib, 96, 40
    h = ctypes.c_void_p()
    assert lib.avail_sites_alloc(ctypes.byref(h), n_procs, n_sites) == 0
    rng = random.Random(20260815)
    model: list[set[int]] = [set() for _ in range(n_sites)]

    def check() -> None:
        by_site: list[set[int]] = [set() for _ in range(n_sites)]
        for p in range(n_procs):
            for k in range(lib.avail_sites_count(h, p)):
                by_site[lib.avail_sites_site_at(h, p, k)].add(p)
        assert by_site == model  # dense table
        for s in range(n_sites):
            n = lib.avail_sites_count_at_site(h, s)
            listed = [lib.avail_sites_proc_at_site(h, s, j) for j in range(n)]
            assert len(listed) == len(set(listed))
            assert set(listed) == model[s]
            assert lib.avail_sites_proc_at_site(h, s, n) == -1
            assert all(lib.avail_sites_is_enrolled(h, p, s) == 1 for p in listed)

    n_clear = n_del_site = n_full = 0
    for op in range(100_000):
        x, p, s = rng.random(), rng.randrange(n_procs), rng.randrange(n_sites)
        if x < 0.0002:
            lib.avail_sites_clear(h)
            for procs in model:
                procs.clear()
            n_clear += 1
        elif x < 0.005:
            assert lib.avail_sites_del_site(h, s) == len(model[s])
            model[s].clear()
            n_del_site += 1
        elif x < 0.80:
            if p in model[s] or len(model[s]) < CAP:  # a duplicate add is a no-op
                lib.avail_sites_add(h, p, s)
                model[s].add(p)
                n_full += len(model[s]) == CAP
        else:  # a delete of an absent pair is a no-op
            lib.avail_sites_del(h, p, s)
            model[s].discard(p)
        if op % 2000 == 0:
            check()
    check()
    assert n_clear and n_del_site and n_full, "the mix must reach every operation and the cap"
    lib.avail_sites_free(h)


_OVERFLOW = """
import ctypes, sys
lib = ctypes.CDLL(sys.argv[1])
h = ctypes.c_void_p()
assert lib.avail_sites_alloc(ctypes.byref(h), 80, 9) == 0
for p in range(int(sys.argv[2])):
    lib.avail_sites_add(h, p, 7)
print("survived", flush=True)
"""


def test_index_overflow_stops_loudly(index_lib_path: Path) -> None:
    def add(n: int) -> subprocess.CompletedProcess:
        cmd = [sys.executable, "-c", _OVERFLOW, str(index_lib_path), str(n)]
        return subprocess.run(cmd, capture_output=True, text=True)

    at_cap = add(CAP)
    assert at_cap.returncode == 0, at_cap.stderr
    assert "survived" in at_cap.stdout
    over = add(CAP + 1)
    assert over.returncode != 0
    assert "survived" not in over.stdout
    assert "per-site enrolment index overflow" in over.stderr
    assert "site 7" in over.stderr
    assert f"{CAP} Processes" in over.stderr


def test_each_step_leaves_exactly_its_changed_sites(tmp_path: Path) -> None:
    lib = runtime_lib(tmp_path, defines=(ON,))
    slab = make_slab(tmp_path / "slab.kmcinit")
    with Sim(lib, slab) as sim:
        lib.inc_test_mark_changed(sim.h, 5)  # left over from before the first step
        buf = (ctypes.c_int32 * sim.n_sites)()
        kinds = set()
        for _ in range(300):
            before = sim.species()
            assert lib.inc_test_step(sim.h) == 0
            after = sim.species()
            diff = {s for s in range(sim.n_sites) if before[s] != after[s]}
            n = lib.inc_test_changed(sim.h, buf)
            assert sorted(buf[:n]) == sorted(diff)
            kinds.add(len(diff))
        assert kinds == {1, 2}, "expected dissolutions (1 site) and hops (2 sites)"
