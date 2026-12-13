"""A replica that fails must not be reported as a success.

Builds `ni_example` from its committed proclist and launches it as a singleton
and under the mpirun it was built with. Each failure test reuses the output
folder of a successful run, so a stale summary would show. A shell wrapper gives
each rank its own input file, which lets one chosen rank fail.

  * setup failure: counted in n_failed, no summary left for that replica, every
    rank exits non-zero;
  * startup failure (no argument, input file, output folder) on one rank: every
    rank exits non-zero, none hangs, no replica runs;
  * failure inside kmc_run other than a trap: exit non-zero;
  * completion exits 0; a trap (-ENODATA) exits 1; both write summaries;
  * aggregate_summary.json that cannot be written: every rank exits 1.

Skipped without cmake or MPI. Without a usable mpirun only the singleton cases run.
"""

from __future__ import annotations

import errno
import json
import re
import shutil
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
MODELS = REPO_ROOT / "models"
GOOD_SLAB = MODELS / "ni_example" / "examples" / "slab_ni_1vac.kmcinit"
TRAP_SLAB = MODELS / "ni_dissolution_demo" / "examples" / "slab_ni_0vac.kmcinit"  # no vacancy
TIMEOUT_S = 60


class _Job:
    """One output folder, plus an input file per kind of outcome."""

    def __init__(self, binary: Path, mpirun: str, work: Path) -> None:
        self.binary, self.mpirun, self.work = binary, mpirun, work
        self.out = work / "out"

        # Loads, then fails in lattice_build_coord_table (nn_dist = 0).
        raw = GOOD_SLAB.read_bytes()
        found = re.search(rb'"nn_dist": *([0-9.]+)', raw)
        assert found
        (work / "bad_lattice.kmcinit").write_bytes(
            raw[: found.start(1)] + b"0".ljust(len(found[1])) + raw[found.end(1) :]
        )
        (work / "truncated.kmcinit").write_bytes(raw[:400])  # loads no payload

        # One atom on an empty lattice: it takes a step, then nothing is left to do.
        sizes = [
            int(re.search(rb'"%s": *(\d+)' % key, raw)[1])
            for key in (b"n_sites", b"nn1_count", b"nn2_count")
        ]
        n_sites, species_at = sizes[0], len(raw) - sum(sizes)  # u8 species, then both families
        (work / "late_trap.kmcinit").write_bytes(
            raw[:species_at] + b"\1" + bytes(n_sites - 1) + raw[species_at + n_sites :]
        )
        slabs = {
            "good": GOOD_SLAB,
            "trap": TRAP_SLAB,
            "missing": work / "absent.kmcinit",
            "bad_lattice": work / "bad_lattice.kmcinit",
            "truncated": work / "truncated.kmcinit",
            "late_trap": work / "late_trap.kmcinit",
        }
        for name, slab in slabs.items():
            (work / f"{name}.ini").write_text(
                "[run]\nmax_steps = 200\nsample_every = 50\nbase_seed = 7\n"
                f"[paths]\ninitconfig_path = {slab}\noutput_root = out\n"
                "[physics]\ntemperature_K = 500.0\n"
            )

    def run(self, *kinds: str, launcher: bool = True) -> tuple[int, list[int], str]:
        """Launch one rank per kind; return (job status, each rank's status, stderr).

        The kind "no_argument" launches that rank with no input file named.
        Under mpirun a shell records each rank's status and itself exits 0, so
        that the launcher does not kill the ranks that have yet to exit. The job
        status is then the highest rank status.
        """
        inputs = ["" if kind == "no_argument" else f"{kind}.ini" for kind in kinds]
        if not launcher:
            (input_file,) = inputs
            args = [input_file] if input_file else []
            rc, err = self._spawn([str(self.binary), *args])
            return rc, [rc], err
        if not self.mpirun:
            pytest.skip("no mpirun that can launch here")
        records = [self.work / f"status{i}" for i in range(len(kinds))]
        for record in records:
            record.unlink(missing_ok=True)

        # Use one application context. With MCA file settings, PMIx 5.0.9 can
        # crash in setup_fork before launching colon-separated applications.
        # Pass filenames as positional arguments, with "" meaning no argument.
        wrapper = """
            rank=${OMPI_COMM_WORLD_RANK:-${PMI_RANK:-${PMIX_RANK:?}}}
            shift "$rank"
            if [ -n "$1" ]; then "$0" "$1"; else "$0"; fi
            echo $? > "status$rank"
        """
        cmd = [
            self.mpirun,
            "--oversubscribe",
            "-n",
            str(len(kinds)),
            "sh",
            "-c",
            wrapper,
            str(self.binary),
            *inputs,
        ]
        rc, err = self._spawn(cmd)
        assert rc == 0, err
        statuses = [int(r.read_text()) for r in records]
        return max(statuses), statuses, err

    def _spawn(self, cmd: list[str]) -> tuple[int, str]:
        proc = subprocess.Popen(
            cmd,
            cwd=self.work,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            _, err = proc.communicate(timeout=TIMEOUT_S)
        except subprocess.TimeoutExpired:
            proc.terminate()  # mpirun takes its ranks down with it
            try:
                proc.communicate(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.communicate()
            pytest.fail(f"job hung: {cmd}")
        return proc.returncode, err

    def summary(self, rank: int) -> Path:
        return self.out / f"replica_{rank:04d}" / "summary.json"

    def aggregate(self) -> dict:
        return json.loads((self.out / "aggregate_summary.json").read_text())


@pytest.fixture(scope="module")
def built(tmp_path_factory: pytest.TempPathFactory) -> tuple[Path, str]:
    if shutil.which("cmake") is None:
        pytest.skip("cmake not on PATH")
    build_dir = tmp_path_factory.mktemp("build_failure_exit")
    cfg = subprocess.run(
        ["cmake", "-B", str(build_dir), "-S", str(REPO_ROOT), "-DMODEL=ni_example"],
        capture_output=True,
        text=True,
    )
    if cfg.returncode != 0:
        if "MPI" in cfg.stderr:
            pytest.skip(f"MPI not available: {cfg.stderr[:200]}")
        raise AssertionError(f"cmake configure failed:\n{cfg.stdout}\n{cfg.stderr}")
    bld = subprocess.run(
        ["cmake", "--build", str(build_dir), "-j", "4"], capture_output=True, text=True
    )
    assert bld.returncode == 0, f"cmake build failed:\n{bld.stdout}\n{bld.stderr}"

    cache = (build_dir / "CMakeCache.txt").read_text()
    found = re.search(r"^MPIEXEC_EXECUTABLE:\w+=(.+)$", cache, re.MULTILINE)
    binary = build_dir / "pylatkmc_ni_example"
    assert binary.is_file(), binary
    # Canaries: given an absent input file, the binary starts MPI and reports the failed
    # load, which it prints only after MPI_Init returns. Its status (the tests judge it)
    # must be its own: 1, or 0 if a regression lets startup failures pass.
    absent = str(build_dir / "absent.ini")
    if not _starts_mpi([str(binary), absent]):
        pytest.skip("the binary cannot start MPI here")
    mpirun = ""
    launch = [found[1], "--oversubscribe", "-n", "2"] if found else []
    # mpirun itself exits 1 when it refuses to launch (as root, say), so it must launch `true`.
    if (
        found
        and _starts_mpi([*launch, "true"], (0,), "")
        and _starts_mpi([*launch, str(binary), absent])
    ):
        mpirun = found[1]
    return binary, mpirun


def _starts_mpi(
    cmd: list[str], ok: tuple[int, ...] = (0, 1), says: str = "input_config_load failed"
) -> bool:
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=TIMEOUT_S)
    except (OSError, subprocess.TimeoutExpired):
        return False
    return proc.returncode in ok and says in proc.stderr


@pytest.fixture
def job(built: tuple[Path, str], tmp_path: Path) -> _Job:
    return _Job(*built, tmp_path)


@pytest.mark.parametrize(
    ("kinds", "launcher"),
    [
        (("missing",), False),
        (("bad_lattice",), False),
        (("truncated",), False),
        (("missing",), True),
        (("missing", "missing", "missing"), True),
        (("missing", "good", "good"), True),
        (("good", "missing", "good"), True),
        (("good", "good", "bad_lattice"), True),
        (("trap", "missing"), True),
    ],
    ids=[
        "singleton-missing",
        "singleton-bad-lattice",
        "singleton-truncated",
        "one-rank",
        "all-ranks",
        "first-rank",
        "middle-rank",
        "last-rank",
        "beside-a-trap",
    ],
)
def test_setup_failure_in_a_reused_folder_fails_the_run(
    job: _Job, kinds: tuple[str, ...], launcher: bool
) -> None:
    assert job.run(*["good"] * len(kinds), launcher=launcher)[0] == 0

    rc, statuses, err = job.run(*kinds, launcher=launcher)

    expected = {
        "good": 0,
        "trap": -errno.ENODATA,
        "missing": -errno.ENOENT,
        "bad_lattice": -errno.EINVAL,
        "truncated": -errno.EPROTO,
    }
    agg = job.aggregate()
    assert [r["run_rc"] for r in agg["replicas"]] == [expected[k] for k in kinds], err
    assert agg["n_failed"] == sum(k != "good" for k in kinds)
    assert agg["n_success"] == kinds.count("good")
    for rank, kind in enumerate(kinds):
        if kind not in ("good", "trap"):
            assert not job.summary(rank).exists(), f"rank {rank} kept a stale summary"
        else:
            assert json.loads(job.summary(rank).read_text())["run_rc"] == expected[kind]
    assert rc != 0, err
    assert all(statuses), f"a rank exited 0: {statuses}"


@pytest.mark.parametrize("failing_rank", [0, 1])
@pytest.mark.parametrize("cause", ["no_argument", "input_file", "output_folder"])
def test_startup_failure_on_one_rank_fails_every_rank(
    job: _Job, failing_rank: int, cause: str
) -> None:
    assert job.run("good", "good")[0] == 0
    kinds = ["good", "good"]
    if cause == "no_argument":
        kinds[failing_rank] = "no_argument"
    elif cause == "input_file":
        kinds[failing_rank] = "no_such_input"
    else:
        replica_dir = job.summary(failing_rank).parent
        shutil.rmtree(replica_dir)
        replica_dir.write_text("a file where the replica folder belongs")

    _, statuses, err = job.run(*kinds)

    assert all(statuses), f"a rank exited 0: {statuses}\n{err}"
    if cause == "no_argument":
        assert statuses == [2, 2], err  # the usage status
    healthy = 1 - failing_rank
    assert not job.summary(healthy).exists(), "stale summary on the healthy rank"
    if cause == "output_folder" or failing_rank != 0:  # rank 0 knew the output folder
        assert not (job.out / "aggregate_summary.json").exists(), "stale aggregate"


def test_unremovable_aggregate_still_removes_every_summary(job: _Job) -> None:
    assert job.run("good", "good")[0] == 0
    aggregate = job.out / "aggregate_summary.json"
    aggregate.unlink()
    aggregate.mkdir()

    _, statuses, err = job.run("good", "good")

    assert all(statuses), f"a rank exited 0: {statuses}\n{err}"
    for rank in (0, 1):
        assert not job.summary(rank).exists(), f"rank {rank} kept a stale summary"


@pytest.mark.parametrize("launcher", [False, True], ids=["singleton", "mpi"])
def test_unwritable_aggregate_fails_the_run(job: _Job, launcher: bool) -> None:
    """The replicas complete, but rank 0 cannot create aggregate_summary.json."""
    kinds = ("good",) if not launcher else ("good", "good")
    assert job.run(*kinds, launcher=launcher)[0] == 0
    (job.out / "aggregate_summary.json").unlink()
    job.out.chmod(0o555)  # the replica folders exist and stay writable
    try:
        if (job.out / "probe").exists() or _can_create(job.out / "probe"):
            pytest.skip("a read-only folder is still writable here (root?)")
        rc, statuses, err = job.run(*kinds, launcher=launcher)
    finally:
        job.out.chmod(0o755)

    assert "replica_aggregate failed" in err, err
    assert rc == 1 and statuses == [1] * len(kinds), f"{statuses}\n{err}"
    for rank in range(len(kinds)):
        assert json.loads(job.summary(rank).read_text())["run_rc"] == 0
    assert not (job.out / "aggregate_summary.json").exists()


def _can_create(path: Path) -> bool:
    try:
        path.touch()
    except PermissionError:
        return False
    path.unlink()
    return True


def test_folder_as_input_fails_before_touching_outputs(job: _Job) -> None:
    (job.work / "folder.ini").mkdir()  # opens, but cannot be read

    rc, _, err = job.run("folder", launcher=False)

    assert rc != 0, err
    assert not (job.work / "output").exists(), "used the default output folder"


def test_failure_inside_kmc_run_fails_the_run(job: _Job) -> None:
    (job.out / "replica_0000" / "trajkmc.xyz").mkdir(parents=True)  # cannot be opened

    rc, _, err = job.run("good", launcher=False)

    assert rc != 0, err
    assert job.aggregate()["n_failed"] == 1


@pytest.mark.parametrize(
    ("kinds", "launcher"),
    [
        (("good",), False),
        (("good", "good"), True),
        (("trap",), False),
        (("late_trap",), False),
        (("trap", "trap"), True),
        (("good", "trap"), True),
    ],
    ids=["completes", "completes-mpi", "traps", "traps-late", "traps-mpi", "completes-and-traps"],
)
def test_only_completion_exits_zero(job: _Job, kinds: tuple[str, ...], launcher: bool) -> None:
    rc, statuses, err = job.run(*kinds, launcher=launcher)

    expected = int(any(kind != "good" for kind in kinds))
    assert rc == expected and statuses == [expected] * len(kinds), err
    for rank, kind in enumerate(kinds):
        summary = json.loads(job.summary(rank).read_text())
        assert summary["run_rc"] == (0 if kind == "good" else -errno.ENODATA)
        if kind == "late_trap":
            assert summary["n_steps"] > 0
        for name in ("trajkmc.xyz", "pykmc.out"):
            assert job.summary(rank).with_name(name).is_file(), f"rank {rank} lost {name}"
    assert job.aggregate()["n_failed"] == sum(kind != "good" for kind in kinds)
