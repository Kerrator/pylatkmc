"""The incremental step (PYLATKMC_INCREMENTAL).

* Each step's table and r_tot equal a separate full rebuild of the state the
  step started from, detached removal at K = 1 included. With a 1NN-only
  reach they do not.
* The same on a small synthetic model, for what the fixture models cannot
  show: a READ outside nn1, a SHELL centre outside nn1, Processes that an
  inactive anchor would enrol, and changes that keep vacant-ness.
* The runtime's inverse reach is the template's static reach, inverted:
  anchor + nn1(anchor) + READ codes + nn1 of each SHELL centre.
"""

from __future__ import annotations

import ctypes
import errno
import re
import struct
from pathlib import Path

import pytest

from ._incremental_helpers import (
    B1,
    B1_STRESS_K,
    RUNTIME,
    T_K,
    Kmcinit,
    Sim,
    make_slab,
    runtime_lib,
    write_1nn_only_template,
    write_synthetic_model,
)

ON = "-DPYLATKMC_INCREMENTAL"


def _enum_codes() -> dict[str, int]:
    text = (RUNTIME / "core" / "coord_codes.h").read_text()
    body = text[text.index("typedef enum {") : text.index("} NeighbourCode;")]
    names = re.findall(r"^\s+(NC_\w+)\s*(?:=\s*0)?\s*,", body, re.M)
    return {name: i for i, name in enumerate(names)}


@pytest.fixture(scope="module")
def slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
    return make_slab(tmp_path_factory.mktemp("slab") / "slab.kmcinit")


SYNTHETIC = "synthetic"


@pytest.fixture(scope="module")
def synthetic(tmp_path_factory: pytest.TempPathFactory) -> Path:
    """The synthetic model's proclist.{c,h}, written by the real emitter."""
    out = write_synthetic_model(tmp_path_factory.mktemp("synthetic"))
    return out


@pytest.mark.parametrize("one_nn_only", [False, True], ids=["template", "1NN only"])
@pytest.mark.parametrize("model", [B1, "tier1_nife_w9", SYNTHETIC])
def test_inverse_reach_is_the_template_reach_inverted(
    model: str, one_nn_only: bool, slab: Path, synthetic: Path, tmp_path: Path
) -> None:
    template_dir = None
    if one_nn_only:
        template_dir = write_1nn_only_template(tmp_path / "template").parent
    lib = runtime_lib(
        tmp_path,
        model=model,
        defines=(ON,),
        template_dir=template_dir,
        generated=synthetic if model == SYNTHETIC else None,
    )
    lib.incremental_create.restype = ctypes.c_int
    lib.incremental_create.argtypes = [ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    lib.incremental_free.restype = None
    lib.incremental_free.argtypes = [ctypes.c_void_p]
    lib.incremental_inverse_reach.restype = ctypes.c_int32
    lib.incremental_inverse_reach.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.POINTER(ctypes.c_int32)),
    ]

    header = ((template_dir or tmp_path) / "pt_reach_template.h").read_text()
    codes = _enum_codes()
    listed = {}
    for name in ("READ", "SHELL"):
        inner = re.search(rf"PT_{name}_CODES\[\] = \{{([^}}]*)\}};", header).group(1)
        listed[name] = [codes[c] for c in re.findall(r"NC_\w+", inner)]
    if model == SYNTHETIC and not one_nn_only:
        # The point of that model: both lists leave nn1.
        assert codes["NC_NN2_DIAG_PP"] in listed["READ"]
        assert listed["SHELL"] == [codes["NC_NN2_DIAG_MM"]]

    init = Kmcinit.read(slab)
    with Sim(lib, slab) as sim:
        table, n = lib.inc_test_coord_table(sim.h), sim.n_sites
        expected: list[set[int]] = [set() for _ in range(n)]
        for a in range(n):
            row = {k: [table[a * len(codes) + c] for c in v] for k, v in listed.items()}
            reach = {a, *init.nn1(a), *(t for t in row["READ"] if t < n)}
            for centre in row["SHELL"]:
                if centre < n:
                    reach.update(init.nn1(centre))
            for c in reach:
                expected[c].add(a)

        inc = ctypes.c_void_p()
        assert lib.incremental_create(ctypes.byref(inc), lib.inc_test_lattice(sim.h)) == 0
        anchors = ctypes.POINTER(ctypes.c_int32)()
        for c in range(n):
            m = lib.incremental_inverse_reach(inc, c, ctypes.byref(anchors))
            got = anchors[:m]
            assert len(got) == len(set(got)), f"site {c} lists an anchor twice"
            assert set(got) == expected[c], f"site {c}"
        lib.incremental_free(inc)


@pytest.fixture(scope="module")
def full_lib(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    return runtime_lib(tmp_path_factory.mktemp("full_lib"))


@pytest.fixture(scope="module")
def on_lib(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    return runtime_lib(tmp_path_factory.mktemp("on_lib"), defines=(ON,))


@pytest.fixture(scope="module")
def one_nn_lib(tmp_path_factory: pytest.TempPathFactory) -> ctypes.CDLL:
    """Negative control: K = changed sites + their nn1."""
    out = tmp_path_factory.mktemp("one_nn_lib")
    template_dir = write_1nn_only_template(out / "template").parent
    return runtime_lib(out, defines=(ON,), template_dir=template_dir)


def _first_bad_step(
    lib: ctypes.CDLL, full: ctypes.CDLL, slab: Path, steps: int, removal_every: int
) -> tuple[int | None, int]:
    """(first step whose table or r_tot is not a full rebuild's, atoms removed)."""
    temperature = B1_STRESS_K if removal_every else T_K
    with (
        Sim(lib, slab, removal_every=removal_every, temperature=temperature) as live,
        Sim(full, slab, temperature=temperature) as ref,
    ):
        size = live.n_sites * live.n_procs
        got, want = (ctypes.c_uint8 * size)(), (ctypes.c_uint8 * size)()
        ref_species = ref.species()
        for step in range(1, steps + 1):
            # The step starts from this state, the previous removal included.
            species = live.species()
            assert lib.inc_test_run(live.h, step) == 0
            for s in range(live.n_sites):
                if species[s] != ref_species[s]:
                    assert full.inc_test_set_species(ref.h, s, species[s]) == 0
            ref_species = species
            full.inc_test_full_rebuild(ref.h, want)
            lib.inc_test_table(live.h, got)
            same_rates = lib.inc_test_r_tot(live.h) == full.inc_test_r_tot(ref.h)
            if bytes(got) != bytes(want) or not same_rates:
                return step, lib.inc_test_n_detached_removed(live.h)
        return None, lib.inc_test_n_detached_removed(live.h)


@pytest.mark.parametrize("removal_every", [0, 1], ids=["K0", "K1"])
def test_step_equals_a_full_rebuild(
    on_lib: ctypes.CDLL, full_lib: ctypes.CDLL, slab: Path, removal_every: int
) -> None:
    bad, removed = _first_bad_step(on_lib, full_lib, slab, 1500, removal_every)
    assert bad is None
    assert (removed > 0) == (removal_every > 0)


def test_step_really_is_local(one_nn_lib: ctypes.CDLL, full_lib: ctypes.CDLL, slab: Path) -> None:
    """A too-small K must show: so the step re-touches K, not every active site."""
    bad, _ = _first_bad_step(one_nn_lib, full_lib, slab, 1500, 1)
    assert bad is not None and bad > 1, "the first step is a full build; a later one must differ"


def test_step_equals_a_full_rebuild_outside_nn1_and_when_inactive(
    synthetic: Path, slab: Path, tmp_path: Path
) -> None:
    on = runtime_lib(tmp_path / "on", model=SYNTHETIC, defines=(ON,), generated=synthetic)
    full = runtime_lib(tmp_path / "full", model=SYNTHETIC, generated=synthetic)
    bad, _ = _first_bad_step(on, full, slab, 1500, 0)
    assert bad is None


def test_asymmetric_nn1_list_is_refused(
    on_lib: ctypes.CDLL, slab: Path, tmp_path: Path, capfd: pytest.CaptureFixture
) -> None:
    init = Kmcinit.read(slab)
    (header_len,) = struct.unpack_from("<I", init.raw, 8)
    first_edge = 12 + header_len + 4 + 12 * init.n + 4 * (init.n + 1)
    far = next(s for s in range(init.n) if s and 0 not in init.nn1(s))
    raw = bytearray(init.raw)
    struct.pack_into("<i", raw, first_edge, far)  # site 0 -> far, with no edge back
    path = tmp_path / "asymmetric.kmcinit"
    path.write_bytes(raw)
    with Sim(on_lib, path) as sim:
        assert on_lib.inc_test_step(sim.h) == -errno.EINVAL
        assert on_lib.inc_test_steps(sim.h) == 0
    assert "not listed both ways" in capfd.readouterr().err


@pytest.mark.parametrize(
    ("model", "slab_name", "phi"),
    [(B1, "b1_8x8x10", 1.4), ("tier1_nife_w9", "tier1_8x8x10", 3.3)],
)
def test_replay_order_matches_full_draws(model, slab_name, phi, tmp_path: Path) -> None:
    slab = make_slab(tmp_path / "start.kmcinit", slab_name)
    ref = runtime_lib(tmp_path / "full", model=model)
    ordered = runtime_lib(
        tmp_path / "ordered", model=model, defines=(ON, "-DPYLATKMC_REPLAY_ORDER")
    )

    def draw(sim):
        proc, site, dt = ctypes.c_int32(), ctypes.c_int32(), ctypes.c_double()
        rc = sim.lib.inc_test_draw(sim.h, ctypes.byref(proc), ctypes.byref(site), ctypes.byref(dt))
        return rc, proc.value, site.value, dt.value

    temperature = B1_STRESS_K if model == B1 else T_K
    with (
        Sim(ordered, slab, phi=phi, temperature=temperature) as live,
        Sim(ref, slab, phi=phi, temperature=temperature) as full,
    ):
        for step in range(2000):
            expected = draw(full)
            assert expected[0] == 0, step
            assert draw(live) == expected, step
        assert live.species() == full.species()
