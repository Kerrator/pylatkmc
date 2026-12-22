"""NiCr scorer, release gates and a small singleton MPI pilot."""

import errno
import hashlib
import io
import json
import math
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path
from typing import Any

import pytest

from tools import parting_accept as pa
from tools import parting_run
from tools import strict_parting as strict
from tools.kmcfmt import INITCONFIG_MAGIC, write_header
from tools.parting_events import Events, dissolution_ceiling, event_rate, partner
from tools.parting_protocol import (
    Record,
    check_bracket,
    check_next_time,
    check_stop,
    decode,
    read,
    sha,
)
from tools.parting_transport import exchange_cost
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
        Slab.read(raw, backed=False)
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
dissolution_prefactor_Hz=0.07
frozen_base={frozen}
[observe]
parting=1
snapshots={1 - xyz}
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


@pytest.mark.parametrize("requested", [None, 1, 50000])
def test_parting_reserves_all_sites(
    tmp_path: Path, pilot: Path, binary: Path, requested: int | None
) -> None:
    path = setup_run(tmp_path, pilot, binary, xyz=0, log=0)
    if requested is not None:
        change_ini(path, "[physics]", f"[physics]\nmax_dissolution_events={requested}")
    result = pa.execute(path, "test")
    assert pa.execute(path) == result
    settings = result["test"]["settings"]
    assert settings["max_dissolution_events"] == (requested or 0)
    assert settings["vacancy_capacity"] == len(Slab.read(pilot).positions)


def test_trapped_pilot_fails_closed(
    tmp_path: Path, pilot: Path, binary: Path, capfd: pytest.CaptureFixture[str]
) -> None:
    path = setup_run(tmp_path, pilot, binary, xyz=0, log=0)
    change_ini(path, "temperature_K=60", "temperature_K=1")
    change_ini(path, "overpotential_phi_eV=4.3", "overpotential_phi_eV=0")
    with pytest.raises(subprocess.CalledProcessError) as failure:
        pa.execute(path, "test")
    assert failure.value.returncode == 1
    assert "stop before target" in failure.value.stderr
    assert "kmc_run: trapped at step 0" in failure.value.stderr
    assert failure.value.stderr in capfd.readouterr().err
    run = tmp_path / "test"
    assert read(run / "inputs/replica_0000/summary.json")["run_rc"] == -errno.ENODATA
    assert not (run / "receipt.json").exists()
    with pytest.raises(ValueError, match="missing or unexpected run receipts"):
        pa.execute(path)


def test_groups_distinguish_equal_volume_slabs(completed: Path) -> None:
    run = pa.execute(completed / "plan.json")["test"]
    assert run["shape"] == parting_run.slab_shape(Slab.read(completed / "test/slab.kmcinit"))
    runs = {
        str(seed): dict(run, shape=shape, n_sites=math.prod(shape), seed=seed)
        for seed, shape in enumerate(([5, 6, 9], [6, 5, 9], [5, 6, 9], [5, 6, 10]))
    }
    assert [(g["shape"], g["n_sites"], g["seeds"]) for g in pa.aggregate(runs)] == [
        ([5, 6, 9], 270, [0, 2]),
        ([5, 6, 10], 300, [3]),
        ([6, 5, 9], 270, [1]),
    ]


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
            *([] if sys.platform == "darwin" else ["-lcrypto"]),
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
    change_ini(path, "snapshots=0", "snapshots=1")
    change_ini(path, "max_steps=50", "max_steps=150")
    change_ini(path, "prefactor_Hz=0.07", "prefactor_Hz=5\ndetached_removal_every=4")
    plan = read(path)
    plan["cr_pct"] = [90]
    plan["runs"][0]["cr_pct"] = 90
    path.write_text(json.dumps(plan))
    assert pa.execute(path, "test") == pa.execute(path)
    assert read(root / "test/replica_0000/summary.json")["n_detached_removed"] == 6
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
    old = "dissolution_prefactor_Hz=0.07"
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
    old = next(line for line in lines[2:77] if line.endswith(" 52\n"))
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
        lines = log.read_text().splitlines()
        fields = lines[1].split()
        fields[2] = "9.000000e+05"
        lines[1] = " ".join(fields)
        log.write_text("\n".join(lines) + "\n")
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
    pre = next(row for row in rows if row["kind"] == "before_crossing")
    hit.update(
        kind="cleanup_hit",
        cleanup_cr=[0] * len(hit["layers"]),
        before_snapshot=pre["snapshot"],
        before_time_s=pre["time_s"],
        before_time_lo_s=pre["time_lo_s"],
    )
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


@pytest.fixture(scope="module")
def sparse(tmp_path_factory: pytest.TempPathFactory, pilot: Path, binary: Path) -> Path:
    root = tmp_path_factory.mktemp("sparse")
    path = setup_run(root, pilot, binary, xyz=0, log=0)
    change_ini(path, "sample_every=1", "sample_every=3")
    accepted = pa.execute(path, "test")
    assert accepted == pa.execute(path)
    assert accepted["test"]["settings"]["snapshots"] == 1
    return root


@pytest.fixture
def packed(sparse: Path, tmp_path: Path) -> Path:
    return shutil.copytree(sparse, tmp_path / "sparse-probe") / "test/replica_0000"


@pytest.fixture(scope="module")
def stride_eight(tmp_path_factory: pytest.TempPathFactory, binary: Path) -> Path:
    slab = audit_slab(tmp_path_factory.mktemp("alloy"), "dust", 90)
    root = tmp_path_factory.mktemp("stride-eight")
    path = setup_run(root, slab, binary, xyz=0, log=0)
    change_ini(path, "max_steps=50", "max_steps=200000")
    change_ini(path, "sample_every=1", "sample_every=8")
    change_ini(path, "temperature_K=60", "temperature_K=500")
    change_ini(path, "prefactor_Hz=0.07", "prefactor_Hz=0")
    change_ini(path, "base_seed=20260816", "base_seed=2026121201")
    change_ini(path, "targets_s=1e-20,2", "targets_s=0.0005,0.025,0.1,0.5,1,1.5,2")
    plan = read(path)
    plan["targets_s"] = [0.0005, 0.025, 0.1, 0.5, 1, 1.5, 2]
    plan["cr_pct"] = [90]
    plan["runs"][0].update(cr_pct=90, base_seed=2026121201)
    path.write_text(json.dumps(plan))
    assert pa.execute(path, "test") == pa.execute(path)
    return root


@pytest.mark.parametrize(
    ("step", "original", "claimed"),
    [
        (80, [3, 4], [5, 7]),
        (80, [3, 4], [6, 6]),
        (368, [2, 2, 2], [3, 3, 3]),
        (32, [4, 5, 5], [5, 7, 8]),
        (368, [2, 2, 2], [2, 2, 5]),
        (16, [4, 5], [3, 3]),
    ],
    ids=["L1", "L2", "L3", "L4", "L5", "L6"],
)
def test_sparse_loss_budget(
    stride_eight: Path, tmp_path: Path, step: int, original: list[int], claimed: list[int]
) -> None:
    assert exchange_cost(5, 5, [81], [133], [0] * 9, unit_cost=True) == 3
    rep = shutil.copytree(stride_eight, tmp_path / "probe") / "test/replica_0000"
    rows = read_rows(rep)
    for row in rows:
        if row["step"] >= step:
            for plane, layer in enumerate(row["layers"]):
                for column in (7, 11):
                    layer[column] += claimed.count(plane) - original.count(plane)
    path = reseal(rep, rows)
    with pytest.raises(ValueError, match="impossible|exceeds species moves"):
        pa.execute(path)


def test_checkpoint_index(packed: Path, cleaned: Path, sample: Path) -> None:
    assert not (sample / "snapshots.bin").exists()
    assert not (packed / "trajkmc.xyz").exists() and not (packed / "pykmc.out").exists()
    for rep, n in ((packed, 150), (cleaned / "test/replica_0000", 225)):
        rows = read_rows(rep)
        kinds = {r["kind"] for r in rows}
        assert {"zero", "before_bottom", "bottom", "target", "native", "stop"} <= kinds
        if n == 225:
            assert {"before_crossing", "hit"} <= kinds
        data = (rep / "snapshots.bin").read_bytes()
        size = (n + 3) // 4
        assert len(data) == size * len(rows)
        for i, row in enumerate(rows):
            piece = data[i * size : (i + 1) * size]
            assert row["snapshot"] == dict(
                offset=i * size, sha256=hashlib.sha256(piece).hexdigest()
            )
        assert read(rep / "manifest.json")["files"]["snapshots.bin"]["bytes"] == len(data)


@pytest.mark.parametrize(
    "case", ["reserved", "padding", "offset", "short", "extra", "digest", "swap"]
)
def test_corrupt_occupancy(packed: Path, case: str) -> None:
    file = packed / "snapshots.bin"
    data = bytearray(file.read_bytes())
    rows = read_rows(packed)
    index = next(r for r in rows if r["target_s"] == 2)["snapshot"]
    i = index["offset"]
    if case == "reserved":
        data[i] |= 3
    elif case == "padding":
        data[i + 37] |= 128
    elif case == "offset":
        index["offset"] = 0
    elif case == "short":
        data.pop()
    elif case == "extra":
        data.append(0)
    elif case == "digest":
        data[i] = 0
    else:
        # Exchange a Ni and Cr in the target plane. The interval contains
        # just one dissolution, even though the layer totals still agree.
        def code(site: int) -> int:
            return int(data[i + site // 4] >> (2 * (site % 4)) & 3)

        sites = [next(j for j in range(50, 75) if code(j) == sp) for sp in (1, 2)]
        for site in sites:
            data[i + site // 4] ^= 3 << (2 * (site % 4))
    if case != "digest":
        index["sha256"] = hashlib.sha256(data[i : i + 38]).hexdigest()
    file.write_bytes(data)
    path = reseal(packed, rows)
    with pytest.raises(ValueError, match="snapshot"):
        pa.execute(path)


def test_snapshot_dependencies(tmp_path: Path, pilot: Path, binary: Path) -> None:
    plan = setup_run(tmp_path, pilot, binary, xyz=0)
    change_ini(plan, "snapshots=1", "snapshots=0")
    with pytest.raises(ValueError, match="analysis requires snapshots"):
        pa.execute(plan, "test")
    change_ini(plan, "parting=1\nsnapshots=0\ntargets_s=1e-20,2", "parting=0\nsnapshots=1")
    with pytest.raises(ValueError, match="snapshots require"):
        pa.execute(plan, "test")
    assert subprocess.run([binary, "input.ini"], cwd=tmp_path / "test").returncode > 0


@pytest.mark.parametrize(
    "case", ["self", "order", "direction", "class", "offset1", "index1", "offset2", "index2"]
)
def test_canonical_slab_graph(tmp_path: Path, pilot: Path, binary: Path, case: str) -> None:
    slab = Slab.read(pilot)
    data = bytearray(slab.raw)
    n = len(slab.species)
    first = 16 + struct.unpack_from("<I", data, 8)[0] + 12 * n
    off = first + (4 * (n + 1 + slab.header["nn1_count"]) if case.endswith("2") else 0)
    idx = off + 4 * (n + 1)
    if case == "self":
        for site, other in ((52, 76), (76, 52)):
            start = struct.unpack_from("<i", data, off + 4 * site)[0]
            j = start + slab.adjacency[site].index(other)
            struct.pack_into("<i", data, idx + 4 * j, site)
    elif case == "order":
        data[idx : idx + 8] = data[idx + 4 : idx + 8] + data[idx : idx + 4]
    elif case == "direction":
        data[-1] ^= 1
    elif case == "class":
        data[slab.offset - 1] ^= 1
    elif case.startswith("offset"):
        struct.pack_into("<i", data, off + 4, -1)
    else:
        struct.pack_into("<i", data, idx, n)
    plan = setup_run(tmp_path, pilot, binary)
    run = tmp_path / "test"
    file = run / "slab.kmcinit"
    file.write_bytes(data)
    obj = read(plan)
    obj["runs"][0]["slab_sha256"] = sha(file)
    plan.write_text(json.dumps(obj))
    with pytest.raises(ValueError, match="graph|direction|class|CSR"):
        pa.execute(plan, "test")
    assert not (run / "started.json").exists()
    if case.startswith(("offset", "index")):
        assert subprocess.run([binary, "input.ini"], cwd=run).returncode > 0


@pytest.mark.parametrize("case", ["duplicate", "cell", "seed", "vacuum", "length"])
def test_builder_header_exact(pilot: Path, tmp_path: Path, case: str) -> None:
    slab = Slab.read(pilot)
    data = slab.raw
    length = struct.unpack_from("<I", data, 8)[0]
    if case == "duplicate":
        data = data[:8] + struct.pack("<I", length + 12) + data[12:13] + b'"seed":303, ' + data[13:]
    elif case == "length":
        data += b"\0"
    else:
        h = slab.header
        if case == "cell":
            h["cell"].append(1.0)
        elif case == "seed":
            h["seed"] = 303.0
        else:
            h["vacuum_A"] = 0
        fp = io.BytesIO()
        write_header(fp, INITCONFIG_MAGIC, h)
        data = fp.getvalue() + data[12 + length :]
    bad = tmp_path / "bad"
    bad.write_bytes(data)
    with pytest.raises(ValueError, match="header|length"):
        Slab.read(bad)


@pytest.mark.parametrize("where", ["plan", "build", "run"])
def test_closed_pilot_schema(sample: Path, where: str) -> None:
    plan = read(sample.parent.parent / "plan.json")
    obj = {"plan": plan, "build": plan["builds"][MODEL], "run": plan["runs"][0]}[where]
    obj.update(temperature_K=623, phi_eV=-8, write_xyz=0)
    with pytest.raises(ValueError, match="unknown"):
        pa.plan_runs(plan)


def test_unmatched_pair(tmp_path: Path, pilot: Path, binary: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    other = shutil.copytree(tmp_path / "test", tmp_path / "mobile")
    ini = other / "input.ini"
    ini.write_text(
        ini.read_text().replace("frozen_base=1", "frozen_base=0").replace("Hz=0.07", "Hz=0.2")
    )
    plan = read(path)
    plan["bases"].append("legacy")
    plan["runs"].append(dict(plan["runs"][0], base="legacy", tag="mobile", input_sha256=sha(ini)))
    path.write_text(json.dumps(plan))
    with pytest.raises(ValueError, match="effective settings"):
        pa.execute(path, "test")
    assert not (tmp_path / "test/started.json").exists()


@pytest.mark.parametrize(
    ("key", "addition"),
    [
        ("[run]", "summary_every=7"),
        ("[paths]", "ratetable_path=absent.csv"),
        ("[observe]", "event_counts=0"),
        ("targets_s=1e-20,2", "[validation]\nrng_replay_path=absent"),
    ],
)
def test_inert_launch_settings(
    tmp_path: Path, pilot: Path, binary: Path, key: str, addition: str
) -> None:
    path = setup_run(tmp_path, pilot, binary)
    change_ini(path, key, key + "\n" + addition)
    with pytest.raises(ValueError, match="inert|conflicting"):
        pa.execute(path, "test")
    assert not (tmp_path / "test/started.json").exists()


@pytest.mark.parametrize(
    ("key", "value"),
    [
        ("commit", "2" * 40),
        ("model", "wrong"),
        ("PYLATKMC_INCREMENTAL", "OFF"),
        ("PYLATKMC_REPLAY_ORDER", "OFF"),
    ],
)
def test_false_direct_build(
    tmp_path: Path, pilot: Path, binary: Path, key: str, value: str
) -> None:
    setup_run(tmp_path, pilot, binary)
    exe = Path(shutil.copy(binary, tmp_path))
    bm = binary.parent / "BUILD-MANIFEST.txt"
    (tmp_path / bm.name).write_text(
        "\n".join(
            f"{key}: {value}" if line.startswith(key + ": ") else line
            for line in bm.read_text().splitlines()
        )
    )
    with pytest.raises(ValueError, match="identity|OBSERVE"):
        parting_run.direct(exe, tmp_path / "test")
    assert not (tmp_path / "test/started.json").exists()


def test_strict_inventory_preserving_teleport(sample: Path) -> None:
    path = sample / "trajkmc.xyz"
    lines = path.read_text().splitlines(keepends=True)
    positions = Slab.read(sample.parent / "slab.kmcinit").positions
    indices = [i for i in range(79, 153) if lines[i].startswith("Cr ")]
    for site, i in enumerate(indices[:4], 75):
        lines[i] = "Cr " + " ".join(f"{v:.6f}" for v in positions[site]) + f" {site + 1}\n"
    path.write_text("".join(lines))
    result = strict_cli(sample)
    assert result.returncode and "too many changed sites" in result.stderr


def test_strict_distance_and_move(pilot: Path) -> None:
    slab = Slab.read(pilot)
    for dest, steps, error in [(125, 2, "traffic"), (87, 1, "single-step")]:
        pre = bytearray(slab.species)
        post = pre.copy()
        post[50], post[dest] = 0, pre[50]
        with pytest.raises(ValueError, match=error):
            strict.motion(slab, pre, post, steps, False)


@pytest.mark.parametrize(
    ("old", "new", "error"),
    [
        ("write_xyz=1", "write_xyz=0", "XYZ disabled"),
        ("phi_eV=4.3", "phi_eV=0", "manifest"),
        ("max_time_s=2", "max_time_s=0.01", "earlier eligible stop"),
    ],
)
def test_strict_manifest_and_earlier_stop(sample: Path, old: str, new: str, error: str) -> None:
    ini = sample.parent / "input.ini"
    ini.write_text(ini.read_text().replace(old, new))
    result = strict_cli(sample)
    assert result.returncode and error in result.stderr


@pytest.mark.parametrize("name", ["slab_sha256", "input_sha256", "summary.json", "trajkmc.xyz"])
def test_strict_hash_and_history(sample: Path, name: str) -> None:
    path = sample / "manifest.json"
    obj = read(path)
    if name in obj:
        obj[name] = "0" * 64
    else:
        obj["files"][name]["sha256"] = "0" * 64
    path.write_text(json.dumps(obj))
    assert strict_cli(sample).returncode
    path.rename(sample / "unbound.json")
    assert json.loads(strict_cli(sample).stdout)["provenance"] == "unpinned-historical"


@pytest.mark.parametrize("mode", ["dual", "sparse"])
def test_ineligible_attack(sample: Path, packed: Path, mode: str) -> None:
    rep = sample if mode == "dual" else packed
    rows = read_rows(rep)
    for row in rows:
        if row.get("proc") == 302 and row["step"] <= 1:
            row["proc"] = 264
    if mode == "dual":
        log = rep / "pykmc.out"
        lines = log.read_text().splitlines()
        events = Events(Slab.read(rep.parent / "slab.kmcinit"), read(rep / "manifest.json"), 326)
        fields = lines[1].split()
        fields[5:8] = [f"{events.rates[264]:.6e}", f"{events.energies[264]:.4f}", "264"]
        lines[1] = " ".join(fields)
        log.write_text("\n".join(lines) + "\n")
    path = reseal(rep, rows)
    with pytest.raises(ValueError, match="ineligible process"):
        pa.execute(path)


@pytest.mark.parametrize(
    ("field", "value"), [(5, "1.200000e+00"), (6, "-700.0000"), (4, "2.000000e+00")]
)
def test_log_rate_recomputed(sample: Path, field: int, value: str) -> None:
    log = sample / "pykmc.out"
    lines = log.read_text().splitlines()
    fields = lines[1].split()
    fields[field] = value
    lines[1] = " ".join(fields)
    log.write_text("\n".join(lines) + "\n")
    path = reseal(sample)
    with pytest.raises(ValueError, match="rate"):
        pa.execute(path)


def test_unsaturated_dual_rates(tmp_path: Path, pilot: Path, binary: Path) -> None:
    path = setup_run(tmp_path, pilot, binary)
    change_ini(path, "overpotential_phi_eV=4.3", "overpotential_phi_eV=3.6")
    change_ini(path, "snapshots=0", "snapshots=1")
    assert pa.execute(path, "test") == pa.execute(path)
    log = tmp_path / "test/replica_0000/pykmc.out"
    fields = log.read_text().splitlines()[1].split()
    assert 0 < float(fields[5]) < 0.1 and float(fields[6]) > 3.6


def test_tafel_rates_use_generated_ceiling() -> None:
    header = """#define PYLATKMC_DISSOLUTION_CEILING_HZ 100
static inline double rateconst_eval(RateConst rc, double T_K, double phi_eV) {
    return (k < PYLATKMC_DISSOLUTION_CEILING_HZ) ? k : PYLATKMC_DISSOLUTION_CEILING_HZ;
}
"""
    ceiling = dissolution_ceiling(header)
    assert event_rate(10, -0.5, 0.5, None) == 10
    assert event_rate(10, -0.5, 0.5, ceiling) == 10 * math.e
    assert event_rate(10, 0.5, 0.5, ceiling) == pytest.approx(10 / math.e)
    assert event_rate(10, -500, 0.5, ceiling) == 100
    with pytest.raises(ValueError, match="inconsistent rate ceiling"):
        dissolution_ceiling(header.split("\n", 1)[1])


@pytest.mark.parametrize("model", pa.MODELS)
def test_generated_event_families(model: str, sample: Path) -> None:
    slab = Slab.read(sample.parent / "slab.kmcinit")
    manifest = dict(read(sample / "manifest.json"), model=model)
    channels = pa.process_channels(model, pa.MODELS[model])
    events = Events(slab, manifest, len(channels))
    assert events.channels == channels
    assert events.exchange == ("surface_exchange_cr_up" in channels)
    with pytest.raises(ValueError, match="bad generated rate table"):
        Events(slab, manifest, len(channels) + 1)


def test_exchange_and_landing_gates(sample: Path) -> None:
    slab = Slab.read(sample.parent / "slab.kmcinit")
    m = dict(read(sample / "manifest.json"), base="legacy")
    events = Events(slab, m, 326)
    state = bytearray([NI] * len(slab.positions))
    other = partner(slab, 52, "down_pp")
    state[other] = CR
    proc = events.indices["surface_exchange__ni_top_cr_below__nn1_down_pp"]
    with pytest.raises(ValueError, match="ineligible"):
        events.check(state, proc, 52)
    state[51] = 0
    events.check(state, proc, 52)
    # Vacant landing site 52 with a single isolated patch on its far side.
    state = bytearray(len(state))
    mover = 53
    state[mover] = NI
    for j in set(slab.adjacency[mover]) - set(slab.adjacency[52]) - {52}:
        state[j] = NI
    nv = sum(not state[j] for j in slab.adjacency[mover])
    hop = events.indices[f"hop_cr__nv1_{nv}__nn1_py__ni"]
    with pytest.raises(ValueError, match="ineligible"):
        events.check(state, hop, 52)


@pytest.mark.parametrize("lie", ["attachment", "wet", "access"])
def test_sparse_connectivity_recomputed(packed: Path, lie: str) -> None:
    rows = read_rows(packed)
    t = next(r for r in rows if r["target_s"] == 2)
    if lie == "attachment":
        t["layers"][2][4] = 0
        t["breakup"] = 1
    elif lie == "wet":
        t["layers"][3][3] = 0
    else:
        t["bottom_access"] = 0
    path = reseal(packed, rows)
    with pytest.raises(ValueError):
        pa.execute(path)


@pytest.mark.parametrize("case", ["frozen", "Ni", "dry"])
def test_sparse_event_sites(packed: Path, case: str) -> None:
    rows = read_rows(packed)
    for row in rows:
        if case == "frozen" and row["kind"] == "native":
            row["site"] = 0
        if row["kind"] in ("before_bottom", "bottom"):
            if case == "Ni":
                row["site"] = 50
            elif case == "dry":
                row["wet_before"] = 0
    path = reseal(packed, rows)
    with pytest.raises(ValueError):
        pa.execute(path)


def test_nonadvancing_clock_fails_closed(sample: Path) -> None:
    rows = read_rows(sample)
    first, second = [r for r in rows if r["kind"] == "native"][:2]
    wait = -math.log(math.nextafter(1.0, 0.0)) / 4e4
    assert wait > 0 and first["time_s"] + wait == first["time_s"]
    for row in rows:
        if row["step"] == second["step"]:
            row["time_s"] = first["time_s"]
            row["time_lo_s"] = first["time_lo_s"]
    with pytest.raises(ValueError, match="impossible log dt"):
        pa.check_elapsed(wait, first, second)
    path = reseal(sample, rows)
    with pytest.raises(ValueError, match="nonadvancing clock"):
        pa.execute(path)


def test_sub_ulp_target_and_sparse_clock() -> None:
    wait = 2.0**-60
    prior = dict(step=8, time_s=2.0, time_lo_s=-wait, high_repeats=0, next_s=2.0, next_lo_s=wait)
    current = dict(step=9, time_s=2.0, time_lo_s=wait, high_repeats=1, next_s=None)
    check_bracket(dict(prior, kind="target", target_s=2), 9)
    check_next_time(prior, current)
    pa.check_elapsed(2 * wait, prior, current)
    check_stop([prior, current], dict(max_time_s=2))
    later = dict(current, step=17, high_repeats=9, time_lo_s=9 * wait)
    check_next_time(current, later)
    with pytest.raises(ValueError, match="insufficient representable"):
        check_next_time(current, dict(later, time_lo_s=math.nextafter(wait, math.inf)))
    with pytest.raises(ValueError, match="invalid compensated clock"):
        check_next_time(current, dict(later, time_lo_s=math.ulp(2.0)))


@pytest.mark.parametrize("dual", [True, False], ids=["dualulp", "gapulp"])
def test_impossible_clock_increment(
    dual: bool, cleaned: Path, stride_eight: Path, tmp_path: Path
) -> None:
    root = shutil.copytree(cleaned if dual else stride_eight, tmp_path / "probe")
    rep = root / "test/replica_0000"
    rows = read_rows(rep)
    native = [row for row in rows if row["kind"] == "native"]
    index = 4 if dual else 1
    prior, current = native[index - 1 : index + 1]
    assert (prior["step"], current["step"]) == ((4, 5) if dual else (8, 16))
    forged = math.nextafter(prior["time_s"], math.inf)
    original = current["time_s"]
    current.update(time_s=forged, time_lo_s=0)
    counters = rep / "event_counts.csv"
    lines = counters.read_text().splitlines()
    record = lines[index + 1].split(",")
    record[1] = record[3] = str(forged)
    lines[index + 1] = ",".join(record)
    counters.write_text("\n".join(lines) + "\n")
    if dual:
        log = rep / "pykmc.out"
        lines = log.read_text().splitlines()
        fields = lines[5].split()
        wait = -math.log(math.nextafter(1.0, 0.0)) / float(fields[4])
        assert 0 < wait < math.ulp(prior["time_s"]) / 2
        fields[1:3] = [str(forged), f"{wait:.17g}"]
        lines[5] = " ".join(fields)
        fields = lines[6].split()
        fields[2] = str(native[5]["time_s"] - forged)
        lines[6] = " ".join(fields)
        log.write_text("\n".join(lines) + "\n")
        xyz = rep / "trajkmc.xyz"
        assert f"time={original:.9e} step=5 " in xyz.read_text()
        xyz.write_text(
            xyz.read_text().replace(f"time={original:.9e} step=5 ", f"time={forged:.9e} step=5 ")
        )
    path = reseal(rep, rows)
    with pytest.raises(
        ValueError,
        match="impossible log dt" if dual else "insufficient representable clock increments",
    ):
        pa.execute(path)


def test_false_stop_bracket(packed: Path) -> None:
    rows = read_rows(packed)
    t = next(r for r in rows if r["target_s"] == 2)
    before = next(r for r in rows if r["kind"] == "bottom")
    for k in ("step", "channels", "time_s", "layers", "dissolved_cr"):
        t[k] = before[k]
    # Predict an earlier crossing while leaving room for the later sample.
    t["next_s"] = (t["target_s"] + rows[-1]["time_s"]) / 2
    file = packed / "snapshots.bin"
    data = bytearray(file.read_bytes())
    i, j = t["snapshot"]["offset"], before["snapshot"]["offset"]
    data[i : i + 38] = data[j : j + 38]
    t["snapshot"]["sha256"] = before["snapshot"]["sha256"]
    file.write_bytes(data)
    path = reseal(packed, rows)
    with pytest.raises(ValueError, match="stop bracket"):
        pa.execute(path)


def test_first_permitted_sample_stop() -> None:
    m = dict(stop_rule="sample_after_max_time", sample_every=5, max_time_s=2)
    t = dict(step=5, time_s=1.9, next_s=2.1)
    stop = dict(step=10, time_s=2.5, next_s=None)
    check_stop([t, stop], m)
    with pytest.raises(ValueError, match="stop bracket"):
        check_stop([t, dict(stop, step=15)], m)
    with pytest.raises(ValueError, match="eligible stop|stop bracket"):
        check_stop([dict(t, time_s=2.0), stop], m)


def test_input_race_no_receipt(
    tmp_path: Path, pilot: Path, binary: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    plan = setup_run(tmp_path, pilot, binary)
    original = parting_run.launch

    def mutate(exe: Path, run: Path) -> None:
        original(exe, run)
        ini = run / "input.ini"
        copy = run / "inputs/input.ini"
        assert not copy.stat().st_mode & 0o222
        ini.write_text(ini.read_text().replace("frozen_base=1", "frozen_base=0"))
        assert "frozen_base=1" in copy.read_text()

    monkeypatch.setattr(pa, "launch", mutate)
    with pytest.raises(ValueError, match="changed input pin"):
        pa.execute(plan, "test")
    assert not (tmp_path / "test/receipt.json").exists()


@pytest.mark.parametrize("case", ["manifest", "receipt", "start", "aggregate", "time", "launch_id"])
def test_metadata_freshness(sample: Path, case: str, tmp_path: Path) -> None:
    run = sample.parent
    receipt = run / "receipt.json"
    manifest = sample / "manifest.json"
    plan = run.parent / "plan.json"
    if case == "time":
        os.utime(receipt, ns=(1, 1))
    elif case == "launch_id":
        manifest.write_text(json.dumps(dict(read(manifest), launch_id="0" * 32)))
        reseal(sample)
    else:
        source = {
            "start": run / "started.json",
            "receipt": receipt,
            "aggregate": run / "aggregate_summary.json",
            "manifest": manifest,
        }[case]
        os.link(source, tmp_path / "alias")
    with pytest.raises(ValueError, match="single|linked|receipt|launch_id|regular"):
        pa.execute(plan)


def pack_occupancy(data: bytearray, row: Record, state: bytearray) -> None:
    block = bytearray((len(state) + 3) // 4)
    for i, sp in enumerate(state):
        block[i // 4] |= (2 if sp == CR else sp) << (2 * (i % 4))
    offset = row["snapshot"]["offset"]
    row["snapshot"]["sha256"] = hashlib.sha256(block).hexdigest()
    data[offset : offset + len(block)] = block


def snapshot_row(slab: Slab, data: bytearray, state: bytearray, step: int, kind: str) -> Record:
    row = dict(
        kind=kind,
        step=step,
        layers=[r + [0] * 6 for r in strict.topology(slab, state)],
        dissolved_cr=0,
        channels=dict.fromkeys(pa.CHANNELS + pa.SWAPS, 0),
        snapshot=dict(offset=len(data)),
    )
    pack_occupancy(data, row, state)
    return row


@pytest.mark.parametrize("kind", ["target", "stop", "before_crossing"])
@pytest.mark.parametrize("probe", ["X17", "X20", "supported", "zero-rate"])
def test_unidentified_hop_gate(
    tmp_path: Path,
    cleaned: Path,
    kind: str,
    probe: str,
) -> None:
    """X17 has no landing support. X20 has an isolated mover with 12 vacancies."""
    slab = Slab.read(cleaned / "test/slab.kmcinit")
    m = dict(
        read(cleaned / "test/replica_0000/manifest.json"),
        temperature_K=623,
        detached_removal_every=0,
    )
    events = Events(slab, m, 326)
    channels = pa.process_channels(MODEL, pa.CHANNELS + pa.SWAPS)
    src = 6 * slab.area
    dst = partner(slab, src, "up_pp")
    if probe == "X20":
        src, dst = dst, src
    pre = bytearray(slab.species)
    pre[src] = NI
    if probe in ("supported", "zero-rate"):
        pre[src + 1] = NI
    post = pre.copy()
    post[src], post[dst] = 0, NI
    if probe == "X17":
        assert not any(post[j] for j in slab.adjacency[dst])
    elif probe == "X20":
        assert sum(not pre[j] for j in slab.adjacency[src]) == 12
    elif probe == "zero-rate":
        for proc in events.eligible(pre, dst):
            events.rates[proc] = 0.0
    data = bytearray()
    # This checkpoint is separated from zero by unsampled steps. Only
    # the following step is under test, as on the sparse full-size run.
    zero = snapshot_row(slab, data, bytearray(slab.species), 0, "zero")
    prior = snapshot_row(slab, data, pre, 10, "target")
    prior["channels"]["hop_cr_ni"] = 10
    row = snapshot_row(slab, data, post, 11, kind)
    row["channels"]["hop_cr_ni"] = 11
    row["layers"][src // slab.area][10] -= 1
    row["layers"][dst // slab.area][10] += 1
    if kind == "before_crossing":
        # This identity belongs to step 12, not the hop into step 11.
        row["site"], row["proc"] = next(
            (s, p)
            for s in range(125, 150)
            for p in events.eligible(post, s)
            if channels[p] == "dissolution_cr"
        )
    (tmp_path / "snapshots.bin").write_bytes(data)

    def check() -> None:
        pa.check_snapshots(tmp_path, slab, m, [zero, prior, row], channels, events, {})

    if probe == "supported":
        check()
    else:
        with pytest.raises(ValueError, match="no eligible hop_cr_ni"):
            check()


def test_cleanup_hides_landing_and_requires_exact_ledger(cleaned: Path) -> None:
    slab = Slab.read(cleaned / "test/slab.kmcinit")
    m = dict(read(cleaned / "test/replica_0000/manifest.json"), temperature_K=623)
    events = Events(slab, m, 326)
    channels = pa.process_channels(MODEL, pa.CHANNELS + pa.SWAPS)
    post = bytearray(slab.species)
    pre = post.copy()
    # A detached pair above the empty sixth plane can hop laterally.
    # Cleanup at step 4 removes both the landing Ni and its support.
    src = 7 * slab.area
    dst = partner(slab, src, "py")
    support = next(
        j for j in slab.adjacency[src] if j in slab.adjacency[dst] and j // slab.area == 8
    )
    pre[src] = pre[support] = NI
    data = bytearray()
    a = snapshot_row(slab, data, pre, 3, "target")
    b = snapshot_row(slab, data, post, 4, "stop")
    b["channels"]["hop_cr_ni"] = 1
    b["layers"][7][8] = b["layers"][8][8] = 1
    pa.infer_action(pre, post, a, b, channels, events, 4)
    # An upward hop is also possible. A downward landing in plane 6
    # connects to the live slab and cannot be removed by this pass.
    b["layers"][7][8] = 0
    b["layers"][6][8] = 1
    b["layers"][7][10] -= 1
    b["layers"][6][10] += 1
    with pytest.raises(ValueError, match="no eligible"):
        pa.infer_action(pre, post, a, b, channels, events, 4)


@pytest.mark.parametrize("probe", ["X21", "X23", "X24"])
def test_impossible_sparse_chemistry(
    tmp_path: Path, cleaned: Path, binary: Path, probe: str
) -> None:
    """Recompute every affected digest and plane field on the dust probe."""
    path = setup_run(tmp_path, cleaned / "test/slab.kmcinit", binary, xyz=0, log=0)
    change_ini(path, "sample_every=1", "sample_every=50000")
    change_ini(path, "max_steps=50", "max_steps=150")
    if probe != "X21":
        change_ini(path, "prefactor_Hz=0.07", "prefactor_Hz=5")
    if probe == "X23":
        # The held state at step 90 must be a cleanup checkpoint.
        change_ini(path, "frozen_base=1", "frozen_base=1\ndetached_removal_every=2")
    plan = read(path)
    plan["cr_pct"] = [90]
    plan["runs"][0]["cr_pct"] = 90
    path.write_text(json.dumps(plan))
    assert pa.execute(path, "test") == pa.execute(path)
    rep = tmp_path / "test/replica_0000"
    slab = Slab.read(rep.parent / "slab.kmcinit")
    rows = read_rows(rep)
    target, stop = rows[-2:]
    assert target["target_s"] == 2 and target["step"] + 1 == stop["step"]
    file = rep / "snapshots.bin"
    data = bytearray(file.read_bytes())
    with io.BytesIO(data) as stream:
        states = [pa.unpack(stream, r["snapshot"], 225) for r in rows]
    prior, held, state = states[-3:]
    if probe == "X21":
        row = stop
        site = next(
            i for i in range(75, 100) if state[i] == CR and all(state[j] for j in slab.adjacency[i])
        )
        restored = next(i for i in range(125, 150) if held[i] and not state[i])
        assert sum(bool(held[j]) for j in slab.adjacency[site]) == 12
        state[restored], state[site] = CR, 0
        row["layers"][3][7] += 1
        row["layers"][5][7] -= 1
    else:
        row = target
        assert row["dissolved_cr"] == (90 if probe == "X23" else 91)
        if probe == "X23":
            assert row["step"] == 90
        site = next(
            i
            for i in range(50, 150)
            if prior[i] == CR
            and not state[i]
            and not any(state[j] for j in slab.adjacency[i])
            and target["layers"][i // 25][7] > rows[-3]["layers"][i // 25][7]
        )
        state[site] = CR
        row["layers"][site // 25][7] -= 1
        row["dissolved_cr"] -= 1
        row["channels"]["dissolution_cr"] -= 1
        row["channels"]["hop_cr_ni"] += 1
    pack_occupancy(data, row, state)
    file.write_bytes(data)
    for layer, topo, initial in zip(
        row["layers"], strict.topology(slab, state), rows[0]["layers"], strict=True
    ):
        layer[:6] = topo
        for s in (0, 1):
            layer[10 + s] = layer[s] + layer[6 + s] + layer[8 + s] - initial[s]
    row["depth"] = strict.depth(
        slab, strict.inventory(slab, slab.species), strict.inventory(slab, state)
    )
    facts = strict.structure(row["layers"], slab.alloy)
    row["breakup"] = int(10 * facts["floating_ni"] > facts["ni_above"])
    row["bottom_access"] = int(facts["bottom_access"])
    reseal(rep, rows)
    error = "disconnected metal after cleanup" if probe == "X23" else "no eligible dissolution_cr"
    with pytest.raises(ValueError, match=error):
        pa.execute(path)


@pytest.mark.parametrize("index", [11, 10])
def test_signed_exchange_flux(index: int) -> None:
    """X22 has 44 Cr-up and 29 Ni-up swaps, with no Cr hops."""

    def row(step: int) -> Record:
        return dict(
            kind="native",
            step=step,
            layers=[[0] * 12 for _ in range(4)],
            channels=dict.fromkeys(pa.CHANNELS + pa.SWAPS, 0),
        )

    a, b = row(290888), row(300000)
    # Channel counters from the two audited checkpoints. Mirror the hop
    # counts in the Ni case to exercise the other sign of the exchange.
    ni, cr = ("hop_cr_ni", "hop_cr_cr") if index == 11 else ("hop_cr_cr", "hop_cr_ni")
    a["channels"].update(
        dissolution_cr=9144, surface_exchange_cr_up=20279, surface_exchange_ni_up=13459
    )
    b["channels"].update(
        dissolution_cr=9153, surface_exchange_cr_up=20323, surface_exchange_ni_up=13488
    )
    a["channels"][ni], b["channels"][ni] = 237902, 246932
    a["channels"][cr] = b["channels"][cr] = 10104
    b["layers"][2][10:] = [15, -15]
    b["layers"][3][10:] = [-15, 15]
    a["layers"][2][7] = b["layers"][2][7] = 19
    a["layers"][3][7], b["layers"][3][7] = 179, 180
    pa.check_interval(a, b, 0)
    if index == 11:
        # Move one new dissolution down one plane without changing occupancy.
        b["layers"][3][7] -= 1
        b["layers"][2][7] += 1
    b["layers"][2][index] += 1
    b["layers"][3][index] -= 1
    with pytest.raises(ValueError, match="signed layer transfer"):
        pa.check_interval(a, b, 0)


@pytest.fixture(scope="module")
def rounded(tmp_path_factory: pytest.TempPathFactory, pilot: Path, binary: Path) -> Path:
    root = tmp_path_factory.mktemp("rounded")
    path = setup_run(root, pilot, binary)
    change_ini(path, "prefactor_Hz=0.07", "prefactor_Hz=0.027208568383197865")
    assert pa.execute(path, "test") == pa.execute(path)
    return root


def test_strict_rounded_clock(rounded: Path) -> None:
    rep = rounded / "test/replica_0000"
    event = next(row for row in read_rows(rep) if row["kind"] == "native")
    assert event["time_s"] < 2 and f"{event['time_s']:.9e}" == "2.000000000e+00"
    result = strict_cli(rep)
    assert result.returncode == 0, result.stderr
    assert json.loads(result.stdout)["provenance"] == "manifest-bound"


@pytest.mark.parametrize(
    ("case", "error"),
    [
        ("stale", "stale clock trace"),
        ("mismatch", "XYZ clock differs"),
        ("early", "earlier eligible stop"),
        ("duplicate", "native clock schedule"),
        ("historical", "ambiguous rounded stop time"),
    ],
)
def test_strict_clock_evidence(rounded: Path, tmp_path: Path, case: str, error: str) -> None:
    rep = shutil.copytree(rounded, tmp_path / "copy") / "test/replica_0000"
    rows = read_rows(rep)
    if case == "historical":
        (rep / "manifest.json").rename(rep / "detached.json")
    elif case == "stale":
        with (rep / "parting.jsonl").open("a") as fp:
            fp.write("\n")
    else:
        if case == "duplicate":
            i = next(i for i, r in enumerate(rows) if r["kind"] == "native")
            rows.insert(i, rows[i])
        else:
            t = 2.0 if case == "early" else 1.9
            for row in rows:
                if row["step"] == 0 and row["next_s"] is not None:
                    row["next_s"] = t
                if row["step"] == 1:
                    row["time_s"] = t
        reseal(rep, rows)
    result = strict_cli(rep)
    assert result.returncode and error in result.stderr


def test_historical_provable_early_stop(sample: Path) -> None:
    (sample / "manifest.json").rename(sample / "detached.json")
    ini = sample.parent / "input.ini"
    ini.write_text(ini.read_text().replace("max_time_s=2", "max_time_s=0.01"))
    result = strict_cli(sample)
    assert result.returncode and "earlier eligible stop" in result.stderr


@pytest.mark.parametrize("top", [NI, CR])
def test_inferred_exchange_requires_exposure_and_mobile_partner(cleaned: Path, top: int) -> None:
    slab = Slab.read(cleaned / "test/slab.kmcinit")
    m = dict(read(cleaned / "test/replica_0000/manifest.json"), temperature_K=623)
    channels = pa.process_channels(MODEL, pa.CHANNELS + pa.SWAPS)
    site = 2 * slab.area
    below = partner(slab, site, "down_pp")
    channel = "surface_exchange_cr_up" if top == NI else "surface_exchange_ni_up"
    pre = bytearray(slab.species)
    pre[site] = top
    pre[below] = CR if top == NI else NI
    data = bytearray()

    def check(base: str) -> None:
        events = Events(slab, dict(m, base=base), 326)
        post = pre.copy()
        post[site], post[below] = pre[below], pre[site]
        a = snapshot_row(slab, data, pre, 0, "zero")
        b = snapshot_row(slab, data, post, 1, "target")
        b["channels"][channel] = 1
        b["layers"][1][10:] = [1, -1] if top == NI else [-1, 1]
        b["layers"][2][10:] = [-1, 1] if top == NI else [1, -1]
        pa.infer_action(pre, post, a, b, channels, events, 0)

    with pytest.raises(ValueError, match="no eligible"):
        check("legacy")
    pre[site + 1] = 0
    check("legacy")
    with pytest.raises(ValueError, match="no eligible"):
        check("frozen")


def test_cleanup_requires_live_anchor() -> None:
    layers = [[0, 0, 25, 0, 0, 0], [1, 0, 24, 0, 0, 0]]
    row = dict(layers=layers, step=4)
    pa.check_cleanup(row, 4)
    layers[0] = [1, 0, 24, 0, 1, 0]
    pa.check_cleanup(row, 3)
    with pytest.raises(ValueError, match="disconnected metal"):
        pa.check_cleanup(row, 4)


@pytest.mark.parametrize("species", [CR, NI], ids=["Cr-dissolution", "Ni-cleanup"])
@pytest.mark.parametrize("case", ["Y09", "Y10", "Z01", "Z16", "N1", "N2"])
def test_balanced_loss_transfers(case: str, species: int) -> None:
    """Keep the signed moment and occupancy of the audited Cr intervals.

    Mirror the same geometry for Ni with each missing atom lost to cleanup.
    Unchanged sites cancel, so only the changed species endpoints are needed.
    """
    slab = Slab(dict(nx=24, ny=24, n_layers=31), b"", 0, [])
    hops = 0
    if case == "Y09":
        start, up, down = 600000, 15, 19
        departures = [1701, 1725, 7402, 7906, 8026, 8579, 8818, 8843, 8986, 9010, 9107, 9131]
        arrivals = [9155]
        losses = [4, 4, 11, 12, 13, 13, 13, 14, 14, 14, 15]
        move = [(11, 2), (12, 6), (13, 28)]
        error = "species moves .*35 > 34"
    elif case == "Y10":
        start, up, down = 5250000, 8, 4
        departures, arrivals = [9436, 9940, 9964], [9435]
        losses = [18, 20]
        move = [(18, 13), (20, 25)]
        error = "exchange geometry .*14 > 12"
    else:
        start, up, down, hops = 7300000, 44, 33, 6
        departures = [
            8766,
            9030,
            9078,
            9366,
            9414,
            9438,
            9510,
            9534,
            9558,
            9582,
            9989,
            10037,
            10061,
            10085,
            10133,
        ]
        arrivals = [8909, 8933, 9054, 9607]
        losses = [15, 17, 17, 17, 17, 18, 18, 18, 18, 18, 19]
        if case == "Z01":
            replacement = [2, 2, 12, 17, 17, 18, 19, 21, 30, 30, 30]
            error = "mixed geometry .*85 > 83"
        elif case == "Z16":
            replacement = [2, 6, 8, 13, 13, 18, 23, 25, 25, 27, 27]
            error = "mixed geometry .*86 > 84"
        elif case == "N1":
            replacement = [2, 6, 8, 11, 18, 22, 23, 24, 25, 25, 25]
            error = "species move count .*85 > 83"
        else:
            replacement = [2, 2, 10, 16, 19, 19, 22, 24, 24, 26, 30]
            error = "species move count .*84 > 83"
        move = list(zip(losses, replacement, strict=True))

    def record(step: int) -> Record:
        return dict(
            kind="native",
            step=step,
            layers=[[0] * 12 for _ in range(slab.layers)],
            dissolved_cr=0,
            channels=dict.fromkeys(pa.CHANNELS + pa.SWAPS, 0),
        )

    a, b = record(start), record(start + 50000)
    before, after = bytearray(slab.area * slab.layers), bytearray(slab.area * slab.layers)
    if species == CR:
        loss, net, other = 7, 11, "hop_cr_ni"
        b["dissolved_cr"] = b["channels"]["dissolution_cr"] = len(losses)
    else:
        loss, net, other = 8, 10, "hop_cr_cr"
        up, down = down, up
    b["channels"].update(surface_exchange_cr_up=up, surface_exchange_ni_up=down)
    b["channels"]["hop_cr_cr" if species == CR else "hop_cr_ni"] = hops
    b["channels"][other] = 50000 - up - down - hops - b["dissolved_cr"]
    layers = b["layers"]
    for i in departures:
        before[i] = species
        layers[i // slab.area][net] -= 1
    for i in arrivals:
        after[i] = species
        layers[i // slab.area][net] += 1
    for z in losses:
        layers[z][loss] += 1
        layers[z][net] += 1
    cadence = 4 if species == NI else 0
    pa.check_interval(a, b, cadence)
    pa.snapshot_interval(slab, before, after, a, b)
    for old, new in move:
        for col in (loss, net):
            layers[old][col] -= 1
            layers[new][col] += 1
    pa.check_interval(a, b, cadence)
    with pytest.raises(ValueError, match=error):
        pa.snapshot_interval(slab, before, after, a, b)


def test_exchange_matching_wrap_and_losses() -> None:
    # One vertical exchange wraps both periodic coordinates of a 3 x 5 slab.
    assert exchange_cost(3, 5, [0], [29], [0, 0]) == 1
    # The two sources tie for the arrival. Only one can satisfy the loss in place.
    assert exchange_cost(3, 5, [0, 30], [15], [1, 0, 0]) == 1
    assert exchange_cost(3, 5, [30, 0], [], [1, 1, 0]) == 1


def test_strict_conflicting_next_clock(rounded: Path, tmp_path: Path) -> None:
    """Y15 keeps the value printed in XYZ but contradicts the step-one clock."""
    rep = shutil.copytree(rounded, tmp_path / "copy") / "test/replica_0000"
    rows = read_rows(rep)
    for r in rows:
        if r["step"] == 0 and r["next_s"] is not None:
            r["next_s"] = math.nextafter(2.0, math.inf)
    reseal(rep, rows)
    result = strict_cli(rep)
    assert result.returncode and "bad next time" in result.stderr


@pytest.mark.parametrize("rule", ["max_time", "sample_after_max_time"])
def test_strict_stop_between_native_frames(rounded: Path, tmp_path: Path, rule: str) -> None:
    """Y16 and C16 differ only in the stop rule. Event one is just past 2 s."""
    rep = shutil.copytree(rounded, tmp_path / "copy") / "test/replica_0000"
    rows = read_rows(rep)
    t = math.nextafter(2.0, math.inf)
    for r in rows:
        if r["step"] == 0 and r["next_s"] is not None:
            r["next_s"] = t
        if r["step"] == 1:
            r["time_s"] = t
    rows = [
        r for r in rows if r["target_s"] != 2 and not (r["kind"] == "native" and r["step"] == 1)
    ]
    rows.insert(2, dict(rows[1], target_s=2))
    path = rep / "trajkmc.xyz"
    xyz = path.read_text().splitlines(keepends=True)
    start = int(xyz[0]) + 2
    path.write_text("".join(xyz[:start] + xyz[start + int(xyz[start]) + 2 :]))
    ini = rep.parent / "input.ini"
    ini.write_text(ini.read_text().replace("sample_every=1", f"sample_every=2\nstop_rule={rule}"))
    manifest = rep / "manifest.json"
    m = dict(read(manifest), input_sha256=sha(ini), sample_every=2, stop_rule=rule)
    manifest.write_text(json.dumps(m))
    summary = rep / "summary.json"
    summary.write_text(json.dumps(dict(read(summary), stop_rule=rule)))
    reseal(rep, rows)
    result = strict_cli(rep)
    if rule == "max_time":
        assert result.returncode and "earlier eligible stop" in result.stderr
    else:
        assert result.returncode == 0, result.stderr


def test_strict_sparse_bracket_and_cleanup(tmp_path: Path) -> None:
    """A bracket alone can time a missing event, including a cleanup pre-state."""
    path = tmp_path / "parting.jsonl"
    steps = [0, 2]
    rows = [
        dict(kind="zero", step=0, time_s=0, next_s=None, target_s=None),
        dict(kind="target", step=0, time_s=0, next_s=2.1, target_s=2),
        dict(kind="native", step=2, time_s=3, next_s=None, target_s=None),
        dict(kind="stop", step=2, time_s=3, next_s=None, target_s=None),
    ]

    def clocks(rule: str) -> list[float]:
        path.write_text("".join(json.dumps(row) + "\n" for row in rows))
        pin = dict(bytes=path.stat().st_size, sha256=sha(path))
        run = dict(max_time_s=2, sample_every=2, stop_rule=rule)
        return strict.native_clocks(path, pin, steps, run)

    assert clocks("sample_after_max_time") == [0, 3]
    with pytest.raises(ValueError, match="stop bracket"):
        clocks("max_time")
    rows.insert(2, dict(rows[2], kind="cleanup_hit", before_time_s=2.1))
    assert clocks("sample_after_max_time") == [0, 3]
    rows[2]["before_time_s"] = 2.2
    with pytest.raises(ValueError, match="bad next time"):
        clocks("sample_after_max_time")
