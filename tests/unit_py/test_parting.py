"""NiCr scorer, release gates and a small singleton MPI pilot."""

import json
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Any

import pytest

from tools import parting_accept as pa
from tools import parting_run
from tools import strict_parting as strict
from tools.parting_protocol import Record, decode, read, sha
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
def slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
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


def audit_slab(root: Path, name: str, pct: int) -> Path:
    raw = make_slab(root / "raw", "parting_" + name)
    dest = root / "slab.kmcinit"
    patch(raw, dest, cr_pct=pct, record=root / "builder.json")
    return dest


@pytest.fixture(scope="module")
def pilot(tmp_path_factory: pytest.TempPathFactory) -> Path:
    return audit_slab(tmp_path_factory.mktemp("thin"), "thin", 70)


def frame(slab: Slab, step: int, state: bytes | bytearray) -> str:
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


def test_legacy_rule_and_successive_changes(slab: Path, tmp_path: Path) -> None:
    s = Slab.read(slab)
    traj = tmp_path / "stream"
    zero = frame(s, 0, s.species)
    cleared = s.species[: 2 * s.area] + bytes(len(s.species) - 2 * s.area)
    traj.write_text(zero + frame(s, 10, cleared))
    result = strict.score(traj, s, [0, 10], 623, cleanup=10)
    assert result["strict"] == "PARTING_STRICT" and not result["resolved"] and result["passes"]
    assert not strict.score(traj, s, [0, 10], 623, "legacy-resolved", cleanup=10)["passes"]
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
def test_invalid_frame_rejected(slab: Path, tmp_path: Path, old: str, new: str) -> None:
    s = Slab.read(slab)
    valid = frame(s, 0, s.species) + frame(s, 10, s.species)
    assert old in valid
    path = tmp_path / "bad"
    path.write_text(valid.replace(old, new, 1))
    with pytest.raises(ValueError):
        strict.score(path, s, [0, 10], 623)


def test_cut_and_duplicate_frames(slab: Path, tmp_path: Path) -> None:
    s = Slab.read(slab)
    zero = frame(s, 0, s.species)
    last = frame(s, 1, s.species)
    for tail in ("", last[:-1], last + last):
        path = tmp_path / "bad"
        path.write_text(zero + tail)
        with pytest.raises(ValueError):
            strict.score(path, s, [0, 1], 623)


def test_seam_and_sealed_cavity(slab: Path) -> None:
    s = Slab.read(slab)
    state = bytearray(s.species)
    cavity = s.area * 4
    state[cavity] = 0
    assert strict.topology(s, state)[4][3] == 0
    assert cavity + 7 in strict.neighbors(s, cavity)
    for z in range(5, 10):
        state[z * s.area] = 0
    assert strict.topology(s, state)[4][3] == 1


def test_ledger_and_duplicate_keys() -> None:
    pa.balance(100, 65, 10, 20, 7, 2)
    with pytest.raises(ValueError):
        pa.balance(100, 65, 10, 20, 7, 0)
    with pytest.raises(ValueError):
        pa.balance(100, 101, 0, 0, -1, 0)
    with pytest.raises(ValueError):
        decode('{"seed":2,"seed":2}')


@pytest.fixture(scope="module")
def binary(tmp_path_factory: pytest.TempPathFactory) -> Path:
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


def setup_run(
    root: Path, slab: Path, binary: Path, *, frozen: int = 1, xyz: int = 1, log: int = 1
) -> Path:
    run = root / "test"
    run.mkdir()
    shutil.copy(slab, run / "slab.kmcinit")
    shutil.copy(slab.with_name("builder.json"), run / "builder.json")
    ini = run / "input.ini"
    ini.write_text(f"""[run]
max_steps=50
sample_every=1
max_time_s=2
base_seed=20260816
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
        seeds=[303],
        cr_pct=[70],
        targets_s=[1e-20, 2],
        builds={MODEL: dict(binary=str(binary), binary_sha256=sha(binary))},
        runs=[
            dict(
                tag="test",
                model=MODEL,
                base=mode,
                seed=303,
                cr_pct=70,
                base_seed=20260816,
                input_sha256=sha(ini),
                slab_sha256=sha(slab),
                builder_sha256=sha(run / "builder.json"),
            )
        ],
    )
    path = root / "plan.json"
    path.write_text(json.dumps(plan))
    return path


@pytest.mark.parametrize(("frozen", "xyz", "log"), [(1, 1, 1), (0, 1, 0), (1, 0, 1), (0, 0, 0)])
def test_accepted_pilot_and_stale_rejected(
    binary: Path, pilot: Path, tmp_path: Path, frozen: int, xyz: int, log: int
) -> None:
    plan = setup_run(tmp_path, pilot, binary, frozen=frozen, xyz=xyz, log=log)
    result = pa.execute(plan, "test")
    assert result == pa.execute(plan)
    assert pa.aggregate(result)[0]["seeds"] == [303]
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


def test_missing_seed_duplicates_and_wrong_pins(tmp_path: Path, pilot: Path, binary: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    p = read(path)
    with pytest.raises(ValueError, match="missing"):
        pa.plan_runs(dict(p, seeds=[303, 304]))
    with pytest.raises(ValueError, match="duplicate"):
        pa.plan_runs(dict(p, runs=p["runs"] * 2))
    with pytest.raises(ValueError, match="missing"):
        pa.execute(path)
    p["commit"] = "2" * 40
    path.write_text(json.dumps(p))
    with pytest.raises(ValueError, match="wrong build"):
        pa.execute(path, "test")


def test_failed_subprocess_leaves_no_receipt(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path, pilot: Path, binary: Path
) -> None:
    path = setup_run(tmp_path, pilot, binary)

    def fail(*args: Any, **kwargs: Any) -> None:
        assert kwargs["check"]
        raise subprocess.CalledProcessError(1, args)

    monkeypatch.setattr(subprocess, "run", fail)
    with pytest.raises(subprocess.CalledProcessError):
        pa.execute(path, "test")
    assert not (tmp_path / "test/receipt.json").exists()


def test_bad_targets_and_truncated_counter(tmp_path: Path, pilot: Path, binary: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    pa.execute(path, "test")
    rep = tmp_path / "test/replica_0000"
    m, s = read(rep / "manifest.json"), read(rep / "summary.json")
    rows, native = pa.observations(rep, Slab.read(pilot), m, s)
    counts = rep / "event_counts.csv"
    counts.write_text(counts.read_text().splitlines()[0] + "\n")
    with pytest.raises(ValueError):
        pa.check_streams(rep, Slab.read(pilot), m, s, rows, native)
    for change in (rows[:1] + rows[2:], rows[:2] + rows[1:], rows[:-1]):
        (rep / "parting.jsonl").write_text("".join(json.dumps(r) + "\n" for r in change))
        with pytest.raises(ValueError):
            pa.observations(rep, Slab.read(pilot), m, s)


def test_terminal_tie_and_cap(tmp_path: Path, pilot: Path, binary: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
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
        shutil.copy(pilot, dest / "slab.kmcinit")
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


def test_all_site_frozen_mask(tmp_path: Path, binary: Path, slab: Path) -> None:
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


def change_ini(path: Path, old: str, new: str) -> None:
    ini = path.parent / "test/input.ini"
    assert old in ini.read_text()
    ini.write_text(ini.read_text().replace(old, new))
    plan = read(path)
    plan["runs"][0]["input_sha256"] = sha(ini)
    path.write_text(json.dumps(plan))


@pytest.fixture(scope="module")
def completed(tmp_path_factory: pytest.TempPathFactory, pilot: Path, binary: Path) -> Path:
    root = tmp_path_factory.mktemp("completed")
    path = setup_run(root, pilot, binary)
    result = pa.execute(path, "test")["test"]
    assert result["initial_alloy"] == {"Ni": 6, "Cr": 19}
    assert result["first_bottom"]["step"] == 1
    assert result["dissolved_cr"] == 2
    return root


@pytest.fixture(scope="module")
def cleaned(tmp_path_factory: pytest.TempPathFactory, binary: Path) -> Path:
    slab = audit_slab(tmp_path_factory.mktemp("dust"), "dust", 90)
    root = tmp_path_factory.mktemp("cleaned")
    path = setup_run(root, slab, binary)
    change_ini(path, "max_steps=50", "max_steps=150")
    change_ini(path, "prefactor_Hz=0.1", "prefactor_Hz=5\ndetached_removal_every=4")
    plan = read(path)
    plan["cr_pct"] = [90]
    plan["runs"][0]["cr_pct"] = 90
    path.write_text(json.dumps(plan))
    assert pa.execute(path, "test") == pa.execute(path)
    assert read(root / "test/replica_0000/summary.json")["n_detached_removed"] == 4
    return root


@pytest.fixture
def sample(completed: Path, tmp_path: Path) -> Path:
    return shutil.copytree(completed, tmp_path / "probe") / "test/replica_0000"


def read_rows(rep: Path) -> list[Record]:
    return [decode(line) for line in (rep / "parting.jsonl").read_text().splitlines()]


def reseal(rep: Path, rows: list[Record] | None = None) -> Path:
    """Simulate a producer emitting contradictory files with current digests."""
    if rows is not None:
        (rep / "parting.jsonl").write_text("".join(json.dumps(r) + "\n" for r in rows))
    manifest = rep / "manifest.json"
    m = read(manifest)
    for name in m["files"]:
        file = rep / name
        m["files"][name] = dict(sha256=sha(file), bytes=file.stat().st_size)
    manifest.write_text(json.dumps(m))
    run = rep.parent
    path = run.parent / "plan.json"
    (run / "receipt.json").write_text(json.dumps(pa.receipt(run, sha(path))))
    return path


@pytest.mark.parametrize("field", ["composition", "shape", "seed", "raw_sha256", "slab_sha256"])
def test_builder_pin_and_seeded_draw(tmp_path: Path, binary: Path, pilot: Path, field: str) -> None:
    path = setup_run(tmp_path, pilot, binary)
    plan = read(path)
    record = tmp_path / "test/builder.json"
    data = read(record)
    if field == "composition":
        data[field] = "Ni99_Cr1"
        plan["cr_pct"] = [1]
        plan["runs"][0]["cr_pct"] = 1
    elif field == "shape":
        data[field]["nz"] += 1
    else:
        data[field] = 0
    record.write_text(json.dumps(data))
    plan["runs"][0]["builder_sha256"] = sha(record)
    path.write_text(json.dumps(plan))
    with pytest.raises(ValueError, match="builder"):
        pa.execute(path, "test")
    assert not (tmp_path / "test/started.json").exists()


def test_duplicate_physical_compositions(tmp_path: Path, binary: Path, pilot: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    plan = read(path)
    plan["cr_pct"] = [1, 70]
    plan["runs"].append(dict(plan["runs"][0], tag="same", cr_pct=1))
    with pytest.raises(ValueError, match="identical slab"):
        pa.plan_runs(plan)


@pytest.mark.parametrize(
    "setting",
    [
        "detached_removal_every: 2",
        "dissolution_prefactor_Hz=0.1_5",
        "Detached_removal_every=2",
        "detached_removal_every=2junk",
        "frozen_base=0",
        "detached_removal_every=18446744073709551616",
        "detached_removal_every=-1",
        "dissolution_prefactor_Hz=inf",
        "dissolution_prefactor_Hz=1e9999",
        "[Physics]\ndetached_removal_every=1",
        "[physics]\ndetached_removal_every=1",
    ],
)
def test_ini_rejected_before_launch(
    tmp_path: Path, binary: Path, pilot: Path, setting: str
) -> None:
    path = setup_run(tmp_path, pilot, binary)
    old = "dissolution_prefactor_Hz=0.1"
    change_ini(path, old, setting)
    with pytest.raises(ValueError):
        pa.execute(path, "test")
    assert not (tmp_path / "test/started.json").exists()


@pytest.mark.parametrize(
    "field",
    [
        "detached_removal_every",
        "max_dissolution_events",
        "vacancy_capacity",
        "dissolution_prefactor_Hz",
        "effective_prefactor_Hz",
        "stop_rule",
        "schema",
    ],
)
def test_effective_settings_rechecked(sample: Path, field: str) -> None:
    file = sample / "manifest.json"
    m = read(file)
    m[field] = "sample_after_max_time" if field == "stop_rule" else m[field] + 1
    file.write_text(json.dumps(m))
    path = reseal(sample)
    with pytest.raises(ValueError, match=field):
        pa.execute(path)


def strict_cli(rep: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, REPO_ROOT / "tools/strict_parting.py", rep.parent, "--n-alloy", "1"],
        text=True,
        capture_output=True,
    )


def test_strict_rejects_partial_middle_frame(sample: Path) -> None:
    ok = strict_cli(sample)
    assert ok.returncode == 0 and json.loads(ok.stdout)["strict"] == "NO_PARTING"
    path = sample / "trajkmc.xyz"
    lines = path.read_text().splitlines(keepends=True)
    i = 77
    assert int(lines[i]) == 74
    lines[i : i + 76] = ["50\n", *lines[i + 1 : i + 52]]
    path.write_text("".join(lines))
    result = strict_cli(sample)
    assert result.returncode and "inventory loss" in result.stderr


def test_strict_rejects_reappearing_atoms(pilot: Path, tmp_path: Path) -> None:
    slab = Slab.read(pilot)
    mid = bytearray(slab.species)
    mid[52] = 0
    path = tmp_path / "frames"
    path.write_text(
        frame(slab, 0, slab.species) + frame(slab, 1, mid) + frame(slab, 2, slab.species)
    )
    with pytest.raises(ValueError, match="reappeared"):
        strict.score(path, slab, [0, 1, 2], 623)


@pytest.mark.parametrize(
    "field",
    [
        "n_escaped_top_Cr",
        "n_returned_Ni",
        "n_detached_removed_Fe",
        "n_dissolution_Ni",
        "n_detached_removed",
        "n_dissolution_Cr",
    ],
)
def test_unsupported_species_and_channels(sample: Path, field: str) -> None:
    path = sample / "summary.json"
    path.write_text(json.dumps({**read(path), field: 9}))
    plan = reseal(sample)
    with pytest.raises(ValueError):
        pa.execute(plan)


@pytest.mark.parametrize("where", ["species", "total", "aggregate", "nested", "log"])
def test_cleanup_totals_reconciled(tmp_path: Path, cleaned: Path, where: str) -> None:
    run = shutil.copytree(cleaned, tmp_path / "probe") / "test"
    rep = run / "replica_0000"
    if where == "log":
        log = rep / "pykmc.out"
        lines = log.read_text().splitlines()
        lines[-1] = lines[-1].rsplit(" ", 1)[0] + " 99"
        log.write_text("\n".join(lines) + "\n")
    else:
        file = (
            run / "aggregate_summary.json"
            if where in ("aggregate", "nested")
            else rep / "summary.json"
        )
        obj = read(file)
        if where == "nested":
            obj["replicas"][0]["n_detached_removed"] += 1
        else:
            key = {
                "aggregate": "total_detached_removed",
                "total": "n_detached_removed",
                "species": "n_detached_removed_Ni",
            }[where]
            obj[key] += 1
        file.write_text(json.dumps(obj))
    plan = reseal(rep)
    with pytest.raises(ValueError, match="cleanup|aggregate"):
        pa.execute(plan)


@pytest.mark.parametrize("change", ["post", "both"])
def test_bottom_attack_identity_and_channel(sample: Path, change: str) -> None:
    rows = read_rows(sample)
    for row in rows:
        if row["kind"] == "bottom" and change == "post":
            row.update(proc=0, site=0)
        if change == "both" and (
            row["kind"] == "before_bottom" or (row["step"] == 1 and "proc" in row)
        ):
            row["proc"] = 0
    path = reseal(sample, rows)
    with pytest.raises(ValueError, match="identity|channel|bottom event"):
        pa.execute(path)


def test_swapped_dissolution_site(sample: Path) -> None:
    file = sample / "trajkmc.xyz"
    lines = file.read_text().splitlines(keepends=True)
    old = next(line for line in lines[2:77] if line.endswith(" 53\n"))
    index = next(i for i in range(79, 153) if lines[i].endswith(" 54\n"))
    assert old.startswith("Cr ") and lines[index].startswith("Cr ")
    lines[index] = old
    file.write_text("".join(lines))
    path = reseal(sample)
    with pytest.raises(ValueError, match="dissolution site"):
        pa.execute(path)


def test_sparse_dual_output_rejected(tmp_path: Path, binary: Path, pilot: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    change_ini(path, "sample_every=1", "sample_every=3")
    with pytest.raises(ValueError, match="stride 1"):
        pa.execute(path, "test")
    assert not (tmp_path / "test/started.json").exists()


@pytest.mark.parametrize("attack", ["breakup", "transfer"])
def test_sparse_analysis_target_bounds(
    tmp_path: Path, binary: Path, pilot: Path, attack: str
) -> None:
    path = setup_run(tmp_path, pilot, binary, xyz=0)
    change_ini(path, "sample_every=1", "sample_every=3")
    pa.execute(path, "test")
    rep = tmp_path / "test/replica_0000"
    rows = read_rows(rep)
    target = next(r for r in rows if r["target_s"] == 2)
    lower, upper = target["layers"][2:4]
    assert lower[4] == 6
    if attack == "breakup":
        lower[4] = 0
        target["breakup"] = 1
    else:
        for j in (0, 4, 10):
            lower[j] -= 1
            upper[j] += 1
        lower[2] += 1
        upper[2] -= 1
        upper[3] -= 1
    reseal(rep, rows)
    with pytest.raises(ValueError, match="connectivity|transfer"):
        pa.execute(path)


@pytest.mark.parametrize(
    "case", ["duplicate", "negative", "steps", "seed", "rank", "temperature", "status"]
)
def test_strict_rejects_incompatible_summary(sample: Path, case: str) -> None:
    path = sample / "summary.json"
    s = read(path)
    if case == "steps":
        ini = sample.parent / "input.ini"
        ini.write_text(ini.read_text().replace("max_steps=50", "max_steps=1"))
    elif case == "duplicate":
        path.write_text('{"run_rc":-34,' + path.read_text()[1:])
    else:
        bad: dict[str, Record] = {
            "negative": dict(n_returned_Cr=-1, n_escaped_top_Cr=-1),
            "seed": dict(base_seed=12),
            "rank": dict(rank=1),
            "temperature": dict(temperature_K=61),
            "status": dict(run_rc=False),
        }
        path.write_text(json.dumps(dict(s, **bad[case])))
    assert strict_cli(sample).returncode != 0


def test_ordinary_crossing_still_paired_with_cleanup(cleaned: Path, tmp_path: Path) -> None:
    rep = shutil.copytree(cleaned, tmp_path / "probe") / "test/replica_0000"
    rows = read_rows(rep)
    hit = next(row for row in rows if row["kind"] == "hit")
    assert hit["step"] == 21
    rows.remove(next(row for row in rows if row["kind"] == "before_crossing" and row["step"] == 20))
    path = reseal(rep, rows)
    with pytest.raises(ValueError, match="crossing pair"):
        pa.execute(path)


@pytest.mark.parametrize(
    "case", ["dt", "metadata", "aggregate", "boolean", "count", "schema", "clock"]
)
def test_invalid_stream_and_summary_schema(sample: Path, case: str) -> None:
    file = sample / "summary.json"
    obj = read(file)
    if case == "dt":
        log = sample / "pykmc.out"
        text = log.read_text()
        assert "8.843663e-01" in text
        log.write_text(text.replace("8.843663e-01", "9.000000e+05", 1))
    elif case == "aggregate":
        file = sample.parent / "aggregate_summary.json"
        obj = read(file)
        obj.update(n_steps_mean=-10, total_time_s_mean=0)
        del obj["total_time_s_std"]
    elif case == "metadata":
        del obj["observe"]["event_counts"]
        obj["observe"]["n_channels"] = 123
    elif case == "boolean":
        obj["run_rc"] = False
    elif case == "count":
        obj["observe"]["channel_counts"]["hop_cr_ni"] = False
    elif case == "clock":
        obj["observe"]["fixed_clock_written"] = 1
    else:
        del obj["parting_schema"]
    file.write_text(json.dumps(obj))
    path = reseal(sample)
    with pytest.raises(ValueError):
        pa.execute(path)


def test_direct_launcher_rejects_off_and_unsupported_keys(
    tmp_path: Path, pilot: Path, binary: Path
) -> None:
    path = setup_run(tmp_path, pilot, binary)
    tree = source_tree(tmp_path / "src", MODEL, REPO_ROOT / "models" / MODEL)
    off = build(tree, tmp_path / "off", model=MODEL)
    run = tmp_path / "test"
    with pytest.raises(ValueError, match="OBSERVE"):
        parting_run.direct(off, run)
    change_ini(path, "frozen_base=1", "frozen_Base=1")
    with pytest.raises(ValueError, match="INI key"):
        parting_run.direct(binary, run)
    assert not (run / "started.json").exists()
    change_ini(path, "frozen_Base=1", "frozen_base=1")
    parting_run.direct(binary, run)
    assert read(run / "replica_0000/manifest.json")["base"] == "frozen"


@pytest.mark.parametrize("limit", ["1.9", "0"])
def test_limit_before_last_target(tmp_path: Path, binary: Path, pilot: Path, limit: str) -> None:
    path = setup_run(tmp_path, pilot, binary)
    change_ini(path, "max_time_s=2", "max_time_s=" + limit)
    with pytest.raises(ValueError, match="time limit"):
        pa.execute(path, "test")
    assert not (tmp_path / "test/started.json").exists()


def test_summary_temperature_precision(tmp_path: Path, binary: Path, pilot: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    change_ini(path, "temperature_K=60", "temperature_K=60.0001")
    assert pa.execute(path, "test") == pa.execute(path)
    rep = tmp_path / "test/replica_0000"
    assert read(rep / "manifest.json")["temperature_K"] == 60.0001
    assert strict_cli(rep).returncode == 0
    summary = rep / "summary.json"
    summary.write_text(json.dumps(dict(read(summary), temperature_K=60.001)))
    reseal(rep)
    with pytest.raises(ValueError, match="temperature"):
        pa.execute(path)


def test_false_cleanup_transition_rejected(cleaned: Path, tmp_path: Path) -> None:
    rep = shutil.copytree(cleaned, tmp_path / "probe") / "test/replica_0000"
    rows = read_rows(rep)
    hit = next(row for row in rows if row["kind"] == "hit")
    hit.update(kind="cleanup_hit", cleanup_cr=[0] * len(hit["layers"]))
    rows.remove(next(row for row in rows if row["kind"] == "before_crossing"))
    path = reseal(rep, rows)
    with pytest.raises(ValueError, match="cleanup transition"):
        pa.execute(path)


def test_c_comments_and_sample_stop(tmp_path: Path, binary: Path, pilot: Path) -> None:
    path = setup_run(tmp_path, pilot, binary, xyz=0)
    change_ini(path, "sample_every=1", "sample_every=2#stride\nstop_rule=sample_after_max_time")
    change_ini(path, "frozen_base=1", "frozen_base=1;fixed\ndetached_removal_every=4")
    assert pa.execute(path, "test") == pa.execute(path)
    rep = tmp_path / "test/replica_0000"
    assert read(rep / "summary.json")["n_steps"] == 4
    assert read(rep / "manifest.json")["stop_rule"] == "sample_after_max_time"
