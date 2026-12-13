"""Surface place-exchange family ([exchange] in the spec; pylatkmc.exchange).

* Rate: k = prefactor_Hz * exp(-Ea_eV / kB T) per (top, below) pair, the same in
  both orientations, independent of coordination; the committed tables carry it.
* Spec: the [exchange] block is opt-in, every value is required, unknown keys and
  bad pairs are rejected; no other in-repo model has one.
* Models: nicr_sharedhop_cr_mehl001_m3x{141,120} are mehl001 plus the 8 exchange
  Processes, nothing else, and match the generator.
* Runtime (ctypes, skipped without cc): enrolment follows the geometry rule
  (exposed top atom, other species in the z - 1 layer at a 1NN down-diagonal),
  a fired swap exchanges the two labels and nothing else, its reverse is then
  enrolled at the same anchor, and the incremental rebuild agrees with a full
  rebuild at every step while exchanges fire (oracle build).
"""

from __future__ import annotations

import ctypes
import math
import os
import random
import re
import shutil
import subprocess
import sys
from array import array
from collections.abc import Iterator
from pathlib import Path

import pytest
from pydantic import ValidationError

from pylatkmc import loader
from pylatkmc.exchange import (
    EXCHANGE_FAMILY_ID,
    EXCHANGE_PARTNER_DIRS,
    exchange_channel,
    exchange_rate_Hz,
    translate_exchange_family,
)
from pylatkmc.rate_expression import KB_EV_PER_K
from pylatkmc.spec import ExchangeSpec

from ._incremental_helpers import Kmcinit, Sim, make_slab, runtime_lib
from .test_hop_gate_runtime import (
    I32,
    LS,
    NN_D,
    NX,
    NY,
    NZ,
    SLAB,
    U8,
    VP,
    _compile,
    _csr,
    _declare,
    _proc_names,
)

REPO = Path(__file__).resolve().parents[2]
TOOL = REPO / "tools" / "gen_mapped_hop_model.py"
PARENT = "nicr_sharedhop_cr_mehl001"
MODELS = {f"{PARENT}_m3x141": 1.41, f"{PARENT}_m3x120": 1.20}
T_K = 623.0
SP_VACANT, SP_NI, SP_CR = 0, 1, 3
SPECIES = {SP_NI: "ni", SP_CR: "cr"}
ENTRY = re.compile(
    r"\[P_(\w+?)\] = \{ \.prefactor_Hz = ([^,]+), \.Ea_eV = ([^,]+), \.is_electrochemical = (\d)"
)


def _spec_path(model: str) -> Path:
    return REPO / "models" / model / f"{model}.kmcspec.toml"


def _ex(**over: object) -> ExchangeSpec:
    base: dict[str, object] = dict(
        enabled=True, species=("Ni", "Cr"), prefactor_Hz=1.0e13, Ea_eV=1.41, min_vacant_nn1=1
    )
    base.update(over)
    return ExchangeSpec(**base)  # type: ignore[arg-type]


# ---------------------------------------------------------------------------
# Rate and Process structure
# ---------------------------------------------------------------------------


@pytest.mark.parametrize(("ea", "lo", "hi"), [(1.41, 30.0, 50.0), (1.20, 1.5e3, 2.5e3)])
def test_rate_is_arrhenius_per_pair(ea: float, lo: float, hi: float) -> None:
    k = exchange_rate_Hz(_ex(Ea_eV=ea), T_K)
    assert k == 1.0e13 * math.exp(-ea / (KB_EV_PER_K * T_K))
    assert lo < k < hi  # ~39 Hz at 1.41 eV, ~2e3 Hz at 1.20 eV (623 K)
    assert exchange_rate_Hz(_ex(Ea_eV=ea, prefactor_Hz=2.0e13), T_K) == pytest.approx(2 * k)


def test_family_is_eight_swaps_with_one_rate() -> None:
    ex = _ex(min_vacant_nn1=2)
    procs = translate_exchange_family(ex, T_K)
    assert len(procs) == 8 == 2 * len(EXCHANGE_PARTNER_DIRS)
    assert {p.family_id for p in procs} == {EXCHANGE_FAMILY_ID}
    assert {(p.prefactor_Hz, p.Ea_eV, p.is_electrochemical) for p in procs} == {
        (1.0e13, 1.41, False)
    }
    seen = set()
    for p in procs:
        anchor, partner = p.conditions
        assert anchor.coord.code == "NC_ANCHOR"
        assert partner.coord.code.startswith("NC_NN1_DOWN_")
        top, below = anchor.species, partner.species
        assert {top, below} == {"Ni", "Cr"}
        # The swap: each site takes the other's label; occupancy unchanged.
        assert [(a.coord, a.before, a.after) for a in p.actions] == [
            (anchor.coord, top, below),
            (partner.coord, below, top),
        ]
        (gate,) = p.shell_conditions
        assert (gate.coord.code, gate.shell, gate.species, gate.op, gate.count) == (
            "NC_ANCHOR",
            "1nn",
            "Vacant",
            "ge",
            2,
        )
        assert p.channel == exchange_channel(below) == f"surface_exchange_{below.lower()}_up"
        seen.add((top, partner.coord.code))
    assert len(seen) == 8  # every (orientation, direction) once
    assert translate_exchange_family(_ex(enabled=False), T_K) == []


# ---------------------------------------------------------------------------
# Spec
# ---------------------------------------------------------------------------


@pytest.mark.parametrize(
    ("over", "match"),
    [
        ({"species": ("Ni", "Ni")}, "two different species"),
        ({"species": ("Vacant", "Ni")}, "Vacant"),
        ({"Ea_eV": -0.1}, "Ea_eV"),
        ({"prefactor_Hz": 0.0}, "prefactor_Hz"),
        ({"min_vacant_nn1": 0}, "min_vacant_nn1"),
        ({"min_vacant_nn1": True}, "min_vacant_nn1"),
        ({"Ea_eV": float("inf")}, "finite"),
        ({"rate_Hz": 1.0}, "rate_Hz"),
    ],
)
def test_exchange_block_validation(over: dict[str, object], match: str) -> None:
    with pytest.raises(ValidationError, match=match):
        _ex(**over)


@pytest.mark.parametrize("key", ["enabled", "species", "prefactor_Hz", "Ea_eV", "min_vacant_nn1"])
def test_every_exchange_value_is_required(key: str, tmp_path: Path) -> None:
    head, sep, block = _spec_path(f"{PARENT}_m3x141").read_text().partition("\n[exchange]\n")
    assert sep
    stripped = re.sub(rf"^{key}\s*=.*\n", "", block, count=1, flags=re.M)
    assert stripped != block
    text = (head + sep + stripped).replace('"data/', f'"{REPO}/models/{PARENT}/data/')
    path = tmp_path / "x.kmcspec.toml"
    path.write_text(text)
    with pytest.raises(ValidationError, match=key):
        loader.load(path)


def test_exchange_species_must_be_spec_species(tmp_path: Path) -> None:
    text = _spec_path(f"{PARENT}_m3x141").read_text().replace('["Ni", "Cr"]   #', '["Ni", "Fe"] #')
    text = text.replace('"data/', f'"{REPO}/models/{PARENT}/data/')
    path = tmp_path / "x.kmcspec.toml"
    path.write_text(text)
    with pytest.raises(ValidationError, match="not spec species"):
        loader.load(path)


def test_only_the_m3_models_enable_exchange() -> None:
    for spec_path in sorted((REPO / "models").glob("*/*.kmcspec.toml")):
        ex = loader.load(spec_path).exchange
        if spec_path.parent.name in MODELS:
            assert ex is not None and ex.enabled
        else:
            assert ex is None, spec_path.parent.name


# ---------------------------------------------------------------------------
# Committed models
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("model", sorted(MODELS))
def test_committed_proclist_matches_generator(model: str, tmp_path: Path) -> None:
    cmd = [sys.executable, str(TOOL), str(_spec_path(model)), "--hop", "hop_cr=Ni,Cr"]
    cmd += ["--dissolver", "Cr", "--out", str(tmp_path)]
    subprocess.run(cmd, check=True, capture_output=True, text=True, cwd=REPO)
    for name in ("proclist.c", "proclist.h"):
        committed = (REPO / "models" / model / "generated" / name).read_bytes()
        assert (tmp_path / name).read_bytes() == committed, f"{model}/{name} is stale"


@pytest.mark.parametrize("model", sorted(MODELS))
def test_model_is_parent_plus_exchange(model: str) -> None:
    spec, parent = loader.load(_spec_path(model)), loader.load(_spec_path(PARENT))
    assert spec.exchange == _ex(Ea_eV=MODELS[model])
    strip = {"name", "exchange", "rate_data", "dissolution"}
    assert spec.model_dump(exclude=strip) == parent.model_dump(exclude=strip)
    # data/ files are byte copies of the parent's; compare everything but the paths
    assert spec.rate_data.model_dump(exclude={"family_table"}) == parent.rate_data.model_dump(
        exclude={"family_table"}
    )
    assert spec.dissolution is not None and parent.dissolution is not None
    assert spec.dissolution.model_dump(exclude={"epsilon_table"}) == (
        parent.dissolution.model_dump(exclude={"epsilon_table"})
    )
    for a, b in (
        (spec.rate_data.family_table, parent.rate_data.family_table),
        (spec.dissolution.epsilon_table, parent.dissolution.epsilon_table),
    ):
        assert a is not None and b is not None and a.read_bytes() == b.read_bytes()

    gen = REPO / "models" / model / "generated"
    rows = ENTRY.findall((gen / "proclist.c").read_text())
    parent_rows = ENTRY.findall((REPO / "models" / PARENT / "generated" / "proclist.c").read_text())
    exch = [r for r in rows if r[0].startswith(f"{EXCHANGE_FAMILY_ID}__")]
    assert [r for r in rows if r not in exch] == parent_rows
    assert len(exch) == 8
    for _, pref, ea, echem in exch:
        assert (float(pref), float(ea), echem) == (1.0e13, MODELS[model], "0")
    header = (gen / "proclist.h").read_text()
    assert '"surface_exchange_cr_up",' in header and '"surface_exchange_ni_up",' in header
    assert "#define PYLATKMC_HOP_MIN_FINAL_COORDINATION 1\n" in header


# ---------------------------------------------------------------------------
# Runtime: geometry, apply, reverse
# ---------------------------------------------------------------------------


class _HopOutcome(ctypes.Structure):
    _fields_ = [("v_origin", ctypes.c_int), ("v_dest", ctypes.c_int)]


_ApplyFn = ctypes.CFUNCTYPE(_HopOutcome, VP, VP, ctypes.c_int)


class _Lib:
    """The committed m3x141 proclist with the real runtime (default build)."""

    def __init__(self, libpath: Path, gen: Path) -> None:
        self.lib = lib = ctypes.CDLL(str(libpath))
        _declare(lib)
        lib.pylatkmc_test_lattice_set_layer_index.argtypes = [VP, ctypes.POINTER(ctypes.c_int8)]
        self.names = _proc_names(gen / "proclist.c")
        self.n_procs = I32.in_dll(lib, "pylatkmc_n_procs").value
        assert self.n_procs == len(self.names)
        self.exchange = {p for p, nm in enumerate(self.names) if nm.startswith("surface_exchange")}
        apply_addr = VP.in_dll(lib, "pylatkmc_apply_table").value
        self.apply = [
            _ApplyFn(VP.from_address(apply_addr + p * ctypes.sizeof(VP)).value)
            for p in range(self.n_procs)
        ]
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
        assert self.lat and lib.lattice_build_coord_table(self.lat) == 0
        self.as_ = VP()
        assert lib.avail_sites_alloc(ctypes.byref(self.as_), self.n_procs, n) == 0

    def state(self, species: list[int]) -> int:
        vac = [s for s, v in enumerate(species) if v == SP_VACANT]
        st = self.lib.pylatkmc_test_make_state(
            SLAB.n, SLAB.n, len(vac), (I32 * max(len(vac), 1))(*vac), (U8 * SLAB.n)(*species)
        )
        assert st
        return st

    def exchanges(self, st: int) -> set[tuple[str, int]]:
        """{(exchange Process name, anchor)} after touchup_a at every site."""
        lib = self.lib
        lib.avail_sites_clear(self.as_)
        for s in range(SLAB.n):
            lib.touchup_a(self.lat, st, self.as_, s)
        return {
            (self.names[p], lib.avail_sites_site_at(self.as_, p, k))
            for p in sorted(self.exchange)
            for k in range(lib.avail_sites_count(self.as_, p))
        }

    def close(self) -> None:
        self.lib.avail_sites_free(self.as_)
        self.lib.pylatkmc_test_free_lattice(self.lat)


@pytest.fixture(scope="module")
def m3(tmp_path_factory: pytest.TempPathFactory) -> Iterator[_Lib]:
    if shutil.which("cc") is None:
        pytest.skip("cc not on PATH")
    gen = REPO / "models" / f"{PARENT}_m3x141" / "generated"
    work = tmp_path_factory.mktemp("m3x141")
    libpath = work / f"libm3x141.{'dylib' if os.uname().sysname == 'Darwin' else 'so'}"
    _compile(gen, libpath)
    lib = _Lib(libpath, gen)
    yield lib
    lib.close()


def _expected(species: list[int], min_vac: int = 1) -> set[tuple[str, int]]:
    """The geometry rule, from SLAB alone: an exposed top atom and a 1NN of the
    other species in the layer below (a NC_NN1_DOWN_* neighbour)."""
    out = set()
    for a, top in enumerate(species):
        if top not in SPECIES:
            continue
        if sum(1 for t in SLAB.nn1[a] if species[t] == SP_VACANT) < min_vac:
            continue
        for d in EXCHANGE_PARTNER_DIRS:
            b = SLAB.nbr(a, d.code)
            if b is None or species[b] not in SPECIES or species[b] == top:
                continue
            assert SLAB.xyz[b][2] == SLAB.xyz[a][2] - 1
            direction = d.code.removeprefix("NC_").lower()
            name = f"surface_exchange__{SPECIES[top]}_top_{SPECIES[species[b]]}_below__{direction}"
            out.add((name, a))
    return out


def _random_alloy(seed: int) -> list[int]:
    """Random occupancy (every layer, the bottom and top included) and species."""
    rng = random.Random(seed)
    p_occ = rng.uniform(0.3, 0.95)
    return [
        (SP_NI if rng.random() < 0.5 else SP_CR) if rng.random() < p_occ else SP_VACANT
        for _ in range(SLAB.n)
    ]


@pytest.mark.parametrize("seed", range(6))
def test_enrolment_follows_the_geometry_rule(m3: _Lib, seed: int) -> None:
    species = _random_alloy(seed)
    st = m3.state(species)
    try:
        got = m3.exchanges(st)
    finally:
        m3.lib.pylatkmc_test_free_state(st)
    want = _expected(species)
    assert want, "configuration enrols no exchange; pick another seed"
    assert got == want


def test_full_layers_and_bottom_layer_never_exchange(m3: _Lib) -> None:
    # Alternating species in layers 0..TOP: every site occupied, so no atom is
    # exposed (the top layer has no up neighbours, which are not vacancies).
    full = [SP_NI if (x // 2 + z) % 2 else SP_CR for x, _, z in SLAB.xyz]
    st = m3.state(full)
    try:
        assert m3.exchanges(st) == set()
    finally:
        m3.lib.pylatkmc_test_free_state(st)
    # Layer 0 only, with a vacancy next to each atom: nothing lies below layer 0.
    bottom = [full[s] if SLAB.layer[s] == 0 and (s % 2) else SP_VACANT for s in range(SLAB.n)]
    st = m3.state(bottom)
    try:
        assert m3.exchanges(st) == set()
    finally:
        m3.lib.pylatkmc_test_free_state(st)


def test_swap_exchanges_labels_and_reverse_is_enrolled(m3: _Lib) -> None:
    species = _random_alloy(3)
    lib = m3.lib
    for name, anchor in sorted(_expected(species))[:12]:
        p = m3.names.index(name)
        code = "NC_" + name.rsplit("__", 1)[1].upper()
        below = SLAB.nbr(anchor, code)
        assert below is not None
        st = m3.state(species)
        try:
            out = m3.apply[p](st, m3.lat, anchor)
            assert (out.v_origin, out.v_dest) == (-1, -1)
            after = list(ctypes.string_at(ctypes.c_void_p.from_address(st).value, SLAB.n))
            want = list(species)
            want[anchor], want[below] = species[below], species[anchor]
            assert after == want  # two labels swapped, occupancy and the rest unchanged
            # The reverse swap of the same pair, at the same anchor, same rate.
            top_new, below_new = SPECIES[want[anchor]], SPECIES[want[below]]
            direction = code.removeprefix("NC_").lower()
            reverse = f"surface_exchange__{top_new}_top_{below_new}_below__{direction}"
            assert (reverse, anchor) in m3.exchanges(st)
        finally:
            lib.pylatkmc_test_free_state(st)


# ---------------------------------------------------------------------------
# Incremental rebuild (oracle at every step)
# ---------------------------------------------------------------------------


def test_incremental_oracle_silent_while_exchanges_fire(tmp_path: Path) -> None:
    model = f"{PARENT}_m3x120"
    gen = REPO / "models" / model / "generated"
    on, oracle = "-DPYLATKMC_INCREMENTAL", "-DPYLATKMC_INCREMENTAL_ORACLE"
    lib = runtime_lib(tmp_path / "lib", model=model, defines=(on, oracle), generated=gen)
    # The committed NiFe test slab with Fe relabelled Cr (species code 3).
    src = make_slab(tmp_path / "nife.kmcinit")
    init = Kmcinit.read(src)
    slab = init.write(
        tmp_path / "nicr.kmcinit", array("B", (SP_CR if v == 2 else v for v in init.species))
    )
    names = _proc_names(gen / "proclist.c")
    exchange = {p for p, nm in enumerate(names) if nm.startswith("surface_exchange")}
    proc, site, dt = ctypes.c_int32(), ctypes.c_int32(), ctypes.c_double()
    fired = 0
    n_steps = 3000
    with Sim(lib, slab, phi=4.30) as sim:
        for _ in range(n_steps):
            assert (
                lib.inc_test_draw(sim.h, ctypes.byref(proc), ctypes.byref(site), ctypes.byref(dt))
                == 0
            )
            fired += proc.value in exchange
        assert lib.inc_test_oracle_checks(sim.h) == n_steps
        assert lib.inc_test_oracle_failures(sim.h) == 0
    assert fired >= 100  # ~600 of 3000 steps on this slab
