"""Ctypes-driven tests for `state_remove_detached` (runtime/src/core/detach.c).

The function flood-fills over occupied 1NN links from every occupied
bottom-layer site (`layer_index == 0`) and sets every occupied site it does
not reach to Vacant via `state_apply_actions`, adding each removal to a
per-species counter array.

The lattice here is a small hand-built simple-cubic grid (6 x 6 x 6, PBC in
x/y, open in z, layer_index = z). The function only reads the 1NN CSR and
layer_index, so the grid's geometry does not need to be FCC.

Coverage:
* floating single atom removed, counted under its species
* floating 3-atom mixed-species cluster removed, counted per species
* overhang attached by one occupied 1NN chain is kept
* fully attached slab: returns 0, state untouched
* empty bottom layer: returns 0, nothing removed
* species / vac_list / vac_idx_of consistent after removal; n_vac grows by
  exactly the number removed; counters are added to, not overwritten
* -EINVAL with nothing mutated when the vacancy list cannot hold the removals
"""

from __future__ import annotations

import ctypes
import errno
import os
import shutil
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
RUNTIME_CORE = REPO_ROOT / "runtime" / "src" / "core"
SOURCES = [RUNTIME_CORE / "state_actions.c", RUNTIME_CORE / "detach.c"]
HELPERS_SRC = Path(__file__).parent / "_runtime_test_helpers.c"

EINVAL = -errno.EINVAL

SP_VACANT = 0
SP_NI = 1
SP_FE = 2
SP_CR = 3
SP_COUNT = 4

NX = NY = NZ = 6
N_SITES = NX * NY * NZ


def _site(x: int, y: int, z: int) -> int:
    return (z * NY + (y % NY)) * NX + (x % NX)


def _grid_csr() -> tuple[list[int], list[int], list[int]]:
    """Simple-cubic 1NN CSR with PBC in x/y, open in z; layer_index = z."""
    offsets = [0]
    indices: list[int] = []
    layer = []
    for z in range(NZ):
        for y in range(NY):
            for x in range(NX):
                nbrs = [
                    _site(x + 1, y, z),
                    _site(x - 1, y, z),
                    _site(x, y + 1, z),
                    _site(x, y - 1, z),
                ]
                if z > 0:
                    nbrs.append(_site(x, y, z - 1))
                if z < NZ - 1:
                    nbrs.append(_site(x, y, z + 1))
                indices.extend(sorted(nbrs))
                offsets.append(len(indices))
                layer.append(z)
    return offsets, indices, layer


def _slab_species(n_layers: int = 2) -> list[int]:
    """Ni in layers [0, n_layers), Vacant above."""
    return [SP_NI if s < n_layers * NX * NY else SP_VACANT for s in range(N_SITES)]


def _have_cc() -> bool:
    return shutil.which("cc") is not None


@pytest.fixture(scope="module")
def lib(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    return _build_lib(tmp_path_factory)


@pytest.fixture(scope="module")
def lib_incremental(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    lib = _build_lib(tmp_path_factory, incremental=True)
    lib.changed_sites_get.restype = ctypes.c_int32
    lib.changed_sites_get.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.POINTER(ctypes.c_int32)),
    ]
    return lib


def _build_lib(tmp_path_factory: pytest.TempPathFactory, incremental: bool = False) -> ctypes.CDLL:
    if not _have_cc():
        pytest.skip("cc not on PATH")
    for src in [*SOURCES, HELPERS_SRC]:
        if not src.is_file():
            pytest.fail(f"missing source: {src}")

    builddir = tmp_path_factory.mktemp("detach_lib")
    libname = "libdetach.dylib" if os.uname().sysname == "Darwin" else "libdetach.so"
    libpath = builddir / libname
    extra = []
    if incremental:
        extra = ["-DPYLATKMC_INCREMENTAL", str(RUNTIME_CORE / "changed_sites.c")]
    cmd = [
        "cc",
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-O2",
        "-DNDEBUG",
        "-fPIC",
        "-shared",
        "-I",
        str(RUNTIME_CORE),
        *[str(s) for s in SOURCES],
        str(HELPERS_SRC),
        *extra,
        "-o",
        str(libpath),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        pytest.fail(f"detach + helpers failed to compile:\n  stderr:\n{res.stderr}")

    lib = ctypes.CDLL(str(libpath))
    lib.state_remove_detached.restype = ctypes.c_int32
    lib.state_remove_detached.argtypes = [
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.POINTER(ctypes.c_uint64),
    ]
    lib.pylatkmc_test_make_lattice.restype = ctypes.c_void_p
    lib.pylatkmc_test_make_lattice.argtypes = [
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32),
    ]
    lib.pylatkmc_test_lattice_set_layer_index.restype = ctypes.c_int
    lib.pylatkmc_test_lattice_set_layer_index.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_int8),
    ]
    lib.pylatkmc_test_free_lattice.restype = None
    lib.pylatkmc_test_free_lattice.argtypes = [ctypes.c_void_p]
    lib.pylatkmc_test_state_size.restype = ctypes.c_size_t
    lib.pylatkmc_test_state_size.argtypes = []
    lib.pylatkmc_test_state_last_apply_rc_offset.restype = ctypes.c_size_t
    lib.pylatkmc_test_state_last_apply_rc_offset.argtypes = []
    lib.incremental = incremental  # picks the State mirror
    lib.pylatkmc_test_make_state.restype = ctypes.c_void_p
    lib.pylatkmc_test_make_state.argtypes = [
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.pylatkmc_test_free_state.restype = None
    lib.pylatkmc_test_free_state.argtypes = [ctypes.c_void_p]
    return lib


_STATE_PREFIX = [
    ("species", ctypes.c_void_p),
    ("vac_list", ctypes.c_void_p),
    ("vac_idx_of", ctypes.c_void_p),
    ("n_vac", ctypes.c_int32),
    ("n_vac_max", ctypes.c_int32),
    ("time_s", ctypes.c_double),
    ("step", ctypes.c_uint64),
    ("unwrapped_xyz", ctypes.c_void_p),
    ("motif_counts", ctypes.c_uint64 * 8),
    ("direction_counts", ctypes.c_uint64 * 5),
    ("n_dissolution", ctypes.c_uint64),
    ("n_detached_removed", ctypes.c_uint64 * 4),
]


class _CState(ctypes.Structure):
    """runtime/src/core/state.h `State` in a default (incremental-off) build."""

    _fields_ = [*_STATE_PREFIX, ("last_apply_rc", ctypes.c_int32), ("time_lo_s", ctypes.c_double)]


class _CStateIncremental(ctypes.Structure):
    """`State` in a -DPYLATKMC_INCREMENTAL build."""

    _fields_ = [
        *_STATE_PREFIX,
        ("changed", ctypes.c_void_p),
        ("last_apply_rc", ctypes.c_int32),
        ("time_lo_s", ctypes.c_double),
    ]


class _System:
    """Owns a test Lattice + State + scratch buffers for one test."""

    def __init__(self, lib: ctypes.CDLL, species: list[int], n_vac_max: int | None = None):
        self.lib = lib
        offsets, indices, layer = _grid_csr()
        off_arr = (ctypes.c_int32 * len(offsets))(*offsets)
        idx_arr = (ctypes.c_int32 * len(indices))(*indices)
        self.lat = lib.pylatkmc_test_make_lattice(N_SITES, off_arr, idx_arr)
        assert self.lat
        layer_arr = (ctypes.c_int8 * N_SITES)(*layer)
        assert lib.pylatkmc_test_lattice_set_layer_index(self.lat, layer_arr) == 0

        vac = [s for s in range(N_SITES) if species[s] == SP_VACANT]
        if n_vac_max is None:
            n_vac_max = N_SITES
        sp_arr = (ctypes.c_uint8 * N_SITES)(*species)
        vac_arr = (ctypes.c_int32 * max(len(vac), 1))(*vac)
        self.st = lib.pylatkmc_test_make_state(N_SITES, n_vac_max, len(vac), vac_arr, sp_arr)
        assert self.st

        self.queue = (ctypes.c_int32 * N_SITES)()
        self.seen = (ctypes.c_uint8 * N_SITES)()
        self.counts = (ctypes.c_uint64 * SP_COUNT)()

    def __enter__(self) -> _System:
        return self

    def __exit__(self, *exc: object) -> None:
        self.lib.pylatkmc_test_free_state(self.st)
        self.lib.pylatkmc_test_free_lattice(self.lat)

    def remove(self) -> int:
        return int(
            self.lib.state_remove_detached(self.st, self.lat, self.queue, self.seen, self.counts)
        )

    def _view(self) -> _CState | _CStateIncremental:
        mirror = _CStateIncremental if self.lib.incremental else _CState
        return mirror.from_address(self.st)

    @property
    def n_vac(self) -> int:
        return int(self._view().n_vac)

    @property
    def time_step(self) -> tuple[float, int]:
        v = self._view()
        return float(v.time_s), int(v.step)

    def species(self) -> list[int]:
        ptr = ctypes.cast(self._view().species, ctypes.POINTER(ctypes.c_uint8))
        return [int(ptr[s]) for s in range(N_SITES)]

    def vac_list(self) -> list[int]:
        ptr = ctypes.cast(self._view().vac_list, ctypes.POINTER(ctypes.c_int32))
        return [int(ptr[i]) for i in range(self.n_vac)]

    def vac_idx_of(self) -> list[int]:
        ptr = ctypes.cast(self._view().vac_idx_of, ctypes.POINTER(ctypes.c_int32))
        return [int(ptr[s]) for s in range(N_SITES)]

    def changed(self) -> list[int]:
        out = ctypes.POINTER(ctypes.c_int32)()
        n = self.lib.changed_sites_get(self._view().changed, ctypes.byref(out))
        return sorted(out[i] for i in range(n))

    def check_invariants(self) -> None:
        species = self.species()
        vac_list = self.vac_list()
        vac_idx = self.vac_idx_of()
        for k, site in enumerate(vac_list):
            assert vac_idx[site] == k
        for s in range(N_SITES):
            if vac_idx[s] >= 0:
                assert species[s] == SP_VACANT
                assert vac_list[vac_idx[s]] == s
            else:
                assert species[s] != SP_VACANT


# Sites used by several tests. Slab = layers 0-1 (Ni).
SINGLE = _site(4, 4, 4)
CLUSTER = [_site(1, 4, 4), _site(1, 4, 5), _site(1, 5, 5)]  # mutual chain, no slab contact
OVERHANG = [_site(1, 1, 2), _site(1, 1, 3), _site(2, 1, 3)]  # chain down to the slab


def test_floating_single_removed_and_counted(lib: ctypes.CDLL) -> None:
    species = _slab_species()
    species[SINGLE] = SP_FE
    with _System(lib, species) as sysm:
        n_vac0 = sysm.n_vac
        assert sysm.remove() == 1
        assert sysm.species()[SINGLE] == SP_VACANT
        assert list(sysm.counts) == [0, 0, 1, 0]
        assert sysm.n_vac == n_vac0 + 1
        sysm.check_invariants()


def test_floating_mixed_cluster_removed_per_species(lib: ctypes.CDLL) -> None:
    species = _slab_species()
    for s, sp in zip(CLUSTER, (SP_NI, SP_FE, SP_CR)):
        species[s] = sp
    with _System(lib, species) as sysm:
        n_vac0 = sysm.n_vac
        assert sysm.remove() == 3
        after = sysm.species()
        assert all(after[s] == SP_VACANT for s in CLUSTER)
        assert list(sysm.counts) == [0, 1, 1, 1]
        assert sysm.n_vac == n_vac0 + 3
        sysm.check_invariants()


def test_overhang_kept_dust_removed(lib: ctypes.CDLL) -> None:
    species = _slab_species()
    for s in OVERHANG:
        species[s] = SP_CR
    species[SINGLE] = SP_NI
    for s, sp in zip(CLUSTER, (SP_NI, SP_FE, SP_FE)):
        species[s] = sp
    with _System(lib, species) as sysm:
        n_vac0 = sysm.n_vac
        assert sysm.remove() == 4
        after = sysm.species()
        assert all(after[s] == SP_CR for s in OVERHANG)
        assert after[SINGLE] == SP_VACANT
        assert all(after[s] == SP_VACANT for s in CLUSTER)
        assert after[: 2 * NX * NY] == species[: 2 * NX * NY]  # slab untouched
        assert list(sysm.counts) == [0, 2, 2, 0]
        assert sysm.n_vac == n_vac0 + 4
        sysm.check_invariants()


def test_fully_attached_slab_untouched(lib: ctypes.CDLL) -> None:
    species = _slab_species()
    for s in OVERHANG:
        species[s] = SP_NI
    with _System(lib, species) as sysm:
        before = (sysm.species(), sysm.vac_list(), sysm.vac_idx_of(), sysm.n_vac)
        assert sysm.remove() == 0
        assert (sysm.species(), sysm.vac_list(), sysm.vac_idx_of(), sysm.n_vac) == before
        assert list(sysm.counts) == [0, 0, 0, 0]
        assert sysm.time_step == (0.0, 0)


def test_empty_bottom_layer_removes_nothing(lib: ctypes.CDLL) -> None:
    species = _slab_species(n_layers=3)
    for s in range(NX * NY):  # empty layer 0
        species[s] = SP_VACANT
    species[SINGLE] = SP_NI
    with _System(lib, species) as sysm:
        before = (sysm.species(), sysm.vac_list(), sysm.n_vac)
        assert sysm.remove() == 0
        assert (sysm.species(), sysm.vac_list(), sysm.n_vac) == before
        assert list(sysm.counts) == [0, 0, 0, 0]


def test_counters_are_added_to(lib: ctypes.CDLL) -> None:
    species = _slab_species()
    species[SINGLE] = SP_NI
    with _System(lib, species) as sysm:
        sysm.counts[SP_NI] = 5
        sysm.counts[SP_CR] = 7
        assert sysm.remove() == 1
        assert list(sysm.counts) == [0, 6, 0, 7]


def test_vacancy_list_too_small_rejects_without_mutation(lib: ctypes.CDLL) -> None:
    species = _slab_species()
    for s in CLUSTER:
        species[s] = SP_NI
    n_vac0 = species.count(SP_VACANT)
    # Room for two more vacancies; the cluster needs three.
    with _System(lib, species, n_vac_max=n_vac0 + 2) as sysm:
        before = (sysm.species(), sysm.vac_list(), sysm.vac_idx_of(), sysm.n_vac)
        assert sysm.remove() == EINVAL
        assert (sysm.species(), sysm.vac_list(), sysm.vac_idx_of(), sysm.n_vac) == before
        assert list(sysm.counts) == [0, 0, 0, 0]


def test_changed_set_holds_a_whole_batch(lib_incremental: ctypes.CDLL) -> None:
    """A removal batch is one action per site; the set must not cap it (default 4)."""
    cloud = [_site(x, y, 4) for x in range(NX) for y in range(NY)]
    assert len(cloud) > 16
    species = _slab_species()
    for s in cloud:
        species[s] = SP_FE
    with _System(lib_incremental, species) as sysm:
        assert sysm.changed() == []
        assert sysm.remove() == len(cloud)
        assert sysm.changed() == sorted(cloud)
        sysm.check_invariants()


@pytest.mark.parametrize("lib_name", ["lib", "lib_incremental"])
def test_state_mirror_matches_the_c_layout(lib_name: str, request: pytest.FixtureRequest) -> None:
    lib = request.getfixturevalue(lib_name)
    mirror = _CStateIncremental if lib.incremental else _CState
    assert ctypes.sizeof(mirror) == lib.pylatkmc_test_state_size()
    assert mirror.last_apply_rc.offset == lib.pylatkmc_test_state_last_apply_rc_offset()
