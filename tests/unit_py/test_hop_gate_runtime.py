"""Runtime enrolment tests for the hop landing-site gate.

With rate_data.hop_min_final_coordination = m > 0 every hop Process carries
`ANCHOR 1nn Occupied >= t`: t = m+1 for a 1NN-direction hop (its mover is one
of the anchor's 1NN and is counted) and t = m for a 2NN-direction hop. So a hop
may fire only if the mover keeps >= m occupied 1NN at the landing site, not
counting its own origin. These tests generate proclists with m = 1 (gated) and
m = 0 (ungated, as today), compile each with the real runtime into a shared
library and drive touchup_a / kmc_step_once / kmc_run through ctypes.

Models (generated into tmp; models/ is never touched):
  * ni_example: the vendored pure-Ni catalogue as shipped.
  * ni_1nn: the same catalogue without its one 2NN family, so every hop is
    1NN and the runtime pre-check oracle (pylatkmc_test_vacancy_accepts_atom,
    test-only, never in the shipped runtime) is exact.
  * all_dirs: a synthetic catalogue, one unbucketed row per family, giving a
    hop in all 12 1NN and all 6 2NN directions with no vacancy-count gates, so
    enrolment depends only on geometry and the gate.
  * unguarded: three hand-built Processes whose non-anchor action site has no
    Condition (legal IR; translator.py never emits it), so a selected event can
    resolve to the stub site or fail its `before` check. For rejected events
    in kmc.c.

Slab: FCC(100), 6 x 6 sites per layer, 12 layers (0 = bottom), PBC in x/y and
open in z, like tools/build_initial_config.py. Each test chooses which sites
hold atoms. Expected results are computed in Python from this geometry, not
read back from the runtime.

Skipped without cc.
"""

from __future__ import annotations

import ctypes
import errno
import math
import os
import random
import re
import shutil
import subprocess
from collections.abc import Callable, Iterator
from pathlib import Path

import pytest

from pylatkmc import load
from pylatkmc.codegen import _build_proclist_c, _build_proclist_h, generate
from pylatkmc.processes import Action, Condition, CoordOffset, Process
from pylatkmc.rate_expression import KB_EV_PER_K

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
RUNTIME = REPO_ROOT / "runtime" / "src"
CORE = RUNTIME / "core"
IO = RUNTIME / "io"
HELPERS_SRC = Path(__file__).parent / "_runtime_test_helpers.c"
NI_EXAMPLE = REPO_ROOT / "models" / "ni_example" / "ni_example.kmcspec.toml"
NI_CSV = NI_EXAMPLE.parent / "data" / "rate_lookup_table_family.csv"

RUNTIME_SOURCES = [
    *(
        CORE / f
        for f in (
            "active_filter.c",
            "avail_sites.c",
            "coord_codes.c",
            "detach.c",
            "kmc.c",
            "lattice.c",
            "rng.c",
            "state.c",
            "state_actions.c",
        )
    ),
    IO / "xyz_writer.c",
    IO / "pykmc_out.c",
]

SP_VACANT, SP_NI = 0, 1
T_K = 500.0
WARNING = "detached removal on an ungated model evaporates the slab"

# ---------------------------------------------------------------------------
# FCC(100) slab geometry
# ---------------------------------------------------------------------------
#
# A site is (X, Y, z): X = 2x/nn_d and Y = 2y/nn_d (integers, same parity as
# z) and z = layer. DELTA mirrors NEIGHBOUR_CODE_DELTAS in coord_codes.c in
# these units.

NX = NY = 6
NZ = 12
TOP = NZ - 1
NN_D = 2.49
LS = NN_D / math.sqrt(2.0)

DELTA: dict[str, tuple[int, int, int]] = {
    "NC_NN1_PX": (2, 0, 0),
    "NC_NN1_MX": (-2, 0, 0),
    "NC_NN1_PY": (0, 2, 0),
    "NC_NN1_MY": (0, -2, 0),
    "NC_NN1_DOWN_PP": (1, 1, -1),
    "NC_NN1_DOWN_PM": (1, -1, -1),
    "NC_NN1_DOWN_MP": (-1, 1, -1),
    "NC_NN1_DOWN_MM": (-1, -1, -1),
    "NC_NN1_UP_PP": (1, 1, 1),
    "NC_NN1_UP_PM": (1, -1, 1),
    "NC_NN1_UP_MP": (-1, 1, 1),
    "NC_NN1_UP_MM": (-1, -1, 1),
    "NC_NN2_DIAG_PP": (2, 2, 0),
    "NC_NN2_DIAG_PM": (2, -2, 0),
    "NC_NN2_DIAG_MP": (-2, 2, 0),
    "NC_NN2_DIAG_MM": (-2, -2, 0),
    "NC_NN2_PX": (4, 0, 0),
    "NC_NN2_MX": (-4, 0, 0),
    "NC_NN2_PY": (0, 4, 0),
    "NC_NN2_MY": (0, -4, 0),
    "NC_NN2_PZ": (0, 0, 2),
    "NC_NN2_MZ": (0, 0, -2),
}
NN1_CODES = [c for c in DELTA if c.startswith("NC_NN1_")]
# The real FCC 2NN. NC_NN2_PX/MX/PY/MY are 2 nn_d away, so they are never a
# 2NN CSR edge and always resolve to the stub site.
NN2_CODES = [c for c in DELTA if c.startswith("NC_NN2_DIAG_")] + ["NC_NN2_PZ", "NC_NN2_MZ"]
LATERAL = {"NC_NN1_PX", "NC_NN1_MX", "NC_NN1_PY", "NC_NN1_MY"}
# A hop's code is where the MOVER sits relative to the anchor (landing site).
MOVES_UP = {c for c in NN1_CODES if "_DOWN_" in c}
MOVES_DOWN = {c for c in NN1_CODES if "_UP_" in c}


def _threshold(code: str) -> int:
    """Pre-hop occupied-1NN count the anchor needs at m = 1."""
    return 2 if code in NN1_CODES else 1


class _Slab:
    def __init__(self) -> None:
        self.xyz: list[tuple[int, int, int]] = []
        self.index: dict[tuple[int, int, int], int] = {}
        for z in range(NZ):
            for i in range(NX):
                for j in range(NY):
                    key = (2 * i + z % 2, 2 * j + z % 2, z)
                    self.index[key] = len(self.xyz)
                    self.xyz.append(key)
        self.n = len(self.xyz)
        self.layer = [k[2] for k in self.xyz]
        self.nn1 = [sorted(self._nbrs(s, NN1_CODES)) for s in range(self.n)]
        self.nn2 = [sorted(self._nbrs(s, NN2_CODES)) for s in range(self.n)]

    def at(self, i: int, j: int, z: int) -> int:
        return self.index[((2 * i + z % 2) % (2 * NX), (2 * j + z % 2) % (2 * NY), z)]

    def nbr(self, s: int, code: str) -> int | None:
        """Site at `code` from s, or None where the runtime has the stub site."""
        if code not in NN1_CODES and code not in NN2_CODES:
            return None
        x, y, z = self.xyz[s]
        dx, dy, dz = DELTA[code]
        if not 0 <= z + dz < NZ:
            return None
        return self.index[((x + dx) % (2 * NX), (y + dy) % (2 * NY), z + dz)]

    def _nbrs(self, s: int, codes: list[str]) -> list[int]:
        return [t for c in codes if (t := self.nbr(s, c)) is not None]

    def occupied_1nn(self, species: list[int], s: int, exclude: int | None = None) -> int:
        return sum(1 for t in self.nn1[s] if species[t] != SP_VACANT and t != exclude)

    def positions(self) -> list[float]:
        return [v for x, y, z in self.xyz for v in (x / 2 * NN_D, y / 2 * NN_D, z * LS)]

    def slab(self, top: int) -> list[int]:
        """Ni in layers 0..top, Vacant above."""
        return [SP_NI if z <= top else SP_VACANT for z in self.layer]


SLAB = _Slab()

# ---------------------------------------------------------------------------
# Model generation and compilation
# ---------------------------------------------------------------------------

_CSV_FIELDS = (
    "family_id",
    "family_bucket_id",
    "n_events",
    "Ea_mean_eV",
    "Ea_std_eV",
    "Ea_min_eV",
    "Ea_max_eV",
)


def _write_csv(model: str, path: Path) -> None:
    if model == "ni_example":
        shutil.copyfile(NI_CSV, path)
    elif model == "ni_1nn":
        lines = NI_CSV.read_text().splitlines(keepends=True)
        kept = [ln for ln in lines[1:] if not ln.startswith("subsurface_2NN_diagonal,")]
        assert len(kept) < len(lines) - 1
        path.write_text(lines[0] + "".join(kept))
    elif model == "all_dirs":
        # bulk_1NN_inplane: all 12 1NN directions. surface_2NN_diagonal: the 4
        # in-plane 2NN. subsurface_2NN_diagonal: the 6 axial codes (only PZ/MZ
        # are real 2NN). "(empty)" buckets carry no vacancy-count gates.
        rows = [
            f"{fam},(empty),10,{ea},0.0,{ea},{ea}"
            for fam, ea in (
                ("bulk_1NN_inplane", 0.30),
                ("surface_2NN_diagonal", 0.40),
                ("subsurface_2NN_diagonal", 0.45),
            )
        ]
        path.write_text(",".join(_CSV_FIELDS) + "\n" + "\n".join(rows) + "\n")
    else:
        raise ValueError(model)


def _unguarded_processes() -> list[Process]:
    """Action sites without a Condition. Each `hop` vacates one, which at a
    boundary makes HopOutcome.v_dest the stub site. `rev` fills one (v_origin =
    stub) and vacates another; its MX Condition only makes the anchor unique."""
    anchor, px, mx, up, down = (
        CoordOffset(code=f"NC_{c}")
        for c in ("ANCHOR", "NN1_PX", "NN1_MX", "NN1_UP_PP", "NN1_DOWN_PP")
    )
    vacant = Condition(coord=anchor, species="Vacant")
    table = (
        ("hop__nn1_up_pp__ni", (vacant,), anchor, up),
        ("hop__nn1_down_pp__ni", (vacant,), anchor, down),
        ("rev__nn1_up_pp__ni", (vacant, Condition(coord=mx, species="Ni")), up, px),
    )
    return [
        Process(
            name=name,
            family_id="unguarded",
            Ea_eV=0.1,
            rate_constant=1.0,
            conditions=conditions,
            actions=(
                Action(coord=filled, before="Vacant", after="Ni"),
                Action(coord=vacated, before="Ni", after="Vacant"),
            ),
        )
        for name, conditions, filled, vacated in table
    ]


def _generate(model: str, m: int, work: Path) -> Path:
    """Generate proclist.{c,h} for `model` at gate m into work/gen."""
    if model == "unguarded":
        assert m == 0
        gen = work / "gen"
        gen.mkdir()
        procs, spec = _unguarded_processes(), load(NI_EXAMPLE)
        (gen / "proclist.c").write_text(_build_proclist_c(procs, spec))
        (gen / "proclist.h").write_text(_build_proclist_h(spec, procs))
        return gen
    csv = work / "family.csv"
    _write_csv(model, csv)
    text = re.sub(
        r"^family_table\s*=.*$", f'family_table = "{csv}"', NI_EXAMPLE.read_text(), flags=re.M
    )
    text = text.replace("[rate_data]\n", f"[rate_data]\nhop_min_final_coordination = {m}\n")
    spec_path = work / f"{model}_m{m}.kmcspec.toml"
    spec_path.write_text(text)
    gen = work / "gen"
    generate(load(spec_path), gen, spec_path=spec_path)
    has_macro = (
        "#define PYLATKMC_HOP_MIN_FINAL_COORDINATION 1\n" in (gen / "proclist.h").read_text()
    )
    assert has_macro == (m == 1)
    return gen


def _compile(gen: Path, out: Path) -> None:
    # No -DNDEBUG: avail_sites asserts abort on a double enrolment.
    cmd = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-fPIC", "-shared",
        "-I", str(gen), "-I", str(RUNTIME), "-I", str(CORE), "-I", str(IO),
        *[str(s) for s in RUNTIME_SOURCES], str(gen / "proclist.c"), str(HELPERS_SRC),
        "-lm", "-o", str(out),
    ]  # fmt: skip
    res = subprocess.run(cmd, capture_output=True, text=True)
    assert res.returncode == 0, f"runtime + proclist failed to compile:\n{res.stderr}"


def _proc_names(proclist_c: Path) -> list[str]:
    text = proclist_c.read_text()
    body = text[text.index("enum {") : text.index("N_PROCS\n};")]
    return re.findall(r"^\s+P_(\w+),$", body, flags=re.M)


VP, I32, U8 = ctypes.c_void_p, ctypes.c_int32, ctypes.c_uint8


def _declare(lib: ctypes.CDLL) -> None:
    sig: dict[str, tuple[object, list[object]]] = {
        "pylatkmc_test_make_lattice_full": (
            VP,
            [
                I32,
                ctypes.POINTER(ctypes.c_float),
                ctypes.POINTER(ctypes.c_float),
                ctypes.c_float,
                ctypes.POINTER(I32),
                ctypes.POINTER(I32),
                ctypes.POINTER(I32),
                ctypes.POINTER(I32),
            ],
        ),
        "pylatkmc_test_lattice_set_layer_index": (
            ctypes.c_int,
            [VP, ctypes.POINTER(ctypes.c_int8)],
        ),
        "pylatkmc_test_free_lattice": (None, [VP]),
        "pylatkmc_test_make_state": (
            VP,
            [I32, I32, I32, ctypes.POINTER(I32), ctypes.POINTER(U8)],
        ),
        "pylatkmc_test_free_state": (None, [VP]),
        "pylatkmc_test_vacancy_accepts_atom": (ctypes.c_int, [VP, VP, I32]),
        "pylatkmc_test_make_kmc_ctx": (
            VP,
            [
                VP,
                VP,
                VP,
                VP,
                VP,
                ctypes.c_double,
                ctypes.c_uint64,
                ctypes.c_uint64,
                ctypes.POINTER(I32),
                ctypes.POINTER(U8),
            ],
        ),
        "pylatkmc_test_free_kmc_ctx": (None, [VP]),
        "lattice_build_coord_table": (ctypes.c_int, [VP]),
        "avail_sites_alloc": (ctypes.c_int, [ctypes.POINTER(VP), I32, I32]),
        "avail_sites_free": (None, [VP]),
        "avail_sites_set_rate": (None, [VP, I32, ctypes.c_double]),
        "avail_sites_clear": (None, [VP]),
        "avail_sites_count": (I32, [VP, I32]),
        "avail_sites_site_at": (I32, [VP, I32, I32]),
        "active_filter_alloc": (ctypes.c_int, [ctypes.POINTER(VP), I32, I32]),
        "active_filter_compute_static": (None, [VP, VP]),
        "active_filter_free": (None, [VP]),
        "rng_seed": (None, [VP, ctypes.c_uint64, ctypes.c_uint32]),
        "rng_next_double": (ctypes.c_double, [VP]),
        "pylatkmc_test_state_size": (ctypes.c_size_t, []),
        "pylatkmc_test_state_last_apply_rc_offset": (ctypes.c_size_t, []),
        "rng_next_open": (ctypes.c_double, [VP]),
        "rng_next_u64": (ctypes.c_uint64, [VP]),
        "avail_sites_r_tot": (ctypes.c_double, [VP]),
        "touchup_a": (None, [VP, VP, VP, ctypes.c_int]),
        "kmc_step_once": (
            ctypes.c_int,
            [VP, ctypes.POINTER(I32), ctypes.POINTER(I32), ctypes.POINTER(ctypes.c_double)],
        ),
        "kmc_run": (ctypes.c_int, [VP]),
        "state_remove_detached": (
            I32,
            [VP, VP, ctypes.POINTER(I32), ctypes.POINTER(U8), ctypes.POINTER(ctypes.c_uint64)],
        ),
    }
    for name, (restype, argtypes) in sig.items():
        fn = getattr(lib, name)
        fn.restype = restype
        fn.argtypes = argtypes


class _RateConst(ctypes.Structure):
    _fields_ = [
        ("prefactor_Hz", ctypes.c_double),
        ("Ea_eV", ctypes.c_double),
        ("is_electrochemical", ctypes.c_int32),
        ("_pad", ctypes.c_int32),
    ]


class _CState(ctypes.Structure):
    """runtime/src/core/state.h `State` in a default (incremental-off) build,
    as these libraries are compiled."""

    _fields_ = [
        ("species", VP),
        ("vac_list", VP),
        ("vac_idx_of", VP),
        ("n_vac", I32),
        ("n_vac_max", I32),
        ("time_s", ctypes.c_double),
        ("step", ctypes.c_uint64),
        ("unwrapped_xyz", VP),
        ("motif_counts", ctypes.c_uint64 * 8),
        ("direction_counts", ctypes.c_uint64 * 5),
        ("n_dissolution", ctypes.c_uint64),
        ("n_detached_removed", ctypes.c_uint64 * 4),
        ("last_apply_rc", I32),
        ("time_lo_s", ctypes.c_double),
    ]


class _Runtime:
    """One compiled (model, m) library with a lattice and an AvailSites."""

    def __init__(self, libpath: Path, gen: Path) -> None:
        self.lib = lib = ctypes.CDLL(str(libpath))
        _declare(lib)
        self.names = _proc_names(gen / "proclist.c")
        self.n_procs = I32.in_dll(lib, "pylatkmc_n_procs").value
        assert self.n_procs == len(self.names)
        # Process names end in __<direction label>__ni (translator._safe_name).
        self.codes = ["NC_" + nm.rsplit("__", 2)[1].upper() for nm in self.names]
        assert set(self.codes) <= set(DELTA)

        n = SLAB.n
        n1o, n1i = _csr(SLAB.nn1)
        n2o, n2i = _csr(SLAB.nn2)
        self.lat = lib.pylatkmc_test_make_lattice_full(
            n,
            (ctypes.c_float * (3 * n))(*SLAB.positions()),
            (ctypes.c_float * 3)(NX * NN_D, NY * NN_D, (NZ + 10) * LS),
            NN_D,
            (I32 * len(n1o))(*n1o),
            (I32 * len(n1i))(*n1i),
            (I32 * len(n2o))(*n2o),
            (I32 * len(n2i))(*n2i),
        )
        assert self.lat
        assert (
            lib.pylatkmc_test_lattice_set_layer_index(self.lat, (ctypes.c_int8 * n)(*SLAB.layer))
            == 0
        )
        assert lib.lattice_build_coord_table(self.lat) == 0

        self.as_ = VP()
        assert lib.avail_sites_alloc(ctypes.byref(self.as_), self.n_procs, n) == 0
        table_addr = VP.in_dll(lib, "pylatkmc_rate_table").value
        table = (_RateConst * self.n_procs).from_address(table_addr)
        for p, rc in enumerate(table):
            assert rc.is_electrochemical == 0
            lib.avail_sites_set_rate(
                self.as_, p, rc.prefactor_Hz * math.exp(-rc.Ea_eV / (KB_EV_PER_K * T_K))
            )

    def close(self) -> None:
        self.lib.avail_sites_free(self.as_)
        self.lib.pylatkmc_test_free_lattice(self.lat)

    def make_state(self, species: list[int]) -> int:
        vac = [s for s, v in enumerate(species) if v == SP_VACANT]
        st = self.lib.pylatkmc_test_make_state(
            SLAB.n, SLAB.n, len(vac), (I32 * max(len(vac), 1))(*vac), (U8 * SLAB.n)(*species)
        )
        assert st
        return st

    def enrolments(self, species: list[int], oracle: bool = False) -> set[tuple[str, int]]:
        """{(process name, anchor)} after touchup_a at every site. With
        `oracle`, vacant sites the pre-check oracle rejects are skipped."""
        lib = self.lib
        st = self.make_state(species)
        try:
            lib.avail_sites_clear(self.as_)
            for s in range(SLAB.n):
                if (
                    oracle
                    and species[s] == SP_VACANT
                    and not lib.pylatkmc_test_vacancy_accepts_atom(self.lat, st, s)
                ):
                    continue
                lib.touchup_a(self.lat, st, self.as_, s)
            return {
                (self.names[p], lib.avail_sites_site_at(self.as_, p, k))
                for p in range(self.n_procs)
                for k in range(lib.avail_sites_count(self.as_, p))
            }
        finally:
            lib.pylatkmc_test_free_state(st)

    def hops(self, species: list[int]) -> set[tuple[int, int, str]]:
        """{(mover, anchor, code)} for every enrolled hop."""
        code_of = dict(zip(self.names, self.codes))
        out = set()
        for name, anchor in self.enrolments(species):
            code = code_of[name]
            mover = SLAB.nbr(anchor, code)
            assert mover is not None and species[mover] == SP_NI and species[anchor] == SP_VACANT
            out.add((mover, anchor, code))
        return out


def _csr(adj: list[list[int]]) -> tuple[list[int], list[int]]:
    offsets, indices = [0], []
    for row in adj:
        indices.extend(row)
        offsets.append(len(indices))
    return offsets, indices


@pytest.fixture(scope="module")
def runtime(
    tmp_path_factory: pytest.TempPathFactory,
) -> Iterator[Callable[[str, int], _Runtime]]:
    if shutil.which("cc") is None:
        pytest.skip("cc not on PATH")
    cache: dict[tuple[str, int], _Runtime] = {}

    def get(model: str, m: int) -> _Runtime:
        if (model, m) not in cache:
            work = tmp_path_factory.mktemp(f"{model}_m{m}")
            gen = _generate(model, m, work)
            ext = "dylib" if os.uname().sysname == "Darwin" else "so"
            libpath = work / f"libhopgate_{model}_m{m}.{ext}"
            _compile(gen, libpath)
            cache[(model, m)] = _Runtime(libpath, gen)
        return cache[(model, m)]

    yield get
    for rt in cache.values():
        rt.close()


def _pairs(hops: set[tuple[int, int, str]], mover: int | None = None) -> set[tuple[int, int]]:
    return {(mv, a) for mv, a, _ in hops if mover is None or mv == mover}


def _rough(seed: int) -> list[int]:
    """Full layers 0-3 with a few vacancies, a 70%-filled layer 4, and
    adatoms in layers 5-6 that each touch at least one atom when placed."""
    rng = random.Random(seed)
    sp = SLAB.slab(3)
    for s in range(SLAB.n):
        z = SLAB.layer[s]
        if (z == 4 and rng.random() < 0.7) or (z in (2, 3) and rng.random() < 0.08):
            sp[s] = SP_NI if z == 4 else SP_VACANT
    for s in range(SLAB.n):
        if SLAB.layer[s] in (5, 6) and rng.random() < 0.15 and SLAB.occupied_1nn(sp, s) >= 1:
            sp[s] = SP_NI
    return sp


def _random_configs(seed: int, n: int) -> list[list[int]]:
    """Half uniform random occupancy over the whole slab (every coordination,
    layer 0 and the top layer included), half rough surfaces."""
    rng = random.Random(seed)
    out = []
    for k in range(n):
        if k % 2:
            out.append(_rough(rng.randrange(1 << 30)))
        else:
            p = rng.uniform(0.15, 0.85)
            out.append([SP_NI if rng.random() < p else SP_VACANT for _ in range(SLAB.n)])
    return out


# ---------------------------------------------------------------------------
# Geometry sanity
# ---------------------------------------------------------------------------


class _CLattice(ctypes.Structure):
    """Prefix mirror of runtime/src/core/lattice.h `Lattice`."""

    _fields_ = [
        ("n_sites", I32),
        ("n_layers", I32),
        ("cell", ctypes.c_float * 3),
        ("nn_dist", ctypes.c_float),
        ("positions", VP),
        ("layer_index", VP),
        ("site_class", VP),
        ("nn1_offsets", VP),
        ("nn1_indices", VP),
        ("nn1_dir_family", VP),
        ("nn2_offsets", VP),
        ("nn2_indices", VP),
        ("nn2_dir_family", VP),
        ("coord_table", VP),
    ]


N_NEIGHBOUR_CODES = 23  # DELTA is in NeighbourCode order (coord_codes.h), after NC_ANCHOR = 0


def test_runtime_coord_table_matches_python_geometry(runtime) -> None:
    """Every expectation below maps (anchor, code) to a mover with SLAB.nbr;
    the runtime's coord_table must agree, stub site (n_sites) included."""
    rt = runtime("all_dirs", 1)
    view = _CLattice.from_address(rt.lat)
    table = (I32 * (SLAB.n * N_NEIGHBOUR_CODES)).from_address(view.coord_table)
    for s in range(SLAB.n):
        assert table[s * N_NEIGHBOUR_CODES] == s
        for idx, code in enumerate(DELTA, start=1):
            want = SLAB.nbr(s, code)
            assert table[s * N_NEIGHBOUR_CODES + idx] == (SLAB.n if want is None else want)


# ---------------------------------------------------------------------------
# Enrolment: constructed configurations
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("model, n_ungated, n_gated", [("ni_example", 4, 0), ("all_dirs", 13, 8)])
def test_adatom_loses_exactly_its_unsupported_hops(runtime, model, n_ungated, n_gated) -> None:
    """A (100) adatom on a flat slab. Ungated, ni_example offers it 4 hops,
    all straight up into sites with no other occupied neighbour (the defect);
    all_dirs offers 13. Gated, exactly the hops into unsupported sites go."""
    sp = SLAB.slab(4)
    a = SLAB.at(2, 2, 5)
    sp[a] = SP_NI
    ungated = {h for h in runtime(model, 0).hops(sp) if h[0] == a}
    gated = {h for h in runtime(model, 1).hops(sp) if h[0] == a}
    assert len(ungated) == n_ungated
    unsupported = {h for h in ungated if SLAB.occupied_1nn(sp, h[1], exclude=a) == 0}
    # The unsupported landing sites are exactly the ones above the adatom.
    assert unsupported == {h for h in ungated if SLAB.layer[h[1]] > SLAB.layer[a]}
    assert {h[2] for h in unsupported} >= MOVES_UP
    assert gated == ungated - unsupported
    assert len(gated) == n_gated


@pytest.mark.parametrize("partner_code", ["NC_NN1_PX", "NC_NN1_UP_PP"])
def test_detached_dimer_keeps_only_hops_touching_its_partner(runtime, partner_code) -> None:
    """A floating dimer, far from the slab. Each atom keeps exactly the hops
    whose landing site touches its partner: the 4 common 1NN of the pair and
    the 2 of its 2NN sites that are 1NN of the partner."""
    sp = SLAB.slab(2)
    a = SLAB.at(2, 2, 7)
    b = SLAB.nbr(a, partner_code)
    assert b is not None
    sp[a] = sp[b] = SP_NI
    ungated = runtime("all_dirs", 0).hops(sp)
    gated = runtime("all_dirs", 1).hops(sp)
    for mover, partner in ((a, b), (b, a)):
        u = _pairs(ungated, mover)
        g = _pairs(gated, mover)
        assert len(u) == 11 + 6  # every vacant 1NN and 2NN site
        assert g == {(mv, an) for mv, an in u if partner in SLAB.nn1[an]}
        assert sum(1 for _, an in g if an in SLAB.nn1[mover]) == 4
        assert sum(1 for _, an in g if an in SLAB.nn2[mover]) == 2


@pytest.mark.parametrize("z", [0, TOP], ids=["bottom_layer", "top_layer"])
def test_boundary_layer_destination_needs_a_present_occupied_neighbour(runtime, z) -> None:
    """Sites in layer 0 and the top layer have 4 absent 1NN, which the runtime
    maps to the stub site (species 255). The gate must not count them: an
    in-layer hop into a boundary site whose only occupied present 1NN is the
    mover is refused, and accepted once one present neighbour is occupied."""
    toward_void = "NC_NN1_DOWN_PP" if z == 0 else "NC_NN1_UP_PP"
    inward = "NC_NN1_UP_PP" if z == 0 else "NC_NN1_DOWN_PP"
    mover = SLAB.at(2, 2, z)
    land = SLAB.nbr(mover, "NC_NN1_PX")
    assert land is not None and SLAB.nbr(land, toward_void) is None
    sp = [SP_VACANT] * SLAB.n
    sp[mover] = SP_NI
    hop = (mover, land)
    assert hop in _pairs(runtime("all_dirs", 0).hops(sp))
    assert hop not in _pairs(runtime("all_dirs", 1).hops(sp))

    other = SLAB.nbr(land, inward)
    assert other is not None and other not in SLAB.nn1[mover]
    sp[other] = SP_NI
    assert hop in _pairs(runtime("all_dirs", 1).hops(sp))


@pytest.mark.parametrize("z", [0, TOP], ids=["bottom_layer", "top_layer"])
def test_supported_boundary_vacancy_takes_every_hop(runtime, z) -> None:
    """A vacancy in a full boundary layer (8 occupied present 1NN) keeps every
    hop into it, 1NN and 2NN, under the gate."""
    sp = [SP_NI if SLAB.layer[s] <= TOP else SP_VACANT for s in range(SLAB.n)]
    v = SLAB.at(3, 3, z)
    sp[v] = SP_VACANT
    into_v = {h for h in runtime("all_dirs", 0).hops(sp) if h[1] == v}
    assert len(into_v) == 8 + 5  # 8 present 1NN, 5 present 2NN (4 diagonal + 1 axial)
    assert {h for h in runtime("all_dirs", 1).hops(sp) if h[1] == v} == into_v


@pytest.mark.parametrize("code2", ["NC_NN2_DIAG_PP", "NC_NN2_PZ"])
def test_2nn_mover_needs_one_other_occupied_neighbour(runtime, code2) -> None:
    """A 2NN hop is not one of its landing site's 1NN, so it needs one other
    occupied 1NN there (>= 1), while a 1NN hop into the same site needs the
    mover plus one (>= 2). Both thresholds are checked at the same anchor."""
    sp = SLAB.slab(2)
    mover = SLAB.at(2, 2, 6)
    land = SLAB.nbr(mover, code2)
    assert land is not None
    sp[mover] = SP_NI
    hop = (mover, land)
    assert hop in _pairs(runtime("all_dirs", 0).hops(sp))
    assert hop not in _pairs(runtime("all_dirs", 1).hops(sp))

    other = next(t for t in SLAB.nn1[land] if t not in SLAB.nn1[mover] and t != mover)
    sp[other] = SP_NI  # the landing site now has exactly one occupied 1NN
    gated = _pairs(runtime("all_dirs", 1).hops(sp))
    assert hop in gated
    # `other` itself, hopping in as a 1NN mover, would be left with no neighbour.
    assert (other, land) in _pairs(runtime("all_dirs", 0).hops(sp))
    assert (other, land) not in gated


def test_gate_does_not_protect_bystanders(runtime) -> None:
    """Characterisation of a limit of the design: the gate constrains only the
    mover. An adatom resting on a single atom B is stranded (0 occupied 1NN)
    when B makes a supported lateral hop, and the gated model allows it."""
    sp = SLAB.slab(3)
    b = SLAB.at(2, 2, 4)
    adatom = SLAB.nbr(b, "NC_NN1_UP_PP")
    land = SLAB.nbr(b, "NC_NN1_MX")
    assert adatom is not None and land is not None and land not in SLAB.nn1[adatom]
    sp[b] = sp[adatom] = SP_NI
    assert SLAB.occupied_1nn(sp, adatom) == 1
    assert (b, land) in _pairs(runtime("all_dirs", 1).hops(sp))
    after = list(sp)
    after[b], after[land] = SP_VACANT, SP_NI
    assert SLAB.occupied_1nn(after, adatom) == 0


# ---------------------------------------------------------------------------
# Enrolment: differential over random configurations
# ---------------------------------------------------------------------------


def test_gated_equals_ungated_filtered_by_precheck_oracle(runtime) -> None:
    """1NN-only model: gated enrolment == ungated enrolment with touchup_a
    skipped at every vacant site the runtime pre-check oracle rejects."""
    gated, ungated = runtime("ni_1nn", 1), runtime("ni_1nn", 0)
    assert all(c in NN1_CODES for c in gated.codes)
    n_kept = n_dropped = 0
    for sp in _random_configs(seed=20261119, n=40):
        g = gated.enrolments(sp)
        filtered = ungated.enrolments(sp, oracle=True)
        assert g == filtered
        n_kept += len(g)
        n_dropped += len(ungated.enrolments(sp)) - len(filtered)
    assert n_kept > 1000 and n_dropped > 50  # both sides exercised


@pytest.mark.parametrize("model", ["ni_example", "all_dirs"])
def test_gated_equals_ungated_filtered_by_threshold(runtime, model) -> None:
    """With 1NN and 2NN hops: gated enrolment == ungated enrolment whose
    anchor has >= 2 (1NN hop) or >= 1 (2NN hop) occupied 1NN, counted in
    Python from the geometry."""
    gated, ungated = runtime(model, 1), runtime(model, 0)
    code_of = dict(zip(ungated.names, ungated.codes))
    dropped = {1: 0, 2: 0}
    kept_2nn = 0
    for sp in _random_configs(seed=7, n=30):
        u = ungated.enrolments(sp)
        want = {(nm, a) for nm, a in u if SLAB.occupied_1nn(sp, a) >= _threshold(code_of[nm])}
        assert gated.enrolments(sp) == want
        for nm, _ in u - want:
            dropped[1 if code_of[nm] in NN1_CODES else 2] += 1
        kept_2nn += sum(1 for nm, _ in want if code_of[nm] in NN2_CODES)
    assert dropped[1] > 0 and kept_2nn > 0
    # ni_example's only 2NN bucket is nv1=3, and an axial-2NN mover beside an
    # anchor with no occupied 1NN has >= 4 vacant 1NN, so there the 2NN gate
    # never removes anything. all_dirs has no vacancy-count gates.
    if model == "all_dirs":
        assert dropped[2] > 0


@pytest.mark.parametrize(
    "model, want",
    [
        # ni_example's down-moving buckets all need nv1 <= 5, which no mover
        # above a surface-region vacancy has, so it has no surface down hops
        # even ungated; its down hops go into subsurface vacancies.
        ("ni_example", {"lateral", "up", "2nn"}),
        ("all_dirs", {"lateral", "up", "down", "2nn"}),
    ],
)
def test_never_fires_guard_rough_surface(runtime, model, want) -> None:
    """On rough surfaces the gated model still enrols every class of hop into
    the surface region (layer >= 4) that the ungated one does: lateral, up
    (incl. onto steps and islands), down and 2NN. Bulk vacancies are left out
    there: with 12 occupied 1NN they would pass even a gate that had killed
    every surface hop."""

    def classes(hops: set[tuple[int, int, str]], min_layer: int) -> set[str]:
        out = set()
        for _, anchor, c in hops:
            if SLAB.layer[anchor] >= min_layer:
                out.add(
                    "lateral" if c in LATERAL
                    else "up" if c in MOVES_UP
                    else "down" if c in MOVES_DOWN
                    else "2nn"
                )  # fmt: skip
        return out

    for seed in (1, 2, 3):
        sp = _rough(seed)
        gated, ungated = runtime(model, 1).hops(sp), runtime(model, 0).hops(sp)
        assert classes(gated, 4) == classes(ungated, 4) == want
        assert classes(gated, 0) == classes(ungated, 0) == {"lateral", "up", "down", "2nn"}


# ---------------------------------------------------------------------------
# Run loop
# ---------------------------------------------------------------------------


class _Loop:
    """KmcContext + ActiveFilter + Rng (+ removal scratch) for one State."""

    def __init__(
        self,
        rt: _Runtime,
        species: list[int],
        seed: int,
        max_steps: int = 0,
        removal_every: int = 0,
    ) -> None:
        self.rt, lib = rt, rt.lib
        self.st = rt.make_state(species)
        self.af = VP()
        assert lib.active_filter_alloc(ctypes.byref(self.af), SLAB.n, 12) == 0
        lib.active_filter_compute_static(self.af, rt.lat)
        self.rng = (ctypes.c_uint64 * 4)()
        lib.rng_seed(self.rng, seed, 0)
        self.queue, self.seen = (I32 * SLAB.n)(), (U8 * SLAB.n)()
        self.ctx = lib.pylatkmc_test_make_kmc_ctx(
            rt.lat,
            self.st,
            rt.as_,
            self.af,
            self.rng,
            T_K,
            max_steps,
            removal_every,
            self.queue,
            self.seen,
        )
        assert self.ctx
        self.species = (U8 * SLAB.n).from_address(_CState.from_address(self.st).species)

    def close(self) -> None:
        self.rt.lib.pylatkmc_test_free_kmc_ctx(self.ctx)
        self.rt.lib.active_filter_free(self.af)
        self.rt.lib.pylatkmc_test_free_state(self.st)


def _run_steps(rt: _Runtime, species: list[int], n_steps: int, seed: int) -> tuple[int, int]:
    """kmc_step_once n_steps times. Returns (steps done, number of hops that
    left their mover with 0 occupied 1NN)."""
    loop = _Loop(rt, species, seed)
    proc, site, dt = I32(), I32(), ctypes.c_double()
    done = unsupported = 0
    try:
        for _ in range(n_steps):
            if rt.lib.kmc_step_once(
                loop.ctx, ctypes.byref(proc), ctypes.byref(site), ctypes.byref(dt)
            ):
                break
            done += 1
            # Every Process here is a hop; the mover now sits at the anchor.
            if SLAB.occupied_1nn(list(loop.species), site.value) == 0:
                unsupported += 1
    finally:
        loop.close()
    return done, unsupported


@pytest.mark.parametrize("model", ["ni_example", "all_dirs"])
def test_gated_run_never_lands_a_mover_unsupported(runtime, model) -> None:
    """5,000 kmc_step_once steps on a rough surface: no executed hop leaves its
    mover with 0 occupied 1NN, and the run is never trapped. The ungated model
    from the same start and seed does land movers unsupported.

    The final state is NOT asserted free of 0-coordinated or detached atoms:
    the gate does not guarantee that (see test_gate_does_not_protect_bystanders),
    and both models strand bystanders on this slab within the run."""
    sp = _rough(1)
    assert _run_steps(runtime(model, 1), sp, 5000, seed=11) == (5000, 0)
    done_u, unsupported_u = _run_steps(runtime(model, 0), sp, 5000, seed=11)
    assert done_u == 5000 and unsupported_u > 0


# ---------------------------------------------------------------------------
# kmc.c: warning for detached removal on an ungated model
# ---------------------------------------------------------------------------


def test_kmc_run_warns_once_for_removal_on_ungated_model(runtime, capfd) -> None:
    """kmc_run prints one stderr warning at its start when
    detached_removal_every > 0 and proclist.h does not define
    PYLATKMC_HOP_MIN_FINAL_COORDINATION; not with removal off, and not on a
    gated model. Removal runs 3 times here; the warning still appears once."""
    for m, every, n_warnings in ((0, 0, 0), (0, 3, 1), (1, 3, 0)):
        rt = runtime("all_dirs", m)
        capfd.readouterr()
        loop = _Loop(rt, SLAB.slab(4), seed=5, max_steps=9, removal_every=every)
        try:
            assert rt.lib.kmc_run(loop.ctx) == 0
            assert _CState.from_address(loop.st).step == 9
        finally:
            loop.close()
        err = capfd.readouterr().err
        assert err.count(WARNING) == n_warnings, (m, every, err)


# ---------------------------------------------------------------------------
# kmc.c: rejected events
# ---------------------------------------------------------------------------


def test_state_mirror_matches_the_c_layout(runtime) -> None:
    """kmc.c learns of a rejection through State.last_apply_rc, which the
    tests below read through this mirror."""
    lib = runtime("unguarded", 0).lib
    assert ctypes.sizeof(_CState) == lib.pylatkmc_test_state_size()
    assert _CState.last_apply_rc.offset == lib.pylatkmc_test_state_last_apply_rc_offset()


@pytest.mark.parametrize(
    "name, z, moved",
    [
        ("hop__nn1_up_pp__ni", TOP, None),
        ("rev__nn1_up_pp__ni", TOP, None),
        ("rev__nn1_up_pp__ni", TOP - 1, None),
        ("hop__nn1_up_pp__ni", TOP - 1, (1, 1, 1)),
        ("hop__nn1_down_pp__ni", TOP, (1, 1, -1)),
    ],
    ids=["stub_dest", "stub_origin", "real_sites", "last_site_dest", "last_site_origin"],
)
def test_rejected_event_leaves_no_trace(runtime, name, z, moved) -> None:
    """The only event with a rate. If its apply is rejected (stub site, or a
    real site with the wrong species) it is removed, the table is then empty
    and the step is a trap: no step, time, displacement or state change. The
    removal lasts one step, so the next step draws and rejects it again. An
    accepted event, up to the last real site (n_sites - 1), still moves.

    vac_idx_of and positions, which have no stub slot, are swapped for copies
    one entry longer with a plausible value there. An out-of-bounds read
    therefore stays in owned memory and shows up as a displacement, instead of
    undefined behaviour or a crash."""
    rt = runtime("unguarded", 0)
    for p, nm in enumerate(rt.names):
        rt.lib.avail_sites_set_rate(rt.as_, p, 1.0 if nm == name else 0.0)
    n = SLAB.n
    anchor = SLAB.at(NX - 1, NY - 1, z)
    species = [SP_NI] * n
    species[anchor] = SP_VACANT
    if name.startswith("rev"):
        # A displacement is only booked when v_dest is a vacancy after the apply.
        species[SLAB.nbr(anchor, "NC_NN1_PX")] = SP_VACANT
    loop = _Loop(rt, species, seed=3)
    st, lat = _CState.from_address(loop.st), _CLattice.from_address(rt.lat)
    real_idx, real_pos = st.vac_idx_of, lat.positions
    # The extra index names slot 0, which is always a live vacancy here.
    idx = (I32 * (n + 1))(*(I32 * n).from_address(real_idx), 0)
    pos = (ctypes.c_float * (3 * n + 3))(*SLAB.positions(), 1.0, 2.0, 3.0)
    proc, site, dt = I32(), I32(), ctypes.c_double()

    def step() -> int:
        return rt.lib.kmc_step_once(
            loop.ctx, ctypes.byref(proc), ctypes.byref(site), ctypes.byref(dt)
        )

    try:
        st.vac_idx_of, lat.positions = ctypes.addressof(idx), ctypes.addressof(pos)
        xyz = (ctypes.c_double * (3 * st.n_vac)).from_address(st.unwrapped_xyz)
        if moved is None:
            for _ in range(2):
                rng_before = list(loop.rng)
                assert step() == -errno.ENODATA
                assert (st.step, st.time_s) == (0, 0.0)
                assert list(loop.species) == species
                assert list(xyz) == [0.0] * len(xyz)
                assert list(loop.rng) != rng_before  # it was enrolled and drawn
        else:
            assert (step(), rt.names[proc.value], site.value) == (0, name, anchor)
            assert list(loop.species) != species
            want = [d * u for d, u in zip(moved, (NN_D / 2, NN_D / 2, LS))]
            assert list(xyz) == pytest.approx(want, abs=1e-5)
    finally:
        st.vac_idx_of, lat.positions = real_idx, real_pos
        loop.close()


@pytest.mark.parametrize("exhausted", [False, True])
def test_maximum_wait_uniform_cannot_freeze_clock(
    runtime: Callable[[str, int], _Runtime], exhausted: bool
) -> None:
    rt = runtime("unguarded", 0)
    for p, name in enumerate(rt.names):
        rt.lib.avail_sites_set_rate(rt.as_, p, float(name == "hop__nn1_down_pp__ni"))
    species = [SP_NI] * SLAB.n
    species[SLAB.at(NX - 1, NY - 1, TOP)] = SP_VACANT
    loop = _Loop(rt, species, seed=3)
    try:
        st = _CState.from_address(loop.st)
        st.step, st.time_s, st.time_lo_s = (1, 2.0**60, 2.0) if exhausted else (1, 2.0, 0.0)
        # One unit ticket consumes no words. rotl(UINT64_MAX, 23) is all ones.
        loop.rng[:] = [0, 0, 0, 2**64 - 1]
        reference = type(loop.rng)(*loop.rng)
        u = rt.lib.rng_next_open(reference)
        assert u == math.nextafter(1.0, 0.0)
        assert -math.log(u) > 0 and st.time_s - math.log(u) == st.time_s
        result = rt.lib.kmc_step_once(loop.ctx, None, None, None)
        assert list(loop.rng) == list(reference)
        if exhausted:
            assert result == -errno.ERANGE
            assert (st.step, st.time_s, st.time_lo_s) == (1, 2.0**60, 2.0)
            assert list(loop.species) == species
        else:
            assert result == 0
            assert (st.step, st.time_s, st.time_lo_s) == (2, 2.0, -math.log(u))
            assert list(loop.species) != species
        assert rt.lib.avail_sites_r_tot(rt.as_) == 1.0
    finally:
        loop.close()


def test_zero_wait_draw_preserves_selection(runtime: Callable[[str, int], _Runtime]) -> None:
    lib = runtime("unguarded", 0).lib
    state = (ctypes.c_uint64 * 4)(0, 0, 1, 0)
    reference = type(state)(*state)
    assert lib.rng_next_double(reference) == lib.rng_next_double(reference) == 0.0
    expected = lib.rng_next_double(reference)
    assert lib.rng_next_u64(state) == 0
    assert 0.0 < lib.rng_next_open(state) == expected < 1.0
    assert list(state) == list(reference)


def test_rejected_event_is_removed_and_the_step_drawn_again(runtime) -> None:
    """Five enrolled events, three of which are rejected (hop up x 2, rev x 1)
    and two accepted (hop down x 2). Over many seeds the step equals this rule,
    worked out here from the same RNG stream: draw (ticket, r2); if the event is
    rejected remove it and draw both again. dt adds -log(r2) / r_tot of every
    draw, each over the rates still in the table, which makes the wait
    Exp(allowed rate) as in the neck veto; the total rate left is the accepted
    draw's. One step is counted."""
    rt = runtime("unguarded", 0)
    assert rt.names == ["hop__nn1_up_pp__ni", "hop__nn1_down_pp__ni", "rev__nn1_up_pp__ni"]
    rates, accepted = (2.0, 0.5, 3.0), 1
    for p, k in enumerate(rates):
        rt.lib.avail_sites_set_rate(rt.as_, p, k)
    anchor = SLAB.at(NX - 1, NY - 1, TOP)
    species = [SP_NI] * SLAB.n
    species[anchor] = species[SLAB.nbr(anchor, "NC_NN1_PX")] = SP_VACANT

    seen = set()
    for seed in range(100):
        rng = (ctypes.c_uint64 * 4)()
        rt.lib.rng_seed(rng, seed, 0)
        counts, n_rejected, want_dt = [2, 2, 1], 0, 0.0
        while True:
            r_tot = sum(k * c for k, c in zip(rates, counts))
            # One ticket unit is 0.5 Hz, including after a rejection.
            total = int(2 * r_tot)
            mask = (1 << (total - 1).bit_length()) - 1
            while (ticket := rt.lib.rng_next_u64(rng) & mask) >= total:
                pass
            want_dt += -math.log(rt.lib.rng_next_open(rng)) / r_tot
            left, pick = ticket / 2, 0
            while left >= rates[pick] * counts[pick]:
                left -= rates[pick] * counts[pick]
                pick += 1
            if pick == accepted:
                break
            counts[pick] -= 1
            n_rejected += 1
        seen.add(n_rejected)

        loop = _Loop(rt, species, seed)
        proc, site, dt = I32(), I32(), ctypes.c_double()
        try:
            rc = rt.lib.kmc_step_once(
                loop.ctx, ctypes.byref(proc), ctypes.byref(site), ctypes.byref(dt)
            )
            st = _CState.from_address(loop.st)
            assert (rc, proc.value, st.step) == (0, accepted, 1), seed
            assert dt.value == st.time_s == pytest.approx(want_dt, rel=1e-12), seed
            assert rt.lib.avail_sites_r_tot(rt.as_) == pytest.approx(r_tot, rel=1e-12), seed
            assert [rt.lib.avail_sites_count(rt.as_, p) for p in range(3)] == counts, seed
            assert list(loop.rng) == list(rng), seed
            assert sum(a != b for a, b in zip(loop.species, species)) == 2, seed
        finally:
            loop.close()
    assert seen == {0, 1, 2, 3}
