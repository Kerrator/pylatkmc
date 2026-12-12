"""Off-by-default observation hooks (CMake PYLATKMC_OBSERVE, runtime/src/core/observe.h).

A synthetic model (five Processes from _incremental_helpers, two relabelled
into one shared channel) is written by the real emitter into a temporary
source tree and built twice, with PYLATKMC_OBSERVE OFF and ON. Runs are
singleton MPI on the committed 8x8x10 slab. Nothing here writes into the
checkout.

Covers:
  * OFF build: [observe] keys and run.stop_rule are warned about and ignored.
  * G2: ON build with every key off writes no observation file, and
    trajkmc.xyz, pykmc.out and summary.json are byte-identical to OFF.
  * G3: observing leaves trajkmc.xyz and pykmc.out byte-identical to OFF;
    summary.json differs only by its "observe" object.
  * Channel counts: one per step, by channel, summing to st->step, and
    matching the proc_id column of pykmc.out.
  * Fixed-clock snapshots: the state holding at each target, the same frame
    trajkmc.xyz has for that step, and its pre-event counts.
  * A fixed-clock target before the first event: "fixed" rows at step 0, but
    never an initial "native" row.
  * run.stop_rule = sample_after_max_time, and its -EINVAL cases.
  * Strict loading: bad [observe] values, unknown [observe] keys, a
    section.key of 128+ characters and a section name of 64+ characters fail
    input_config_load (OFF builds ignore them).
  * -EINVAL for fixed_clock_hz <= 0; -EIO for an observation file that cannot
    be opened, and for failed writes to an observation or a native stream,
    also when the run traps (ni_example, built here OBSERVE OFF and ON).
  * Lost native output and a lost summary.json are -EIO (exit 1) without
    observing too: OFF builds, and ON builds with every key off.
  * observe.c directly (ctypes driver): exact ties apply the event first,
    -ERANGE for a target already passed, a stale channel table is -EINVAL.

Skipped without cmake/MPI (runs) or cc (driver).
"""

from __future__ import annotations

import ctypes
import errno
import json
import os
import re
import resource
import shutil
import signal
import subprocess
from pathlib import Path

import pytest

from pylatkmc import codegen, load
from pylatkmc.processes import Process

from ._incremental_helpers import (
    B1,
    B1_STRESS_K,
    FIXTURES,
    _synthetic_processes,
    build,
    make_slab,
    skip_unless_launchable,
    source_tree,
)

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
CORE = REPO_ROOT / "runtime" / "src" / "core"
IO = REPO_ROOT / "runtime" / "src" / "io"
DRIVER = Path(__file__).parent / "_observe_test_driver.c"
MODEL = "obs_synth"
EINVAL, EIO, ERANGE = -22, -5, -34
ENODATA = -errno.ENODATA  # a trap; 61 on Linux, 96 on macOS
NI_EXAMPLE = REPO_ROOT / "models" / "ni_example"
# Ni lattice with no vacancy: ni_example (hops only) traps before its first step.
FULL_NI_SLAB = REPO_ROOT / "models" / "ni_dissolution_demo" / "examples" / "slab_ni_0vac.kmcinit"
OBS_FILES = ("event_counts.csv", "fixed_clock.csv", "fixed_clock.xyz")
NATIVE = ("trajkmc.xyz", "pykmc.out")
# Two Processes share one channel, so a channel is not a family.
RELABEL = {"refill": "vacancy_fill", "hop": "vacancy_fill"}


def _processes() -> list[Process]:
    return [
        p.model_copy(update={"channel": RELABEL[p.name]}) if p.name in RELABEL else p
        for p in _synthetic_processes()
    ]


def _write_model(out: Path) -> Path:
    spec = load(FIXTURES / B1 / f"{B1}.kmcspec.toml")
    gen = out / "generated"
    gen.mkdir(parents=True, exist_ok=True)
    procs = _processes()
    (gen / "proclist.c").write_text(codegen._build_proclist_c(procs, spec))
    (gen / "proclist.h").write_text(codegen._build_proclist_h(spec, procs))
    return out


def _channels() -> tuple[list[str], list[int]]:
    return codegen.channel_table(_processes())


@pytest.fixture(scope="module")
def binaries(tmp_path_factory: pytest.TempPathFactory) -> dict[str, Path]:
    root = tmp_path_factory.mktemp("observe")
    model = _write_model(root / "model")
    tree = source_tree(root / "src", MODEL, model)
    out = {}
    for flag in ("OFF", "ON"):
        out[flag] = build(tree, root / f"build_{flag}", f"-DPYLATKMC_OBSERVE={flag}", model=MODEL)
    skip_unless_launchable(out["OFF"])
    return out


@pytest.fixture(scope="module")
def slab(tmp_path_factory: pytest.TempPathFactory) -> Path:
    return make_slab(tmp_path_factory.mktemp("slab") / "slab.kmcinit")


def _run(
    binary: Path,
    slab: Path,
    work: Path,
    *,
    steps: int = 400,
    sample_every: int = 1,
    run_extra: str = "",
    extra: str = "",
    preexec=None,
    prepare=None,
    temperature: int = 623,
    max_dissolution_events: int = 5000,
    status: int = 0,
    summary: bool = True,
) -> tuple[subprocess.CompletedProcess, Path]:
    """One replica; returns (process, replica_0000 dir). `status` is the exit
    status expected (1 for a failed replica, main.c); `summary` whether a
    summary.json must exist (a failed config load writes none)."""
    work.mkdir(parents=True, exist_ok=True)
    ini = work / "input.ini"
    ini.write_text(
        "[run]\n"
        f"max_steps = {steps}\n"
        f"sample_every = {sample_every}\n"
        "base_seed = 20261203\n" + run_extra + "[paths]\n"
        f"initconfig_path = {slab}\n"
        "output_root = out\n"
        "[physics]\n"
        f"temperature_K = {temperature:.1f}\n"
        f"max_dissolution_events = {max_dissolution_events}\n" + extra
    )
    rep = work / "out" / "replica_0000"
    if prepare:
        rep.mkdir(parents=True, exist_ok=True)
        prepare(rep)
    proc = subprocess.run(
        [str(binary), ini.name], cwd=work, capture_output=True, text=True, preexec_fn=preexec
    )
    assert proc.returncode == status, proc.stderr
    assert (rep / "summary.json").is_file() == summary, proc.stderr
    return proc, rep


def _summary(rep: Path) -> dict:
    return json.loads((rep / "summary.json").read_text())


def _rows(path: Path) -> tuple[list[str], list[list[str]]]:
    lines = path.read_text().splitlines()
    return lines[0].split(","), [ln.split(",") for ln in lines[1:]]


def _log(rep: Path) -> list[list[str]]:
    """pykmc.out data rows: step time_s dt_s n_vac k_tot k_event Ea_eV proc_id site."""
    return [ln.split() for ln in (rep / "pykmc.out").read_text().splitlines() if ln[:1].isdigit()]


def _frames(xyz: Path) -> list[str]:
    lines = xyz.read_text().splitlines(keepends=True)
    out, i = [], 0
    while i < len(lines):
        n = int(lines[i])
        out.append("".join(lines[i : i + n + 2]))
        i += n + 2
    return out


def _frame_step(frame: str) -> int:
    return int(frame.splitlines()[1].split("step=")[1].split()[0])


OBSERVE_ALL = "[observe]\nevent_counts = 1\nfixed_clock_count = 6\nfixed_clock_hz = {hz}\n"


def _hz_for(binary: Path, slab: Path, work: Path, steps: int) -> float:
    """A fixed-clock rate whose 6 targets fall inside a `steps`-step run."""
    _, rep = _run(binary, slab, work, steps=steps)
    t_end = float(_log(rep)[-1][1])
    return 7.0 / t_end


# ---------------------------------------------------------------------------
# Builds and byte identity
# ---------------------------------------------------------------------------


def test_off_build_ignores_observe_keys(binaries: dict, slab: Path, tmp_path: Path) -> None:
    keys = OBSERVE_ALL.format(hz=1.0)
    _, plain = _run(binaries["OFF"], slab, tmp_path / "plain")
    proc, rep = _run(
        binaries["OFF"], slab, tmp_path / "keys", run_extra="stop_rule = max_time\n", extra=keys
    )
    for key in ("observe.event_counts", "observe.fixed_clock_count", "observe.fixed_clock_hz"):
        assert f"unknown key '{key}'" in proc.stderr
    assert "unknown key 'run.stop_rule'" in proc.stderr
    assert not any((rep / f).exists() for f in OBS_FILES)
    for f in (*NATIVE, "summary.json"):
        assert (rep / f).read_bytes() == (plain / f).read_bytes(), f


def test_on_build_with_keys_off_is_identical_to_off(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    """G2. Explicit zeros and the default stop rule count as off."""
    _, off = _run(binaries["OFF"], slab, tmp_path / "off")
    for tag, run_extra, extra in (
        ("absent", "", ""),
        (
            "zeros",
            "stop_rule = max_time\n",
            "[observe]\nevent_counts = 0\nfixed_clock_count = 0\nfixed_clock_hz = 5\n",
        ),
    ):
        proc, on = _run(binaries["ON"], slab, tmp_path / tag, run_extra=run_extra, extra=extra)
        assert "unknown key" not in proc.stderr
        assert not any((on / f).exists() for f in OBS_FILES), tag
        for f in (*NATIVE, "summary.json"):
            assert (on / f).read_bytes() == (off / f).read_bytes(), (tag, f)


def test_observing_keeps_native_outputs_identical(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    """G3, default stop rule: native outputs byte-identical; summary differs
    only by the "observe" object."""
    hz = _hz_for(binaries["OFF"], slab, tmp_path / "probe", 400)
    for sample_every in (1, 7):
        _, off = _run(
            binaries["OFF"], slab, tmp_path / f"off{sample_every}", sample_every=sample_every
        )
        _, on = _run(
            binaries["ON"],
            slab,
            tmp_path / f"on{sample_every}",
            sample_every=sample_every,
            extra=OBSERVE_ALL.format(hz=hz),
        )
        for f in NATIVE:
            assert (on / f).read_bytes() == (off / f).read_bytes(), (sample_every, f)
        s_on, s_off = _summary(on), _summary(off)
        observe = s_on.pop("observe")
        assert s_on == s_off
        assert list(json.loads((on / "summary.json").read_text())) == [
            *list(s_off)[: list(s_off).index("run_rc")],
            "observe",
            *list(s_off)[list(s_off).index("run_rc") :],
        ]
        assert observe["fixed_clock_written"] == 6
        assert observe["total_events"] == s_off["n_steps"] == 400


# ---------------------------------------------------------------------------
# Channel counts
# ---------------------------------------------------------------------------


def test_channel_counts_follow_events(binaries: dict, slab: Path, tmp_path: Path) -> None:
    names, proc_channel = _channels()
    assert names == sorted({"fe_leaves", "fe_to_ni", "ni_to_fe", "vacancy_fill"})
    _, rep = _run(
        binaries["ON"], slab, tmp_path / "run", steps=300, extra="[observe]\nevent_counts = 1\n"
    )
    header, rows = _rows(rep / "event_counts.csv")
    assert header == ["sample", "target_s", "step", "event_time_s", *names]
    assert not (rep / "fixed_clock.csv").exists() and not (rep / "fixed_clock.xyz").exists()
    log = _log(rep)
    assert [r[0] for r in rows] == ["native"] * 300 + ["stop"]

    expect = [0] * len(names)
    for row, entry in zip(rows, log, strict=False):
        expect[proc_channel[int(entry[7])]] += 1
        assert int(row[2]) == int(entry[0])
        assert [int(c) for c in row[4:]] == expect
        assert sum(int(c) for c in row[4:]) == int(row[2])  # sum == st->step
    stop = rows[-1]
    s = _summary(rep)
    assert int(stop[2]) == s["n_steps"] == sum(int(c) for c in stop[4:])
    assert s["observe"]["channel_counts"] == dict(zip(names, map(int, stop[4:]), strict=True))
    assert s["observe"]["total_events"] == s["n_steps"]
    assert sum(1 for c in stop[4:] if int(c) > 0) >= 2  # more than one channel fired


# ---------------------------------------------------------------------------
# Fixed-clock snapshots
# ---------------------------------------------------------------------------


def test_fixed_clock_snapshots_hold_the_pre_event_state(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    hz = _hz_for(binaries["OFF"], slab, tmp_path / "probe", 400)
    _, rep = _run(binaries["ON"], slab, tmp_path / "run", extra=OBSERVE_ALL.format(hz=hz))
    names, proc_channel = _channels()

    log = _log(rep)
    times = [0.0] + [float(r[1]) for r in log]  # times[j] = clock after step j
    traj = _frames(rep / "trajkmc.xyz")  # sample_every = 1: one frame per step
    assert [_frame_step(f) for f in traj] == list(range(len(times)))

    cum = [[0] * len(names)]
    for r in log:
        cum.append(cum[-1].copy())
        cum[-1][proc_channel[int(r[7])]] += 1

    clock_header, clock = _rows(rep / "fixed_clock.csv")
    assert clock_header == ["target_s", "state_step", "state_since_s", "next_event_s"]
    snaps = _frames(rep / "fixed_clock.xyz")
    fixed = [r for r in _rows(rep / "event_counts.csv")[1] if r[0] == "fixed"]
    assert len(clock) == len(snaps) == len(fixed) == 6

    for k, (row, snap, frow) in enumerate(zip(clock, snaps, fixed, strict=True), start=1):
        target, j = float(row[0]), int(row[1])
        assert target == pytest.approx(k / hz, rel=1e-15)
        # The state holding at the target: last step at or before it.
        assert times[j] <= target * (1 + 1e-9) and target < times[j + 1] * (1 + 1e-9)
        assert float(row[2]) == pytest.approx(times[j], rel=1e-8)
        assert float(row[3]) == pytest.approx(times[j + 1], rel=1e-8)
        assert snap == traj[j]  # same configuration and header as the native frame
        assert int(frow[2]) == j and float(frow[1]) == float(row[0])
        assert [int(c) for c in frow[4:]] == cum[j]  # pre-event counts


def test_a_target_before_the_first_event_gives_step_0_fixed_rows(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    """event_counts.csv has no initial *native* row: the first native row is
    step sample_every. A fixed-clock target that falls before the first event
    is a "fixed" row of the initial state, though: step 0, all counts 0, and
    fixed_clock.{csv,xyz} show state_step 0 and the t = 0 frame."""
    _, probe = _run(binaries["OFF"], slab, tmp_path / "probe", steps=5)
    t1 = float(_log(probe)[0][1])  # the first event's time
    hz = 3.0 / t1  # targets t1 / 3 and 2 t1 / 3, both before it
    extra = f"[observe]\nevent_counts = 1\nfixed_clock_count = 2\nfixed_clock_hz = {hz!r}\n"
    _, rep = _run(binaries["ON"], slab, tmp_path / "run", steps=5, extra=extra)
    for f in NATIVE:
        assert (rep / f).read_bytes() == (probe / f).read_bytes(), f

    _, rows = _rows(rep / "event_counts.csv")
    assert [r[0] for r in rows] == ["fixed", "fixed"] + ["native"] * 5 + ["stop"]
    for k, row in enumerate(rows[:2], start=1):
        assert float(row[1]) == pytest.approx(k / hz, rel=1e-15)
        assert (int(row[2]), float(row[3])) == (0, 0.0)
        assert all(int(c) == 0 for c in row[4:])
    assert [int(r[2]) for r in rows[2:7]] == [1, 2, 3, 4, 5]  # no native step-0 row

    _, clock = _rows(rep / "fixed_clock.csv")
    assert [(int(r[1]), float(r[2])) for r in clock] == [(0, 0.0), (0, 0.0)]
    assert all(float(r[3]) == pytest.approx(t1, rel=1e-12) for r in clock)
    assert _frames(rep / "fixed_clock.xyz") == [_frames(rep / "trajkmc.xyz")[0]] * 2


@pytest.fixture(scope="module")
def b1_binaries(tmp_path_factory: pytest.TempPathFactory) -> dict[str, Path]:
    """The committed ctrl_auag623 fixture (dissolution on), OBSERVE OFF and ON."""
    root = tmp_path_factory.mktemp("observe_b1")
    tree = source_tree(root / "src")
    out = {f: build(tree, root / f"build_{f}", f"-DPYLATKMC_OBSERVE={f}") for f in ("OFF", "ON")}
    skip_unless_launchable(out["OFF"])
    return out


def _header_channels(header: Path) -> tuple[list[str], list[int]]:
    """(names, channel of each Process) from a proclist.h channel block."""
    text = header.read_text()
    names_src = text.split("const pylatkmc_channel_names[")[1].split("};")[0]
    ids_src = text.split("uint16_t pylatkmc_proc_channel[")[1].split("};")[0]
    names = [t.strip().strip('",') for t in names_src.split("{")[1].splitlines() if t.strip()]
    ids = [int(t) for t in ids_src.split("{")[1].replace("\n", " ").split(",") if t.strip()]
    return names, ids


def test_rejected_draws_are_never_observed(b1_binaries: dict, slab: Path, tmp_path: Path) -> None:
    """K = 0 and max_dissolution_events = 0 cap the vacancy list (n_vac + 4), so
    once 4 atoms have left every dissolution draw is rejected, removed and drawn
    again. Only accepted events are observed. The channel totals equal the
    pykmc.out proc_id tally
    (dissolution_fe: the 4 that fit) and sum to n_steps, and every fixed-clock
    row's next_event_s is the accepted event's time, never a rejected draw's.

    phi = 1.8 eV keeps the rejected draws' waits comparable to the accepted
    one's, so targets do fall inside them: writing a snapshot at the first draw
    past a target (the per-draw hook) fails this test. At 2.9 V dissolution
    outruns the hops so far that the accepted wait swamps the rejected ones."""
    steps = 300
    phi = "overpotential_phi_eV = 1.8\n"
    _, probe = _run(
        b1_binaries["OFF"],
        slab,
        tmp_path / "probe",
        extra=phi,
        steps=steps,
        max_dissolution_events=0,
        temperature=B1_STRESS_K,
    )
    t_end = float(_log(probe)[-1][1])
    n_targets = 60
    extra = (
        f"{phi}[observe]\nevent_counts = 1\nfixed_clock_count = {n_targets}\n"
        f"fixed_clock_hz = {(n_targets + 1) / t_end!r}\n"
    )
    proc, rep = _run(
        b1_binaries["ON"],
        slab,
        tmp_path / "run",
        extra=extra,
        steps=steps,
        max_dissolution_events=0,
        temperature=B1_STRESS_K,
    )
    assert "was rejected" in proc.stderr  # the cap binds
    for f in NATIVE:  # observing changes nothing, rejections included
        assert (rep / f).read_bytes() == (probe / f).read_bytes(), f

    names, proc_channel = _header_channels(FIXTURES / B1 / "generated" / "proclist.h")
    assert names == ["bulk_1NN_inplane_fe", "bulk_1NN_inplane_ni", "dissolution_fe"]
    log = _log(rep)
    s = _summary(rep)
    assert len(log) == s["n_steps"] == steps
    tally = [0] * len(names)
    for r in log:
        tally[proc_channel[int(r[7])]] += 1
    counts = s["observe"]["channel_counts"]
    assert counts == dict(zip(names, tally, strict=True))
    assert counts["dissolution_fe"] == s["n_dissolution"] == 4
    assert s["observe"]["total_events"] == steps
    _, rows = _rows(rep / "event_counts.csv")
    assert [int(c) for c in rows[-1][4:]] == tally  # the "stop" row

    times = [0.0] + [float(r[1]) for r in log]
    _, clock = _rows(rep / "fixed_clock.csv")
    assert len(clock) == len(_frames(rep / "fixed_clock.xyz")) == n_targets
    for row in clock:
        j = int(row[1])
        assert float(row[2]) == pytest.approx(times[j], rel=1e-8)
        assert float(row[3]) == pytest.approx(times[j + 1], rel=1e-8)  # the accepted event
        assert times[j] <= float(row[0]) * (1 + 1e-9) and float(row[0]) < float(row[3])


def test_tier1_fixture_builds_and_observes(tmp_path: Path) -> None:
    """tests/fixtures/reach/tier1_nife_w9 (written by an out-of-repo
    generator) carries a channel table, so it builds OBSERVE ON. Observing
    keeps its native outputs byte-identical to OFF, and the channel totals
    match the pykmc.out proc_id tally."""
    model = "tier1_nife_w9"
    tree = source_tree(tmp_path / "src", model)
    bins = {
        f: build(tree, tmp_path / f"build_{f}", f"-DPYLATKMC_OBSERVE={f}", model=model)
        for f in ("OFF", "ON")
    }
    skip_unless_launchable(bins["OFF"])
    slab = make_slab(tmp_path / "tier1.kmcinit", "tier1_8x8x10")
    steps, phi = 200, "overpotential_phi_eV = 3.3\n"
    _, off = _run(bins["OFF"], slab, tmp_path / "off", steps=steps, extra=phi)
    _, rep = _run(
        bins["ON"], slab, tmp_path / "on", steps=steps, extra=phi + "[observe]\nevent_counts = 1\n"
    )
    for f in NATIVE:
        assert (rep / f).read_bytes() == (off / f).read_bytes(), f
    names, proc_channel = _header_channels(FIXTURES / model / "generated" / "proclist.h")
    assert names == ["dissolution_fe", "hop_fe_fe", "hop_ni_ni"]
    assert len(proc_channel) == _summary(rep)["n_procs"]
    tally = [0] * len(names)
    for r in _log(rep):
        tally[proc_channel[int(r[7])]] += 1
    s = _summary(rep)
    assert s["observe"]["channel_counts"] == dict(zip(names, tally, strict=True))
    assert sum(tally) == s["n_steps"] == steps


# ---------------------------------------------------------------------------
# run.stop_rule
# ---------------------------------------------------------------------------


def test_sample_after_max_time_stops_at_the_next_native_sample(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    _, probe = _run(binaries["OFF"], slab, tmp_path / "probe", steps=400)
    t_max = float(_log(probe)[200][1]) * 1.0000001  # just past step 201's clock
    run = f"max_time_s = {t_max!r}\n"
    _, default = _run(binaries["ON"], slab, tmp_path / "default", steps=2000, run_extra=run,
                      sample_every=7)  # fmt: skip
    _, late = _run(
        binaries["ON"],
        slab,
        tmp_path / "late",
        steps=2000,
        sample_every=7,
        run_extra=run + "stop_rule = sample_after_max_time\n",
    )
    s_def, s_late = _summary(default), _summary(late)
    assert s_def["run_rc"] == s_late["run_rc"] == 0
    n_def, n_late = s_def["n_steps"], s_late["n_steps"]
    # Default: the first step whose clock reaches max_time ends the run.
    assert s_def["total_time_s"] >= t_max and n_def % 7 != 0
    # Late: keep going to the first multiple of sample_every past the horizon.
    assert n_late == -(-n_def // 7) * 7 and s_late["total_time_s"] >= t_max
    last = _frames(late / "trajkmc.xyz")[-1]
    assert _frame_step(last) == n_late
    assert float(last.splitlines()[1].split("time=")[1].split()[0]) >= t_max * (1 - 1e-9)
    # Same random stream: the default log is a prefix of the late one.
    assert (late / "pykmc.out").read_text().startswith((default / "pykmc.out").read_text())
    assert s_late["stop_rule"] == "sample_after_max_time" and "stop_rule" not in s_def


@pytest.mark.parametrize(
    ("tag", "run_extra", "sample_every", "message"),
    [
        ("no_horizon", "stop_rule = sample_after_max_time\n", 5, "needs run.sample_every"),
        ("no_sampling", "max_time_s = 1.0\nstop_rule = sample_after_max_time\n", 0, "needs"),
    ],
)
def test_stop_rule_einval(
    binaries: dict, slab: Path, tmp_path: Path, tag: str, run_extra: str, sample_every: int,
    message: str,
) -> None:  # fmt: skip
    """Checked before observe_open: the run fails and no observation file,
    not even an event_counts.csv header, is left behind."""
    proc, rep = _run(
        binaries["ON"], slab, tmp_path / tag, sample_every=sample_every, run_extra=run_extra,
        extra=OBSERVE_ALL.format(hz=1.0), status=1,
    )  # fmt: skip
    s = _summary(rep)
    assert s["run_rc"] == EINVAL and s["n_steps"] == 0
    assert message in proc.stderr
    assert not any((rep / f).exists() for f in OBS_FILES), list(rep.iterdir())


def test_unknown_stop_rule_fails_the_config_load(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    proc, rep = _run(
        binaries["ON"], slab, tmp_path / "run", run_extra="stop_rule = whenever\n",
        extra="[observe]\nevent_counts = 1\n", status=1, summary=False,
    )  # fmt: skip
    assert "run.stop_rule 'whenever'" in proc.stderr and "input_config_load failed" in proc.stderr
    assert not rep.exists()


@pytest.mark.parametrize(
    ("key", "value"),
    [
        ("event_counts", "yes"),
        ("event_counts", "1.0"),
        ("event_counts", "2"),
        ("event_counts", "-1"),
        ("event_counts", "1x"),
        ("event_counts", ""),
        ("fixed_clock_count", "-1"),
        ("fixed_clock_count", "18446744073709551616"),  # 2**64 wraps
        ("fixed_clock_count", "3.5"),
        ("fixed_clock_count", "3 4"),
        ("fixed_clock_count", "+3"),
        ("fixed_clock_hz", "abc"),
        ("fixed_clock_hz", "1.0x"),
        ("fixed_clock_hz", "1e999"),
        ("fixed_clock_hz", "inf"),
        ("fixed_clock_hz", "nan"),
        ("fixed_clock_hz", ""),
    ],
)
def test_bad_observe_value_fails_the_config_load(
    binaries: dict, slab: Path, tmp_path: Path, key: str, value: str
) -> None:
    """[observe] values parse strictly: -EINVAL from input_config_load, exit 1,
    nothing written (no replica folder at all)."""
    extra = f"[observe]\nevent_counts = 1\n{key} = {value}\n"
    proc, rep = _run(binaries["ON"], slab, tmp_path / "run", extra=extra, status=1, summary=False)
    assert f"observe.{key} = '{value}'" in proc.stderr, proc.stderr
    assert f"input_config_load failed: {EINVAL}" in proc.stderr
    assert not rep.exists()


@pytest.mark.parametrize(
    "extra",
    [
        "[observe]\nevent_counts = 0\nfixed_clock_count = 0\nfixed_clock_hz = 0\n",
        "[observe]\nevent_counts = 1\nfixed_clock_count = 2\nfixed_clock_hz = 1e3\n",
        "[observe]\nfixed_clock_count = 18446744073709551615\nfixed_clock_hz = 2.5e-1\n",
    ],
    ids=["zeros", "plain", "max-count"],
)
def test_good_observe_values_load(binaries: dict, slab: Path, tmp_path: Path, extra: str) -> None:
    _, rep = _run(binaries["ON"], slab, tmp_path / "run", steps=20, extra=extra)
    assert _summary(rep)["run_rc"] == 0


@pytest.mark.parametrize("key", ["event_count", "Event_counts", "fixed_clock", "fixed_clock_hz_"])
def test_unknown_observe_key_fails_the_config_load(
    binaries: dict, slab: Path, tmp_path: Path, key: str
) -> None:
    """A misspelt [observe] key would leave its stream off without a word, so
    an observe build rejects it (-EINVAL at load, exit 1, no replica folder).
    An OFF build warns about it and runs, as before."""
    extra = f"[observe]\nevent_counts = 1\n{key} = 1\n"
    proc, rep = _run(binaries["ON"], slab, tmp_path / "on", extra=extra, status=1, summary=False)
    assert f"unknown key 'observe.{key}'" in proc.stderr, proc.stderr
    assert f"input_config_load failed: {EINVAL}" in proc.stderr
    assert not rep.exists()
    proc, rep = _run(binaries["OFF"], slab, tmp_path / "off", steps=20, extra=extra)
    assert f"unknown key 'observe.{key}'" in proc.stderr
    assert _summary(rep)["run_rc"] == 0


def test_overlong_key_fails_the_config_load_of_an_observe_build(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    """set_key holds section.key in 128 bytes; one of 128+ characters returns
    -EINVAL. An observe build fails the load; an OFF build skips the key."""
    longest = "k" * (127 - len("physics."))  # physics.<key>: 127 characters, fits
    overlong = longest + "k"  # 128 characters
    for tag, key, on_status in (("fits", longest, 0), ("overlong", overlong, 1)):
        extra = f"{key} = 1\n"  # in [physics]
        proc, rep = _run(
            binaries["ON"], slab, tmp_path / f"on_{tag}", steps=20, extra=extra,
            status=on_status, summary=on_status == 0,
        )  # fmt: skip
        if on_status:
            assert f"rejected 'physics.{key}'" in proc.stderr, proc.stderr
            assert f"input_config_load failed: {EINVAL}" in proc.stderr
            assert not rep.exists()
        else:
            assert f"unknown key 'physics.{key}'" in proc.stderr
        _, rep = _run(binaries["OFF"], slab, tmp_path / f"off_{tag}", steps=20, extra=extra)
        assert _summary(rep)["run_rc"] == 0


def test_overlong_section_fails_the_config_load_of_an_observe_build(
    binaries: dict, slab: Path, tmp_path: Path
) -> None:
    """The section name buffer holds 63 characters. A longer one would be
    truncated into another, shorter section, so a section.key that cannot
    fit set_key's buffer would become a short unknown key that is only
    warned about. An observe build fails the load; an OFF build truncates
    and warns, as before."""
    key = "k" * 63  # <63 s>.<key> is 127 characters and fits; <64 s>.<key> is 128
    for tag, n, on_status in (("fits", 63, 0), ("overlong", 64, 1)):
        section = "s" * n
        extra = f"[{section}]\n{key} = 1\n"
        proc, rep = _run(
            binaries["ON"], slab, tmp_path / f"on_{tag}", steps=20, extra=extra,
            status=on_status, summary=on_status == 0,
        )  # fmt: skip
        if on_status:
            assert f"section name of {n} characters is too long" in proc.stderr, proc.stderr
            assert f"input_config_load failed: {EINVAL}" in proc.stderr
            assert "unknown key" not in proc.stderr
            assert not rep.exists()
        else:
            assert f"unknown key '{section}.{key}'" in proc.stderr
        proc, rep = _run(binaries["OFF"], slab, tmp_path / f"off_{tag}", steps=20, extra=extra)
        assert f"unknown key '{'s' * 63}.{key}'" in proc.stderr
        assert _summary(rep)["run_rc"] == 0


# ---------------------------------------------------------------------------
# Error paths
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("hz", ["0", "-2"])
def test_fixed_clock_needs_positive_hz(binaries: dict, slab: Path, tmp_path: Path, hz: str) -> None:
    extra = f"[observe]\nfixed_clock_count = 3\nfixed_clock_hz = {hz}\n"
    proc, rep = _run(binaries["ON"], slab, tmp_path / "run", extra=extra, status=1)
    s = _summary(rep)
    assert s["run_rc"] == EINVAL and s["n_steps"] == 0
    assert "fixed_clock_hz must be > 0" in proc.stderr
    assert not any((rep / f).exists() for f in OBS_FILES)


def test_unopenable_observation_file_is_eio(binaries: dict, slab: Path, tmp_path: Path) -> None:
    proc, rep = _run(
        binaries["ON"],
        slab,
        tmp_path / "run",
        extra="[observe]\nevent_counts = 1\n",
        prepare=lambda rep: (rep / "event_counts.csv").mkdir(),
        status=1,
    )
    s = _summary(rep)
    assert s["run_rc"] == EIO and s["n_steps"] == 0
    assert "cannot open the observation files" in proc.stderr


def _file_size_limit(limit: int):
    def preexec() -> None:
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)  # writes past the limit fail (EFBIG)
        resource.setrlimit(resource.RLIMIT_FSIZE, (limit, limit))

    return preexec


@pytest.mark.parametrize("stream", ["observation", "native"])
def test_failed_writes_are_eio(binaries: dict, slab: Path, tmp_path: Path, stream: str) -> None:
    """With a file-size limit a stream stops taking writes. Observation
    streams fail the run; while observing, so do trajkmc.xyz and pykmc.out
    (at the first sample whose flush fails)."""
    frame = len(
        _frames(_run(binaries["OFF"], slab, tmp_path / "probe", steps=1)[1] / "trajkmc.xyz")[0]
    )
    limit = 3 * frame
    if stream == "observation":
        # No native frames after t = 0; fixed-clock frames outgrow the limit.
        hz = _hz_for(binaries["OFF"], slab, tmp_path / "hz", 400)
        kw = {"sample_every": 0, "extra": OBSERVE_ALL.format(hz=hz)}
    else:
        kw = {"sample_every": 1, "extra": "[observe]\nevent_counts = 1\n"}
    _, rep = _run(
        binaries["ON"], slab, tmp_path / "run", preexec=_file_size_limit(limit), status=1, **kw
    )
    s = _summary(rep)
    assert s["run_rc"] == EIO
    assert 0 < s["n_steps"] < 400
    if stream == "observation":
        assert (rep / "fixed_clock.xyz").stat().st_size <= limit
    else:
        assert (rep / "trajkmc.xyz").stat().st_size <= limit


@pytest.mark.parametrize(
    ("flag", "extra"), [("OFF", ""), ("ON", ""), ("ON", "[observe]\nevent_counts = 0\n")]
)
def test_lost_native_output_is_eio_without_observing(
    binaries: dict, slab: Path, tmp_path: Path, flag: str, extra: str
) -> None:
    """Not observing (an OFF build, or an ON build with every key off),
    native streams are checked when kmc_run closes them: the run goes to its
    end, then reports -EIO and exits 1 instead of exiting 0 with a cut-short
    trajkmc.xyz."""
    frame = len(
        _frames(_run(binaries["OFF"], slab, tmp_path / "probe", steps=1)[1] / "trajkmc.xyz")[0]
    )
    limit = 3 * frame
    proc, rep = _run(
        binaries[flag], slab, tmp_path / "run", sample_every=1, extra=extra,
        preexec=_file_size_limit(limit), status=1,
    )  # fmt: skip
    s = _summary(rep)
    assert (s["run_rc"], s["n_steps"]) == (EIO, 400)
    assert "trajkmc.xyz failed" in proc.stderr
    assert f"replica_run failed: {EIO}" in proc.stderr
    assert (rep / "trajkmc.xyz").stat().st_size <= limit
    assert not any((rep / f).exists() for f in OBS_FILES)


@pytest.fixture(scope="module")
def trap_binaries(tmp_path_factory: pytest.TempPathFactory) -> dict[str, Path]:
    """ni_example from its committed proclist (hops only), OBSERVE OFF and ON."""
    root = tmp_path_factory.mktemp("observe_trap")
    tree = source_tree(root / "src", "ni_example", NI_EXAMPLE)
    out = {
        flag: build(tree, root / f"build_{flag}", f"-DPYLATKMC_OBSERVE={flag}", model="ni_example")
        for flag in ("OFF", "ON")
    }
    skip_unless_launchable(out["OFF"])
    return out


@pytest.fixture(scope="module")
def trap_binary(trap_binaries: dict[str, Path]) -> Path:
    return trap_binaries["ON"]


def _one_atom_slab(dst: Path) -> Path:
    """One atom on ni_example's empty lattice: it takes a step, then traps."""
    raw = (NI_EXAMPLE / "examples" / "slab_ni_1vac.kmcinit").read_bytes()
    sizes = [
        int(re.search(rb'"%s": *(\d+)' % key, raw)[1])
        for key in (b"n_sites", b"nn1_count", b"nn2_count")
    ]
    n_sites, species_at = sizes[0], len(raw) - sum(sizes)  # u8 species, then both families
    dst.write_bytes(raw[:species_at] + b"\1" + bytes(n_sites - 1) + raw[species_at + n_sites :])
    return dst


def _sizes(rep: Path) -> dict[str, int]:
    files = [*rep.iterdir(), rep.parent / "aggregate_summary.json"]
    return {f.name: f.stat().st_size for f in files}


@pytest.mark.parametrize(
    ("flag", "extra"),
    [("OFF", ""), ("ON", ""), ("ON", "[observe]\nevent_counts = 1\n")],
    ids=["off_build", "on_keys_off", "on_observing"],
)
def test_a_trap_does_not_hide_a_failed_native_write(
    trap_binaries: dict, tmp_path: Path, flag: str, extra: str
) -> None:
    """With no vacancy the run traps before its first step (run_rc -ENODATA,
    which exits 1). The file-size limit sits one byte below trajkmc.xyz's
    t = 0 frame, so that frame's flush fails at the end-of-run check, which
    must turn the trap into -EIO and exit 1, observing or not."""
    trap_binary = trap_binaries[flag]
    _, probe = _run(
        trap_binary, FULL_NI_SLAB, tmp_path / "probe", sample_every=0, extra=extra, status=1
    )
    assert (_summary(probe)["run_rc"], _summary(probe)["n_steps"]) == (ENODATA, 0)
    sizes = _sizes(probe)
    limit = sizes.pop("trajkmc.xyz") - 1
    assert max(sizes.values()) <= limit, sizes  # only the native frame is cut short
    proc, rep = _run(
        trap_binary, FULL_NI_SLAB, tmp_path / "run", sample_every=0, extra=extra,
        preexec=_file_size_limit(limit), status=1,
    )  # fmt: skip
    s = _summary(rep)
    assert (s["run_rc"], s["n_steps"]) == (EIO, 0)
    assert f"replica_run failed: {EIO}" in proc.stderr
    assert (rep / "trajkmc.xyz").stat().st_size == limit


def test_a_trap_does_not_hide_a_failed_observation_close(trap_binary: Path, tmp_path: Path) -> None:
    """One atom takes a step, then the run traps. The limit sits one byte below
    the final size of event_counts.csv, so only its "stop" row, written by
    observe_close, fails: the replica's run_rc must be -EIO, not -ENODATA.

    summary.json is always larger than event_counts.csv (its "observe" object
    repeats the channel names), so the limit cuts it short too, and that alone
    makes replica_run report -EIO. The exit status and that code therefore
    cannot show the close was propagated. replica.c prints a line only where
    observe_close's error replaces the trap's run_rc, before summary.json is
    written: that line is the evidence, with the -ENODATA it replaced."""
    slab = _one_atom_slab(tmp_path / "one_atom.kmcinit")
    extra = "[observe]\nevent_counts = 1\n"
    _, probe = _run(trap_binary, slab, tmp_path / "probe", sample_every=0, extra=extra, status=1)
    assert (_summary(probe)["run_rc"], _summary(probe)["n_steps"]) == (ENODATA, 1)
    sizes = _sizes(probe)
    limit = sizes["event_counts.csv"] - 1
    for name in ("trajkmc.xyz", "pykmc.out"):
        assert sizes[name] <= limit, sizes  # native streams are not cut short
    proc, rep = _run(
        trap_binary, slab, tmp_path / "run", sample_every=0, extra=extra,
        preexec=_file_size_limit(limit), status=1,
    )  # fmt: skip
    close_line = f"closing the observation files failed: run_rc {ENODATA} -> {EIO}"
    assert close_line in proc.stderr, proc.stderr
    assert proc.stderr.index(close_line) < proc.stderr.index("summary.json failed")
    assert f"replica_run failed: {EIO}" in proc.stderr, proc.stderr
    assert f"replica_run failed: {ENODATA}" not in proc.stderr
    assert (rep / "event_counts.csv").stat().st_size == limit
    for name in ("trajkmc.xyz", "pykmc.out"):
        assert (rep / name).read_bytes() == (probe / name).read_bytes()


@pytest.mark.parametrize(
    ("flag", "extra"),
    [("OFF", ""), ("ON", ""), ("ON", "[observe]\nevent_counts = 1\n")],
    ids=["off_build", "on_keys_off", "on_observing"],
)
def test_a_lost_summary_json_is_eio(
    trap_binaries: dict, tmp_path: Path, flag: str, extra: str
) -> None:
    """One atom takes a step, then the run traps (-ENODATA, exit 1). The
    limit sits one byte below summary.json's size (with an "observe" object
    when observing), above every native stream, so only summary.json is cut
    short: the replica must fail with -EIO, not pass as a trap."""
    trap_binary = trap_binaries[flag]
    slab = _one_atom_slab(tmp_path / "one_atom.kmcinit")
    _, probe = _run(trap_binary, slab, tmp_path / "probe", sample_every=0, extra=extra, status=1)
    assert (_summary(probe)["run_rc"], _summary(probe)["n_steps"]) == (ENODATA, 1)
    sizes = _sizes(probe)
    limit = sizes["summary.json"] - 1
    for name in (*NATIVE, *(f for f in OBS_FILES if f in sizes)):
        assert sizes[name] <= limit, sizes  # only summary.json (and the aggregate) is cut
    proc, rep = _run(
        trap_binary, slab, tmp_path / "run", sample_every=0, extra=extra,
        preexec=_file_size_limit(limit), status=1,
    )  # fmt: skip
    assert "summary.json failed" in proc.stderr, proc.stderr
    assert f"replica_run failed: {EIO}" in proc.stderr, proc.stderr
    assert f"replica_run failed: {ENODATA}" not in proc.stderr
    assert (rep / "summary.json").stat().st_size == limit
    for name in NATIVE:
        assert (rep / name).read_bytes() == (probe / name).read_bytes()


# ---------------------------------------------------------------------------
# observe.c through the ctypes driver
# ---------------------------------------------------------------------------


def _driver(tmp_path: Path, n_procs: int | None = None) -> ctypes.CDLL:
    if shutil.which("cc") is None:
        pytest.skip("cc not on PATH")
    model = _write_model(tmp_path / "model")
    n = len(_processes()) if n_procs is None else n_procs
    lib = tmp_path / f"libobsdrv{n}.{'dylib' if os.uname().sysname == 'Darwin' else 'so'}"
    cmd = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-O2", "-fPIC",
        "-shared", "-DPYLATKMC_OBSERVE", f"-DDRV_N_PROCS={n}",
        "-I", str(model / "generated"), "-I", str(CORE), "-I", str(IO),
        str(DRIVER), str(CORE / "observe.c"), str(IO / "xyz_writer.c"), "-lm", "-o", str(lib),
    ]  # fmt: skip
    res = subprocess.run(cmd, capture_output=True, text=True)
    assert res.returncode == 0, res.stderr
    d = ctypes.CDLL(str(lib))
    d.drv_open.argtypes = [ctypes.c_char_p, ctypes.c_uint64, ctypes.c_uint64, ctypes.c_double]
    d.drv_before.argtypes = [ctypes.c_double, ctypes.c_uint64, ctypes.c_double]
    d.drv_after.argtypes = [ctypes.c_int32]
    d.drv_set_species.argtypes = [ctypes.c_uint8]
    d.drv_close.argtypes = [ctypes.c_double, ctypes.c_uint64]
    d.drv_total.restype = ctypes.c_uint64
    return d


def test_driver_exact_tie_applies_the_event_first(tmp_path: Path) -> None:
    d = _driver(tmp_path)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 1, 3, 1.0) == 0  # targets 1, 2, 3 s
    assert d.drv_before(0.0, 0, 1.0) == 0  # next event exactly at t = 1: no row
    assert (out / "fixed_clock.csv").read_text().count("\n") == 1  # header only
    assert d.drv_after(0) == 0
    assert d.drv_before(1.0, 1, 2.5) == 0  # t = 1 (post-event) and t = 2
    assert d.drv_after(1) == 0
    assert d.drv_close(2.5, 2) == 0
    _, rows = _rows(out / "fixed_clock.csv")
    assert rows == [["1", "1", "1", "2.5"], ["2", "1", "1", "2.5"]]
    _, counts = _rows(out / "event_counts.csv")
    assert [r[:4] for r in counts] == [
        ["fixed", "1", "1", "1"],
        ["fixed", "2", "1", "1"],
        ["stop", "2.5", "2", "2.5"],
    ]
    assert [sum(map(int, r[4:])) for r in counts] == [1, 1, 2]
    assert len(_frames(out / "fixed_clock.xyz")) == 2


def test_driver_rejected_draws_write_nothing(tmp_path: Path) -> None:
    """Three draws in one step (two rejected): the snapshots are written once,
    from the pre-event state, with the accepted (last) draw's time."""
    d = _driver(tmp_path)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 1, 3, 1.0) == 0  # targets 1, 2, 3 s
    assert d.drv_before(0.0, 0, 0.5) == 0  # draw 1 (rejected): no target due
    assert d.drv_before(0.0, 0, 1.5) == 0  # draw 2 (rejected): target 1 due
    assert d.drv_before(0.0, 0, 2.5) == 0  # draw 3: accepted
    assert (out / "fixed_clock.csv").read_text().count("\n") == 1  # nothing yet
    d.drv_set_species(2)  # the event changes the atom
    assert d.drv_after(0) == 0
    assert d.drv_close(2.5, 1) == 0
    _, rows = _rows(out / "fixed_clock.csv")
    assert rows == [["1", "0", "0", "2.5"], ["2", "0", "0", "2.5"]]
    frames = _frames(out / "fixed_clock.xyz")
    assert len(frames) == 2 and all("step=0" in f for f in frames)
    assert {f.splitlines()[2].split()[0] for f in frames} == {"Ni"}  # pre-event species 1
    _, counts = _rows(out / "event_counts.csv")
    assert [r[0] for r in counts] == ["fixed", "fixed", "stop"]
    assert [sum(map(int, r[4:])) for r in counts] == [0, 0, 1]  # pre-event counts


def test_driver_trap_after_rejections_writes_no_snapshot(tmp_path: Path) -> None:
    d = _driver(tmp_path)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 1, 3, 1.0) == 0
    assert d.drv_before(0.0, 0, 1.5) == 0  # rejected, then the table is empty
    assert d.drv_close(0.0, 0) == 0
    assert (out / "fixed_clock.csv").read_text().count("\n") == 1
    assert (out / "fixed_clock.xyz").read_text() == ""
    _, counts = _rows(out / "event_counts.csv")
    assert [r[0] for r in counts] == ["stop"]


def test_driver_passed_target_is_erange(tmp_path: Path) -> None:
    d = _driver(tmp_path)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 0, 2, 1.0) == 0
    assert d.drv_before(1.5, 0, 3.0) == ERANGE  # target 1 s lies before the state
    assert d.drv_close(1.5, 0) == 0


def test_driver_counts_and_bounds(tmp_path: Path) -> None:
    d = _driver(tmp_path)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 1, 0, 0.0) == 0
    n = len(_processes())
    for p in range(n):
        assert d.drv_after(p) == 0
    assert d.drv_after(n) == EINVAL and d.drv_after(-1) == EINVAL
    assert d.drv_total() == n
    assert d.drv_close(1.0, n) == 0
    names, proc_channel = _channels()
    header, rows = _rows(out / "event_counts.csv")
    assert header[4:] == names
    assert [int(c) for c in rows[-1][4:]] == [proc_channel.count(c) for c in range(len(names))]


def test_driver_nothing_enabled_opens_nothing(tmp_path: Path) -> None:
    d = _driver(tmp_path)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 0, 0, 7.0) == 0
    assert not d.drv_is_open()
    assert d.drv_before(5.0, 3, 6.0) == 0 and d.drv_after(0) == 0
    assert d.drv_close(6.0, 3) == 0
    assert list(out.iterdir()) == []


def test_driver_stale_channel_table_is_einval(tmp_path: Path) -> None:
    d = _driver(tmp_path, n_procs=len(_processes()) + 1)
    out = tmp_path / "out"
    out.mkdir()
    assert d.drv_open(str(out).encode(), 1, 0, 0.0) == EINVAL
    assert list(out.iterdir()) == []
