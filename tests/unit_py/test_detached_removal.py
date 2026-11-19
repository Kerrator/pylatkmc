"""End-to-end tests for detached-atom removal (physics.detached_removal_every).

Builds the `ni_dissolution_demo` model with CMake from its committed
generated/ proclist (never regenerates) and runs the binary directly
(singleton MPI), like `test_dissolution_smoke.py`.

Slabs:
  * the demo's vacancy-free 6x6x4 Ni slab (dissolution is the only event);
  * a constructed 8x8 slab, 4 Ni layers + 6 vacant adatom layers (built with
    tools/build_initial_config.py), patched to hold an overhang attached to
    the surface (Fe adatom + a Cr atom bonded only to it), one isolated Ni
    atom and one isolated Ni/Fe/Cr 3-atom cluster (mutual 1NN, no slab
    contact). Sites are picked from the file's real 1NN CSR, two or more
    layers below the top lattice layer.

Covers: option off (key absent vs 0) is byte-identical and shows none of the
new keys/columns; constructed dust is removed after one K=1 step with correct
per-species counts and unchanged time/n_dissolution; removal happens on
multiples of K before that step's frame; a run where nothing detaches has the
same trajectory as option off; the next step's rates are computed from the
post-removal state; the ungated-model warning appears once with removal on and
never with it off.

Skipped if cmake/MPI/scipy is unavailable or the binary cannot be launched.
"""

from __future__ import annotations

import json
import re
import shutil
import struct
import subprocess
import sys
from collections import Counter, deque
from pathlib import Path

import pytest

np = pytest.importorskip("numpy")

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
DEMO_DIR = REPO_ROOT / "models" / "ni_dissolution_demo"
PROCLIST = DEMO_DIR / "generated" / "proclist.c"
VAC_FREE_SLAB = DEMO_DIR / "examples" / "slab_ni_0vac.kmcinit"
BUILD_TOOL = REPO_ROOT / "tools" / "build_initial_config.py"

SP_VACANT, SP_NI, SP_FE, SP_CR = 0, 1, 2, 3
NAME_OF = {SP_NI: "Ni", SP_FE: "Fe", SP_CR: "Cr"}
SP_OF = {v: k for k, v in NAME_OF.items()}
NEW_SUMMARY_KEYS = (
    "n_detached_removed",
    "n_detached_removed_Ni",
    "n_detached_removed_Fe",
    "n_detached_removed_Cr",
)

# kmc.c warns once per run when removal is on and the model has no hop
# landing-site gate; ni_dissolution_demo is ungated.
UNGATED_WARNING = "detached removal on an ungated model evaporates the slab"

# Constructed slab: 8x8, 4 atom layers (0-3) + 6 vacant adatom layers (4-9).
NX = NY = 8
NZ_ATOMS = 4
N_ADATOM = 6
TOP_LAYER = NZ_ATOMS + N_ADATOM - 1


def _have(tool: str) -> bool:
    return shutil.which(tool) is not None


# ---------------------------------------------------------------------------
# .kmcinit / output helpers
# ---------------------------------------------------------------------------


class _Kmcinit:
    """Read-only view of a .kmcinit: species, layer_index, 1NN neighbour sets."""

    def __init__(self, path: Path) -> None:
        raw = path.read_bytes()
        assert raw[:8] == b"KMCICv01"
        (hb,) = struct.unpack_from("<I", raw, 8)
        header = json.loads(raw[12 : 12 + hb].rstrip(b"\0"))
        n, m1, m2 = header["n_sites"], header["nn1_count"], header["nn2_count"]
        off = 12 + hb + 4 + n * 3 * 4  # payload_version, positions
        nn1_off = np.frombuffer(raw, np.int32, n + 1, off)
        off += (n + 1) * 4
        nn1_idx = np.frombuffer(raw, np.int32, m1, off)
        off += m1 * 4 + (n + 1) * 4 + m2 * 4  # nn2 CSR
        self.layer = np.frombuffer(raw, np.int8, n, off).astype(int)
        off += 2 * n  # layer_index, site_class
        self.species_offset = off
        self.species = np.frombuffer(raw, np.uint8, n, off).copy()
        self.raw = raw
        self.n = n
        self.nbrs = [set(nn1_idx[nn1_off[s] : nn1_off[s + 1]].tolist()) for s in range(n)]

    def sites_in_layer(self, k: int) -> list[int]:
        return [s for s in range(self.n) if self.layer[s] == k]

    def write_with_species(self, occupied: dict[int, int], dst: Path) -> Path:
        """Copy of this file with species = `occupied` ({site: code}), Vacant elsewhere."""
        sp = np.zeros(self.n, dtype=np.uint8)
        for s, v in occupied.items():
            sp[s] = v
        off = self.species_offset
        dst.write_bytes(self.raw[:off] + sp.tobytes() + self.raw[off + self.n :])
        return dst

    def attached(self, occupied: dict[int, int]) -> set[int]:
        """Occupied sites 1NN-connected to an occupied bottom-layer site."""
        seen = {s for s in occupied if self.layer[s] == 0}
        q = deque(seen)
        while q:
            s = q.popleft()
            for t in self.nbrs[s]:
                if t in occupied and t not in seen:
                    seen.add(t)
                    q.append(t)
        return seen

    def graph_dist(self, sources: list[int]) -> dict[int, int]:
        d = dict.fromkeys(sources, 0)
        q = deque(sources)
        while q:
            s = q.popleft()
            for t in self.nbrs[s]:
                if t not in d:
                    d[t] = d[s] + 1
                    q.append(t)
        return d


def _frames(xyz: Path) -> list[tuple[str, dict[int, int]]]:
    """[(comment_line, {site: species_code})] per frame (xyz ids are site + 1)."""
    out = []
    lines = xyz.read_text().splitlines()
    i = 0
    while i < len(lines):
        n = int(lines[i])
        occ = {}
        for ln in lines[i + 2 : i + 2 + n]:
            parts = ln.split()
            occ[int(parts[4]) - 1] = SP_OF[parts[0]]
        out.append((lines[i + 1], occ))
        i += n + 2
    return out


def _log(path: Path) -> tuple[str, list[list[str]]]:
    lines = path.read_text().splitlines()
    return lines[0], [ln.split() for ln in lines[1:] if ln.strip()]


def _proc_names() -> list[str]:
    names = []
    in_enum = False
    for line in PROCLIST.read_text().splitlines():
        s = line.strip()
        if s == "enum {":
            in_enum = True
            continue
        if in_enum:
            m = re.match(r"^(P_\w+)", s)
            if s.startswith("}") or not m:
                break
            names.append(m.group(1))
    return names


# ---------------------------------------------------------------------------
# Fixtures
# ---------------------------------------------------------------------------


@pytest.fixture(scope="module")
def demo_binary(tmp_path_factory: pytest.TempPathFactory) -> Path:
    if not _have("cmake"):
        pytest.skip("cmake not on PATH")
    if not PROCLIST.is_file():
        pytest.skip(f"no committed proclist: {PROCLIST}")
    build_dir = tmp_path_factory.mktemp("build_detach")
    cfg = subprocess.run(
        ["cmake", "-B", str(build_dir), "-S", str(REPO_ROOT),
         "-DMODEL=ni_dissolution_demo", "-DREQUIRE_GENERATED=ON"],
        capture_output=True, text=True, check=False,
    )  # fmt: skip
    if cfg.returncode != 0:
        if "MPI" in cfg.stderr:
            pytest.skip(f"MPI not available: {cfg.stderr[:200]}")
        raise AssertionError(f"cmake configure failed:\n{cfg.stdout}\n{cfg.stderr}")
    bld = subprocess.run(
        ["cmake", "--build", str(build_dir), "-j", "4"], capture_output=True, text=True
    )
    assert bld.returncode == 0, f"cmake build failed:\n{bld.stdout}\n{bld.stderr}"
    binary = build_dir / "pylatkmc_ni_dissolution_demo"
    assert binary.is_file()

    # Canary launch: skip (not fail) if the binary cannot run here.
    work = tmp_path_factory.mktemp("canary")
    ini = _write_ini(work, "canary", VAC_FREE_SLAB, steps=1, phi=0.0)
    proc = subprocess.run([str(binary), str(ini)], capture_output=True, text=True)
    if proc.returncode != 0:
        pytest.skip(f"demo binary could not be launched: {proc.stderr[:200]}")
    return binary


@pytest.fixture(scope="module")
def adatom_slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
    pytest.importorskip("scipy")
    out = tmp_path_factory.mktemp("slab") / "slab_adatom.kmcinit"
    res = subprocess.run(
        [sys.executable, str(BUILD_TOOL), "--nx", str(NX), "--ny", str(NY),
         "--nz", str(NZ_ATOMS), "--n-adatom-layers", str(N_ADATOM),
         "--n-vacancies", "0", "-o", str(out)],
        capture_output=True, text=True,
    )  # fmt: skip
    assert res.returncode == 0, res.stderr
    return out


@pytest.fixture(scope="module")
def dust(adatom_slab: Path, tmp_path_factory: pytest.TempPathFactory) -> dict:
    """Adatom slab + attached overhang (A, B) + isolated atom X + cluster P, Q, R."""
    k = _Kmcinit(adatom_slab)
    base = {s: int(v) for s, v in enumerate(k.species) if v != SP_VACANT}
    assert all(k.layer[s] < NZ_ATOMS for s in base)

    a = k.sites_in_layer(4)[NX + 1]  # adatom on the surface
    b = min(t for t in k.nbrs[a] if k.layer[t] == 5)  # sits on A only
    d_oh = k.graph_dist([a, b])
    p = next(s for s in k.sites_in_layer(6) if d_oh[s] >= 4)
    q = min(t for t in k.nbrs[p] if k.layer[t] == 6)
    r = min(t for t in k.nbrs[p] & k.nbrs[q] if k.layer[t] == 7)
    d_all = k.graph_dist([a, b, p, q, r])
    x = next(s for s in k.sites_in_layer(6) if d_all[s] >= 3)

    occ = dict(base)
    occ.update({a: SP_FE, b: SP_CR, p: SP_NI, q: SP_FE, r: SP_CR, x: SP_NI})

    # Construction facts, from the real CSR.
    cluster = {p, q, r}
    assert all(u in k.nbrs[v] for u in cluster for v in cluster if u != v)
    for s in cluster:
        assert {t for t in k.nbrs[s] if t in occ} <= cluster
    assert not any(t in occ for t in k.nbrs[x])
    assert {t for t in k.nbrs[b] if t in occ} == {a}
    assert any(k.layer[t] == NZ_ATOMS - 1 and t in occ for t in k.nbrs[a])
    assert max(k.layer[s] for s in (*cluster, x)) <= TOP_LAYER - 2
    assert k.attached(occ) == set(occ) - cluster - {x}

    path = k.write_with_species(occ, tmp_path_factory.mktemp("dust") / "dust.kmcinit")
    return {
        "path": path,
        "kmcinit": k,
        "occupied": occ,
        "overhang": {a, b},
        "floating": cluster | {x},
    }


# ---------------------------------------------------------------------------
# Run helpers
# ---------------------------------------------------------------------------


def _write_ini(
    work: Path, tag: str, init: Path, steps: int, phi: float, extra: str = "", seed: int = 7
) -> Path:
    ini = work / f"{tag}.ini"
    ini.write_text(
        "[run]\n"
        f"max_steps = {steps}\n"
        "sample_every = 1\n"
        f"base_seed = {seed}\n"
        "[paths]\n"
        f"initconfig_path = {init}\n"
        f"output_root = {work / ('out_' + tag)}\n"
        "[physics]\n"
        "temperature_K = 500.0\n"
        f"overpotential_phi_eV = {phi}\n"
        "max_dissolution_events = 100\n" + extra
    )
    return ini


def _run(
    binary: Path, work: Path, tag: str, init: Path, steps: int, phi: float = 0.0, extra: str = ""
) -> tuple[Path, str]:
    """Run one replica; return (replica_0000 dir, stderr). Asserts a clean exit."""
    ini = _write_ini(work, tag, init, steps, phi, extra)
    proc = subprocess.run([str(binary), str(ini)], capture_output=True, text=True)
    out = work / f"out_{tag}"
    rep = out / "replica_0000"
    assert proc.returncode == 0 and (rep / "summary.json").is_file(), proc.stderr
    summary = json.loads((rep / "summary.json").read_text())
    assert summary["run_rc"] == 0, proc.stderr
    return rep, proc.stderr


def _summary(rep: Path) -> dict:
    return json.loads((rep / "summary.json").read_text())


OUTPUT_FILES = ("trajkmc.xyz", "pykmc.out", "summary.json", "../aggregate_summary.json")


# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------


def test_option_off_absent_and_zero_identical(
    demo_binary: Path, dust: dict, tmp_path: Path
) -> None:
    """Key absent vs `= 0`: every output byte-identical, no new keys/columns."""
    rep_a, err_a = _run(demo_binary, tmp_path, "absent", dust["path"], steps=40, phi=0.5)
    rep_b, err_b = _run(
        demo_binary, tmp_path, "zero", dust["path"], steps=40, phi=0.5,
        extra="detached_removal_every = 0\n",
    )  # fmt: skip
    for name in OUTPUT_FILES:
        a = (rep_a / name).read_bytes()
        assert a == (rep_b / name).read_bytes(), f"{name} differs"
        assert b"detached" not in a and b"n_det" not in a, f"{name} has a new key/column"
    assert "unknown key" not in err_b
    assert UNGATED_WARNING not in err_a and UNGATED_WARNING not in err_b
    header, rows = _log(rep_a / "pykmc.out")
    assert len(header.split()) == 10 and all(len(r) == 9 for r in rows)


def test_constructed_dust_removed_after_one_step(
    demo_binary: Path, dust: dict, tmp_path: Path
) -> None:
    rep_off, _ = _run(demo_binary, tmp_path, "off", dust["path"], steps=1)
    rep_on, err_on = _run(
        demo_binary, tmp_path, "on", dust["path"], steps=1, extra="detached_removal_every = 1\n"
    )
    assert "unknown key" not in err_on
    assert err_on.count(UNGATED_WARNING) == 1

    k = dust["kmcinit"]
    frames_off = _frames(rep_off / "trajkmc.xyz")
    frames_on = _frames(rep_on / "trajkmc.xyz")
    assert len(frames_off) == len(frames_on) == 2  # t=0 and step 1
    assert frames_on[0] == frames_off[0]  # removal never runs before step K

    # Expected removal = what a Python flood fill finds detached in the
    # option-off state after the same first step.
    occ_off = frames_off[1][1]
    detached = set(occ_off) - k.attached(occ_off)
    assert detached == dust["floating"]
    occ_on = frames_on[1][1]
    assert occ_on == {s: v for s, v in occ_off.items() if s not in detached}
    assert dust["overhang"] <= set(occ_on)

    s_off, s_on = _summary(rep_off), _summary(rep_on)
    want = Counter(NAME_OF[occ_off[s]] for s in detached)
    assert want == Counter({"Ni": 2, "Fe": 1, "Cr": 1})
    assert s_on["n_detached_removed"] == 4
    for name in ("Ni", "Fe", "Cr"):
        assert s_on[f"n_detached_removed_{name}"] == want[name]
    assert s_on["n_dissolution"] == s_off["n_dissolution"] == 0
    assert s_on["total_time_s"] == s_off["total_time_s"]
    assert s_on["n_steps"] == s_off["n_steps"] == 1
    assert s_on["n_vac"] == s_off["n_vac"] + 4
    assert not any(key in s_off for key in NEW_SUMMARY_KEYS)

    # Counters equal the atoms actually missing from the trajectory
    # (initial - final - n_dissolution, per species; n_dissolution is 0 here).
    init_c = Counter(NAME_OF[v] for v in frames_on[0][1].values())
    final_c = Counter(NAME_OF[v] for v in frames_on[-1][1].values())
    for name in ("Ni", "Fe", "Cr"):
        assert init_c[name] - final_c[name] == s_on[f"n_detached_removed_{name}"]

    header_off, rows_off = _log(rep_off / "pykmc.out")
    header_on, rows_on = _log(rep_on / "pykmc.out")
    assert header_on == header_off + " n_det_Ni n_det_Fe n_det_Cr"
    # Same event, time and rates; n_vac (col 3) is logged after the removal.
    row_on, row_off = rows_on[0], rows_off[0]
    assert row_on[:3] + row_on[4:9] == row_off[:3] + row_off[4:9]
    assert int(row_on[3]) == int(row_off[3]) + 4
    assert row_on[9:] == ["2", "1", "1"]

    agg = json.loads((rep_on.parent / "aggregate_summary.json").read_text())
    assert agg["total_detached_removed"] == 4
    assert agg["replicas"][0]["n_detached_removed"] == 4
    assert agg["total_dissolution"] == 0


def test_removal_on_multiples_of_k_before_frame(
    demo_binary: Path, dust: dict, tmp_path: Path
) -> None:
    rep, _ = _run(
        demo_binary, tmp_path, "k2", dust["path"], steps=5, extra="detached_removal_every = 2\n"
    )
    frames = _frames(rep / "trajkmc.xyz")
    assert len(frames) == 6  # t=0 + steps 1..5
    floating = dust["floating"]
    assert floating <= set(frames[0][1]) and floating <= set(frames[1][1])
    for _, occ in frames[2:]:
        assert not floating & set(occ)
    _, rows = _log(rep / "pykmc.out")
    assert [r[0] for r in rows] == ["1", "2", "3", "4", "5"]
    det = [tuple(int(c) for c in r[9:]) for r in rows]
    assert det[0] == (0, 0, 0)
    assert det[1] == (2, 1, 1)
    assert det[2] == det[1]  # step 3 is not a multiple of K
    assert all(sum(b) >= sum(a) for a, b in zip(det, det[1:]))


def test_nothing_detached_same_trajectory(demo_binary: Path, tmp_path: Path) -> None:
    """Dissolution-only run with the check after every step, nothing detaches:
    same trajectory as option off (time, step and RNG untouched)."""
    rep_off, _ = _run(demo_binary, tmp_path, "off", VAC_FREE_SLAB, steps=50, phi=0.5)
    rep_on, _ = _run(
        demo_binary, tmp_path, "on", VAC_FREE_SLAB, steps=50, phi=0.5,
        extra="detached_removal_every = 1\n",
    )  # fmt: skip
    s_off, s_on = _summary(rep_off), _summary(rep_on)
    assert s_on["n_detached_removed"] == 0
    assert s_off["n_dissolution"] >= 1  # events did change the slab
    assert (rep_on / "trajkmc.xyz").read_bytes() == (rep_off / "trajkmc.xyz").read_bytes()
    _, rows_off = _log(rep_off / "pykmc.out")
    _, rows_on = _log(rep_on / "pykmc.out")
    assert len(rows_on) == len(rows_off) == 50
    assert [r[:9] for r in rows_on] == rows_off
    assert all(r[9:] == ["0", "0", "0"] for r in rows_on)
    assert {k: v for k, v in s_on.items() if k not in NEW_SUMMARY_KEYS} == s_off


def test_next_step_rates_reflect_removal(
    demo_binary: Path, adatom_slab: Path, tmp_path: Path
) -> None:
    """A floating 5-atom plus-shaped Ni cluster whose centre can hop (nv1 = 8)
    contributes rate. With K = 1 it is removed after step 1, and step 2's k_tot
    equals the k_tot of a fresh run started from the post-removal state."""
    k = _Kmcinit(adatom_slab)
    base = {s: int(v) for s, v in enumerate(k.species) if v != SP_VACANT}
    centre = k.sites_in_layer(6)[3 * NX + 3]
    arms = {t for t in k.nbrs[centre] if k.layer[t] == 6}
    assert len(arms) == 4
    plus = {centre, *arms}
    occ = dict(base)
    occ.update(dict.fromkeys(plus, SP_NI))
    assert k.attached(occ) == set(base)
    init_plus = k.write_with_species(occ, tmp_path / "plus.kmcinit")
    init_clean = k.write_with_species(base, tmp_path / "clean.kmcinit")

    # Non-vacuous: the floating cluster really adds rate.
    rep_clean, _ = _run(demo_binary, tmp_path, "clean", init_clean, steps=1)
    rep_plus, _ = _run(demo_binary, tmp_path, "plus", init_plus, steps=1)
    k_clean = _log(rep_clean / "pykmc.out")[1][0][4]
    k_plus = _log(rep_plus / "pykmc.out")[1][0][4]
    assert float(k_plus) > float(k_clean)

    rep_on, _ = _run(
        demo_binary, tmp_path, "on", init_plus, steps=2, extra="detached_removal_every = 1\n"
    )
    rows_on = _log(rep_on / "pykmc.out")[1]
    assert rows_on[0][4] == k_plus  # step 1 rates still include the cluster
    assert int(rows_on[0][9]) >= 5  # cluster removed after step 1
    # Rebuild the post-removal state from the step-1 frame and start fresh.
    after = _frames(rep_on / "trajkmc.xyz")[1][1]
    assert not plus & set(after)
    init_after = k.write_with_species(after, tmp_path / "after.kmcinit")
    rep_fresh, _ = _run(demo_binary, tmp_path, "fresh", init_after, steps=1)
    assert rows_on[1][4] == _log(rep_fresh / "pykmc.out")[1][0][4]
    assert rows_on[1][4] != k_plus


def test_dissolution_and_removal_account_for_missing_atoms(
    demo_binary: Path, dust: dict, tmp_path: Path
) -> None:
    """With dissolution and removal both active, per species:
    initial atoms - final atoms == dissolved + detached-removed.

    The slab is Fe (hops are Ni-only), so every event is a dissolution at a
    barrierless overpotential; the dust and overhang are as in `dust`. More
    dissolutions than max_dissolution_events (100) succeed, because the option
    sizes the vacancy list to n_sites."""
    k = dust["kmcinit"]
    occ = {s: (SP_FE if k.layer[s] < NZ_ATOMS else v) for s, v in dust["occupied"].items()}
    init = k.write_with_species(occ, tmp_path / "fe_dust.kmcinit")
    steps = 150
    rep, _ = _run(
        demo_binary, tmp_path, "mix", init, steps=steps, phi=2.5,
        extra="detached_removal_every = 7\n",
    )  # fmt: skip
    s = _summary(rep)
    names = _proc_names()
    _, rows = _log(rep / "pykmc.out")
    assert len(rows) == steps
    dissolved: Counter[str] = Counter()
    for r in rows:
        m = re.match(r"P_dissolution__([a-z]+)__", names[int(r[7])])
        if m:
            dissolved[m.group(1).capitalize()] += 1
    assert sum(dissolved.values()) == s["n_dissolution"]
    assert s["n_dissolution"] > 100 and s["n_detached_removed"] >= 4
    frames = _frames(rep / "trajkmc.xyz")
    init_c = Counter(NAME_OF[v] for v in frames[0][1].values())
    final_c = Counter(NAME_OF[v] for v in frames[-1][1].values())
    for name in ("Ni", "Fe", "Cr"):
        missing = init_c[name] - final_c[name]
        assert missing == dissolved[name] + s[f"n_detached_removed_{name}"], name
    assert s["n_detached_removed"] == sum(s[f"n_detached_removed_{n}"] for n in ("Ni", "Fe", "Cr"))
