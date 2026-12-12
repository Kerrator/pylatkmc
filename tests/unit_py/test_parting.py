"""NiCr scorer, release gates and a small singleton MPI pilot."""

import json
import shutil
import subprocess

import pytest

from tools import parting_accept as pa
from tools import strict_parting as strict
from tools.slab_substrate_patch import CR, NI, Slab, patch

from ._incremental_helpers import (
    REPO_ROOT,
    Kmcinit,
    build,
    make_slab,
    skip_unless_launchable,
    source_tree,
)

MODEL = "nicr_sharedhop_cr_mehl001_m3x120"
PIN = "1" * 40


@pytest.fixture(scope="module")
def slab(tmp_path_factory):
    root = tmp_path_factory.mktemp("slab")
    raw = make_slab(root / "fe", "tier1_8x8x10")
    with pytest.raises(ValueError, match="species"):
        patch(raw, root / "reject")
    image = Kmcinit.read(raw)
    for i, v in enumerate(image.species):
        if v == 2 or i < 128:
            image.species[i] = CR
    image.write(root / "alloy", image.species)
    out = root / "slab.kmcinit"
    assert patch(root / "alloy", out)["patched"] == 128
    assert Slab.read(out).composition() == {"Ni": 139, "Cr": 373}
    return out


def frame(slab, step, state):
    x, y, z = slab.header["cell"]
    lines = [
        f"{sum(bool(s) for s in state)}\n",
        f'Lattice="{x:.6f} 0.0 0.0 0.0 {y:.6f} 0.0 0.0 0.0 {z:.6f}" Properties=species:S:1:pos:R:3:id:I:1 time={step} step={step} Temperature=623.000\n',
    ]
    for i, (sp, pos) in enumerate(zip(state, slab.positions, strict=True)):
        if sp:
            lines.append(
                f"{'Ni' if sp == NI else 'Cr'} " + " ".join(f"{v:.6f}" for v in pos) + f" {i + 1}\n"
            )
    return "".join(lines)


def test_legacy_rule_and_successive_changes(slab, tmp_path):
    s = Slab.read(slab)
    traj = tmp_path / "stream"
    zero = frame(s, 0, s.species)
    cleared = s.species[: 2 * s.area] + bytes(len(s.species) - 2 * s.area)
    traj.write_text(zero + frame(s, 10, cleared))
    result = strict.score(traj, s, [0, 10], 623)
    assert result["strict"] == "PARTING_STRICT" and not result["resolved"] and result["passes"]
    assert not strict.score(traj, s, [0, 10], 623, "legacy-resolved")["passes"]
    assert strict.last_change_fraction([(0, 0), (50, 3), (150, 8), (100000, 8)]) == 0.0015
    assert strict.last_change_fraction([(0, 0), (50, 1), (100, 0)]) == 1
    assert strict.last_change_fraction([(0, 0), (100, 0)]) == 0
    assert strict.verdict(
        {
            "pore_depth": 1,
            "floating_ni": 0,
            "ni_above": 0,
            "ceiling": 0,
            "prev_depth": 1,
            "depth": 5,
        },
        4,
        64,
        8,
    )["reasons"] == ["PORE"]


@pytest.mark.parametrize(
    ("old", "new"),
    [
        ("step=0", "step=1"),
        ("time=0", "time=nan"),
        ("Ni", "Fe"),
        ("Ni", "Cr"),
        ("19.934755", "19.934754"),
        ("0.000000", "0.000001"),
        ("0.000000", "19.934755"),
        ("0.000000", "1.245922"),
        (" 1\n", " 2\n"),
        (" 1\n", " 0\n"),
        (" 1\n", " 833\n"),
        ("Ni 0.000000 2.491844 0.000000 2", "Ni 0.000000 0.000000 0.000000 1"),
        ("step=10", "step=5"),
        ("step=10", "step=0"),
    ],
)
def test_invalid_frame_rejected(slab, tmp_path, old, new):
    s = Slab.read(slab)
    valid = frame(s, 0, s.species) + frame(s, 10, s.species)
    assert old in valid
    path = tmp_path / "bad"
    path.write_text(valid.replace(old, new, 1))
    with pytest.raises(ValueError):
        strict.score(path, s, [0, 10], 623)


def test_cut_and_duplicate_frames(slab, tmp_path):
    s = Slab.read(slab)
    zero = frame(s, 0, s.species)
    last = frame(s, 1, s.species)
    for tail in ("", last[:-1], last + last):
        path = tmp_path / "bad"
        path.write_text(zero + tail)
        with pytest.raises(ValueError):
            strict.score(path, s, [0, 1], 623)


def test_seam_and_sealed_cavity(slab):
    s = Slab.read(slab)
    state = bytearray(s.species)
    cavity = s.area * 4
    state[cavity] = 0
    assert strict.topology(s, state)[4][3] == 0
    assert cavity + 7 in strict.neighbors(s, cavity)
    for z in range(5, 10):
        state[z * s.area] = 0
    assert strict.topology(s, state)[4][3] == 1


def test_ledger_and_duplicate_keys():
    pa.balance(100, 65, 10, 20, 7, 2)
    with pytest.raises(ValueError):
        pa.balance(100, 65, 10, 20, 7, 0)
    with pytest.raises(ValueError):
        pa.balance(100, 101, 0, 0, -1, 0)
    with pytest.raises(ValueError):
        pa.decode('{"seed":2,"seed":2}')


@pytest.fixture(scope="module")
def binary(tmp_path_factory):
    root = tmp_path_factory.mktemp("parting")
    tree = source_tree(root / "src", MODEL, REPO_ROOT / "models" / MODEL)
    exe = build(
        tree,
        root / "build",
        "-DPYLATKMC_OBSERVE=ON",
        "-DPYLATKMC_INCREMENTAL=ON",
        "-DPYLATKMC_REPLAY_ORDER=ON",
        f"-DPYLATKMC_BUILD_HASH={PIN}",
        model=MODEL,
    )
    skip_unless_launchable(exe)
    return exe


def setup_run(root, slab, binary, *, frozen=1, xyz=1, log=1):
    run = root / "test"
    run.mkdir()
    shutil.copy(slab, run / "slab.kmcinit")
    ini = run / "input.ini"
    ini.write_text(f"""[run]
max_steps=50
sample_every=1
max_time_s=2
base_seed=100
write_xyz={xyz}
write_log={log}
[paths]
output_root=.
initconfig_path=slab.kmcinit
[physics]
temperature_K=60
overpotential_phi_eV=4.3
dissolution_prefactor_Hz=0.1
max_dissolution_events=50000
frozen_base={frozen}
[observe]
parting=1
targets_s=1e-20,2
""")
    mode = "frozen" if frozen else "legacy"
    plan = dict(
        commit=PIN,
        models=[MODEL],
        bases=[mode],
        seeds=[301],
        cr_pct=[75],
        targets_s=[1e-20, 2],
        builds={MODEL: dict(binary=str(binary), binary_sha256=pa.sha(binary))},
        runs=[
            dict(
                tag="test",
                model=MODEL,
                base=mode,
                seed=301,
                cr_pct=75,
                base_seed=100,
                input_sha256=pa.sha(ini),
                slab_sha256=pa.sha(slab),
            )
        ],
    )
    path = root / "plan.json"
    path.write_text(json.dumps(plan))
    return path


@pytest.mark.parametrize(("frozen", "xyz", "log"), [(1, 1, 1), (0, 1, 0), (1, 0, 1), (0, 0, 0)])
def test_accepted_pilot_and_stale_rejected(binary, slab, tmp_path, frozen, xyz, log):
    plan = setup_run(tmp_path, slab, binary, frozen=frozen, xyz=xyz, log=log)
    result = pa.execute(plan, "test")
    assert result == pa.execute(plan)
    assert pa.aggregate(result)[0]["seeds"] == [301]
    rep = tmp_path / "test/replica_0000"
    rows = list(map(json.loads, (rep / "parting.jsonl").read_text().splitlines()))
    a, b = [r for r in rows if r["kind"] == "target"]
    assert a["step"] == 0 and b["time_s"] <= 2 < b["next_s"]
    assert b["step"] == rows[-1]["step"] - 1
    assert result["test"]["dissolved_cr"] == rows[-1]["dissolved_cr"] - 1
    assert (rep / "trajkmc.xyz").exists() == bool(xyz)
    assert (rep / "pykmc.out").exists() == bool(log)
    with pytest.raises(ValueError, match="fresh"):
        pa.execute(plan, "test")
    with (rep / "event_counts.csv").open("a") as f:
        f.write("stale\n")
    with pytest.raises(ValueError, match="stale"):
        pa.execute(plan)


def test_missing_seed_duplicates_and_wrong_pins(tmp_path, slab, binary):
    path = setup_run(tmp_path, slab, binary)
    p = pa.read(path)
    with pytest.raises(ValueError, match="missing"):
        pa.plan_runs(dict(p, seeds=[301, 302]))
    with pytest.raises(ValueError, match="duplicate"):
        pa.plan_runs(dict(p, runs=p["runs"] * 2))
    with pytest.raises(ValueError, match="missing"):
        pa.execute(path)
    p["commit"] = "2" * 40
    path.write_text(json.dumps(p))
    with pytest.raises(ValueError, match="wrong build"):
        pa.execute(path, "test")


def test_failed_subprocess_leaves_no_receipt(monkeypatch, tmp_path, slab, binary):
    path = setup_run(tmp_path, slab, binary)

    def fail(*args, **kwargs):
        assert kwargs["check"]
        raise subprocess.CalledProcessError(1, args)

    monkeypatch.setattr(pa.subprocess, "run", fail)
    with pytest.raises(subprocess.CalledProcessError):
        pa.execute(path, "test")
    assert not (tmp_path / "test/receipt.json").exists()


def test_bad_targets_and_truncated_counter(tmp_path, slab, binary):
    path = setup_run(tmp_path, slab, binary)
    pa.execute(path, "test")
    rep = tmp_path / "test/replica_0000"
    m, s = pa.read(rep / "manifest.json"), pa.read(rep / "summary.json")
    rows, native = pa.observations(rep, Slab.read(slab), m, s)
    counts = rep / "event_counts.csv"
    counts.write_text(counts.read_text().splitlines()[0] + "\n")
    with pytest.raises(ValueError):
        pa.check_streams(rep, Slab.read(slab), m, s, rows, native)
    for change in (rows[:1] + rows[2:], rows[:2] + rows[1:], rows[:-1]):
        (rep / "parting.jsonl").write_text("".join(json.dumps(r) + "\n" for r in change))
        with pytest.raises(ValueError):
            pa.observations(rep, Slab.read(slab), m, s)


def test_terminal_tie_and_cap(tmp_path, slab, binary):
    path = setup_run(tmp_path, slab, binary)
    pa.execute(path, "test")
    rep = tmp_path / "test/replica_0000"
    first = next(
        json.loads(line)
        for line in (rep / "parting.jsonl").read_text().splitlines()
        if '"kind":"native"' in line
    )
    for name, target in [("tie", first["time_s"]), ("cap", 2.0)]:
        dest = tmp_path / name
        dest.mkdir()
        ini = tmp_path / "test/input.ini"
        shutil.copy(slab, dest / "slab.kmcinit")
        (dest / "input.ini").write_text(
            ini.read_text().replace("max_steps=50", "max_steps=1").replace("1e-20,2", str(target))
        )
        p = subprocess.run([binary, "input.ini"], cwd=dest)
        assert (p.returncode == 0) == (name == "tie")
        output = dest / "replica_0000/parting.jsonl"
        targets = [
            r for r in map(json.loads, output.read_text().splitlines()) if r["kind"] == "target"
        ]
        if name == "tie":
            assert len(targets) == 1 and targets[0]["step"] == 1 and targets[0]["next_s"] is None
        else:
            assert targets == []


def test_all_site_frozen_mask(tmp_path, binary, slab):
    core = REPO_ROOT / "runtime/src"
    exe = tmp_path / "mask"
    subprocess.run(
        [
            "cc",
            "-std=c11",
            "-DPYLATKMC_OBSERVE",
            "-DPYLATKMC_INCREMENTAL",
            "-DPYLATKMC_REPLAY_ORDER",
            f"-I{core}/core",
            f"-I{core}/io",
            f"-I{REPO_ROOT}/models/{MODEL}/generated",
            REPO_ROOT / "tests/unit_py/_parting_mask.c",
            binary.parent / "libpylatkmc_lib.a",
            "-lm",
            "-o",
            exe,
        ],
        check=True,
    )
    subprocess.run([exe, slab], check=True, cwd=tmp_path)
