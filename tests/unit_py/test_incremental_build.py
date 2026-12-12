"""Compile gate for the PYLATKMC_INCREMENTAL CMake option and its provenance.

* Off (the default) the binary is sha256-identical to the off-build of a
  base commit: PYLATKMC_SHA_BASE, or else OFF_BASE, the last commit that
  changed the off runtime. The base's build inputs must differ from this
  checkout's, so the test proves the changes since it compile out. OFF_BASE
  is None on a commit that itself changes the off runtime: nothing earlier
  builds the same program, so the comparison skips there.
* On, the binary differs, summary.json and aggregate_summary.json end with
  `rebuild_mode` and `build_hash`, and BUILD-MANIFEST.txt records the build.
* An on-build with no hash and no git checkout fails at configure.

Every build uses the committed B1 fixture proclist in a temporary tree. The
runs are one step long: the first step is a full rebuild in both modes, so
every output except the appended keys must match.
"""

from __future__ import annotations

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

from ._incremental_helpers import (
    B1,
    FIXTURES,
    REPO_ROOT,
    TEST_HASH,
    build,
    configure,
    install_model,
    make_slab,
    run_kmc,
    skip_unless_launchable,
    source_tree,
)

ON = "-DPYLATKMC_INCREMENTAL=ON"
OFF = "-DPYLATKMC_INCREMENTAL=OFF"
# The commit whose off-build this checkout's must equal: the last commit that
# changed the incremental-OFF runtime on purpose. A commit that changes it
# sets OFF_BASE = None, since no earlier commit builds its program (the test
# then skips), and a later commit pins OFF_BASE to it. Never pin a commit with
# this checkout's build inputs (the test would compare a tree with itself).
#   892652a  the hop-gate line before the incremental package (SK_detached_
#            removal's tip f1d7fcd plus the T10 warning fix): the package
#            compiled out to exactly that program until Step 2.
#   c204b34  Step 2: failed replicas exit 1 (main.c, replica.c, kmc.c,
#            config_reader.c).
#   b77bc9a  apply_event stays off the stub site (kmc.c).
#   3372100  Step 3: a rejected event is removed and the step redrawn, dt sums
#            every draw's wait (kmc.c, kmc.h, state.h, state_actions.c), and
#            incremental builds replay the rejection (compiled out when off).
#   01bf0e8  physics.max_dissolution_events saturates instead of wrapping
#            (replica.c, initconfig.c). The commits after it (dissolution rate
#            law, observe hooks) change no build input the off-build compiles in,
#            so from the observe commit on this compares two different trees.
#   dcb3aed  lost native output and a lost summary.json are -EIO in every
#            build (xyz_writer.c, pykmc_out.c, kmc.c, replica.c).
#   37720a8  pykmc.out's k_event is the selection rate, override included
#            (kmc.c). The commits after it change only OBSERVE-only code,
#            Python and fixtures, so the off-build is that program.
#   57cf96c  Integer process tickets and a strictly advancing event clock.
OFF_BASE: str | None = "d1384b06bdf96cd3b14e12cadcbf13348e43cde3"
BUILD_INPUTS = ("CMakeLists.txt", "runtime")


def _sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _git(*args: str, cwd: Path = REPO_ROOT) -> subprocess.CompletedProcess:
    return subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True)


@pytest.fixture(scope="module")
def tree(tmp_path_factory: pytest.TempPathFactory) -> Path:
    return source_tree(tmp_path_factory.mktemp("incremental_src"))


@pytest.fixture(scope="module")
def off_binary(tree: Path, tmp_path_factory: pytest.TempPathFactory) -> Path:
    return build(tree, tmp_path_factory.mktemp("build_off"))


@pytest.fixture(scope="module")
def on_binary(tree: Path, tmp_path_factory: pytest.TempPathFactory) -> Path:
    return build(
        tree, tmp_path_factory.mktemp("build_on"), ON, f"-DPYLATKMC_BUILD_HASH={TEST_HASH}"
    )


def _sha_base(repo: Path, explicit: str | None) -> str:
    """The commit whose off-build this checkout's must equal.

    It may contain the incremental package: base_binary builds it with the
    package off. Its build inputs must differ from the working tree's, or
    there is nothing to compare.
    """
    if not explicit and OFF_BASE is None:
        pytest.skip(
            "OFF_BASE is None: this commit changes the off runtime, so no earlier "
            "commit builds the same program; set PYLATKMC_SHA_BASE to compare anyway"
        )
    base = explicit or OFF_BASE
    assert base is not None
    if _git("cat-file", "-e", f"{base}^{{commit}}", cwd=repo).returncode != 0:
        if explicit:
            pytest.fail(f"PYLATKMC_SHA_BASE={explicit} is not a commit in this checkout")
        pytest.skip(f"no base: {OFF_BASE} is not in this clone; set PYLATKMC_SHA_BASE")
    diff = _git("diff", "--quiet", base, "--", *BUILD_INPUTS, cwd=repo).returncode
    if diff == 0:
        if explicit:
            pytest.fail(
                f"PYLATKMC_SHA_BASE={explicit} has this checkout's build inputs, so the "
                "test would compare a tree with itself: name an earlier commit"
            )
        # The off runtime changed at OFF_BASE and nothing has changed since:
        # no commit before this one builds the same program from other inputs.
        pytest.skip(f"no build input has changed since OFF_BASE {base[:7]}: nothing to compare")
    if diff != 1:
        pytest.fail(f"git diff {base} failed")
    return base


@pytest.fixture(scope="module")
def base_binary(tmp_path_factory: pytest.TempPathFactory) -> Path:
    if shutil.which("git") is None or _git("rev-parse", "--git-dir").returncode != 0:
        pytest.skip("not a git checkout")
    base = _sha_base(REPO_ROOT, os.environ.get("PYLATKMC_SHA_BASE"))
    src = tmp_path_factory.mktemp("base_src")
    archive = subprocess.run(
        ["git", "archive", base, *BUILD_INPUTS], cwd=REPO_ROOT, capture_output=True
    )
    assert archive.returncode == 0, archive.stderr
    subprocess.run(["tar", "-xf", "-", "-C", str(src)], input=archive.stdout, check=True)
    install_model(src)
    # A base with the package is built with it off; one without has no option.
    cmake = (src / "CMakeLists.txt").read_text()
    has_option = re.search(r"^\s*(?i:option)\s*\(\s*PYLATKMC_INCREMENTAL\b", cmake, re.M)
    return build(src, tmp_path_factory.mktemp("build_base"), *([OFF] if has_option else []))


def test_off_build_is_sha256_identical_to_base(off_binary: Path, base_binary: Path) -> None:
    assert _sha256(off_binary) == _sha256(base_binary)


def test_default_build_matches_explicit_observe_off(
    tree: Path, tmp_path: Path, off_binary: Path
) -> None:
    explicit = build(tree, tmp_path / "explicit_off", "-DPYLATKMC_OBSERVE=OFF")
    assert _sha256(off_binary) == _sha256(explicit)


def test_off_build_writes_no_provenance(off_binary: Path) -> None:
    assert not (off_binary.parent / "BUILD-MANIFEST.txt").exists()


def test_on_build_differs_and_writes_manifest(off_binary: Path, on_binary: Path) -> None:
    assert _sha256(on_binary) != _sha256(off_binary)
    manifest = (on_binary.parent / "BUILD-MANIFEST.txt").read_text().splitlines()
    assert f"commit: {TEST_HASH}" in manifest
    assert f"model: {B1}" in manifest
    assert "PYLATKMC_INCREMENTAL: ON" in manifest
    assert "CMAKE_BUILD_TYPE: Release" in manifest
    assert "REQUIRE_GENERATED: ON" in manifest
    assert f"binary_sha256: {_sha256(on_binary)}" in manifest
    generated = FIXTURES / B1 / "generated"
    for name in ("c", "h"):
        sha = _sha256(generated / f"proclist.{name}")
        assert f"proclist_{name}_sha256: {sha}" in manifest


def test_summaries_differ_only_by_the_appended_keys(
    off_binary: Path, on_binary: Path, tmp_path: Path
) -> None:
    slab = make_slab(tmp_path / "slab.kmcinit")
    skip_unless_launchable(off_binary)
    off_proc, off = run_kmc(off_binary, slab, tmp_path / "off", steps=1)
    assert off_proc.returncode == 0, off_proc.stderr
    on_proc, on = run_kmc(on_binary, slab, tmp_path / "on", steps=1)
    assert on_proc.returncode == 0, on_proc.stderr

    appended = f',\n  "rebuild_mode": "incremental",\n  "build_hash": "{TEST_HASH}"\n}}\n'
    for name in ("replica_0000/summary.json", "aggregate_summary.json"):
        plain = (off / name).read_text()
        assert plain.endswith("\n}\n")
        assert (on / name).read_text() == plain.removesuffix("\n}\n") + appended, name
        assert json.loads((on / name).read_text())["rebuild_mode"] == "incremental"
        assert "rebuild_mode" not in plain
    for name in ("replica_0000/pykmc.out", "replica_0000/trajkmc.xyz"):
        assert (on / name).read_bytes() == (off / name).read_bytes(), name


def test_replay_order_build_reproduces_seeded_outputs(
    tree: Path, off_binary: Path, tmp_path: Path
) -> None:
    option = "-DPYLATKMC_REPLAY_ORDER=ON"
    refused = configure(tree, tmp_path / "invalid", option)
    assert refused.returncode != 0 and "PYLATKMC_REPLAY_ORDER needs" in refused.stderr
    out = tmp_path / "build"
    ordered = build(tree, out, ON, option, f"-DPYLATKMC_BUILD_HASH={TEST_HASH}")
    assert "PYLATKMC_REPLAY_ORDER: ON" in (out / "BUILD-MANIFEST.txt").read_text().splitlines()
    skip_unless_launchable(off_binary)
    slab = make_slab(tmp_path / "slab.kmcinit")
    ref_proc, ref = run_kmc(off_binary, slab, tmp_path / "full", steps=150, removal_every=1)
    replay_proc, replay = run_kmc(ordered, slab, tmp_path / "replay", steps=150, removal_every=1)
    assert ref_proc.returncode == replay_proc.returncode == 0
    summary = json.loads((replay / "replica_0000/summary.json").read_text())
    assert (summary["n_steps"], summary["run_rc"]) == (150, 0)
    for name in ("replica_0000/summary.json", "aggregate_summary.json"):
        got = json.loads((replay / name).read_text())
        assert got.pop("rebuild_mode") == "incremental_replay_order"
        assert got.pop("build_hash") == TEST_HASH
        assert got == json.loads((ref / name).read_text())
    for name in ("replica_0000/pykmc.out", "replica_0000/trajkmc.xyz"):
        assert (replay / name).read_bytes() == (ref / name).read_bytes()


def test_on_build_without_hash_or_git_fails_at_configure(tree: Path, tmp_path: Path) -> None:
    res = configure(tree, tmp_path / "build", ON)
    assert res.returncode != 0
    assert "PYLATKMC_BUILD_HASH" in res.stderr


def test_build_hash_is_git_head_and_follows_edits(tmp_path: Path) -> None:
    if shutil.which("git") is None:
        pytest.skip("git not on PATH")
    src = source_tree(tmp_path / "src")
    identity = ("-c", "user.name=test", "-c", "user.email=test@localhost")
    no_hooks = ("-c", "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null")
    for args in (("init", "-q"), ("add", "-A"), ("commit", "-q", "-m", "tree")):
        res = _git(*identity, *no_hooks, *args, cwd=src)
        assert res.returncode == 0, res.stderr
    head = _git("rev-parse", "HEAD", cwd=src).stdout.strip()

    out = tmp_path / "build"
    build(src, out, ON)
    assert f"commit: {head}\n" in (out / "BUILD-MANIFEST.txt").read_text()

    # A build with no configure step in between must not keep a stale clean hash.
    with (src / "runtime" / "src" / "main.c").open("a") as fh:
        fh.write("/* edited */\n")
    res = subprocess.run(["cmake", "--build", str(out)], capture_output=True, text=True)
    assert res.returncode == 0, res.stderr
    assert re.search(rf"^commit: {head}-dirty$", (out / "BUILD-MANIFEST.txt").read_text(), re.M)


def test_untracked_source_is_dirty_whatever_git_shows(tmp_path: Path) -> None:
    """status.showUntrackedFiles=no must not hide a file that the glob compiles."""
    if shutil.which("git") is None:
        pytest.skip("git not on PATH")
    src = source_tree(tmp_path / "src")
    identity = ("-c", "user.name=test", "-c", "user.email=test@localhost")
    no_hooks = ("-c", "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null")
    for args in (("init", "-q"), ("add", "-A"), ("commit", "-q", "-m", "tree")):
        assert _git(*identity, *no_hooks, *args, cwd=src).returncode == 0
    assert _git("config", "status.showUntrackedFiles", "no", cwd=src).returncode == 0
    (src / "runtime" / "src" / "core" / "extra.c").write_text("typedef int extra_t;\n")
    assert configure(src, tmp_path / "build", ON).returncode == 0
    header = tmp_path / "build" / "incremental" / "pylatkmc_build_info.h"
    assert '-dirty"' in header.read_text()


def test_manifest_follows_an_option_change(tree: Path, tmp_path: Path) -> None:
    out = tmp_path / "build"
    on = (ON, f"-DPYLATKMC_BUILD_HASH={TEST_HASH}")
    build(tree, out, *on)
    binary = build(tree, out, *on, "-DREQUIRE_GENERATED=OFF", "-DPYLATKMC_ORACLE_EVERY=5")
    manifest = (out / "BUILD-MANIFEST.txt").read_text()
    assert "REQUIRE_GENERATED: OFF\n" in manifest
    assert "PYLATKMC_ORACLE_EVERY: 5\n" in manifest
    assert f"binary_sha256: {_sha256(binary)}\n" in manifest


def test_manifest_records_flags_verbatim(tree: Path, tmp_path: Path) -> None:
    flags = r"-DPYLATKMC_TEST_NOTE=a\\b"
    out = tmp_path / "build"
    build(tree, out, ON, f"-DPYLATKMC_BUILD_HASH={TEST_HASH}", f"-DCMAKE_C_FLAGS={flags}")
    assert f"CMAKE_C_FLAGS: {flags}\n" in (out / "BUILD-MANIFEST.txt").read_text()


def test_manifest_records_config_and_linker_flags_and_mpi(tree: Path, tmp_path: Path) -> None:
    out = tmp_path / "build"
    link = f"-L{tmp_path}"
    build(
        tree,
        out,
        ON,
        f"-DPYLATKMC_BUILD_HASH={TEST_HASH}",
        "-DCMAKE_C_FLAGS_RELEASE=-O1 -DNDEBUG",
        f"-DCMAKE_EXE_LINKER_FLAGS={link}",
    )
    manifest = (out / "BUILD-MANIFEST.txt").read_text().splitlines()
    assert "CMAKE_C_FLAGS_RELEASE: -O1 -DNDEBUG" in manifest
    assert f"CMAKE_EXE_LINKER_FLAGS: {link}" in manifest
    cache = (out / "CMakeCache.txt").read_text()
    mpi = re.search(r"^MPI_C_COMPILER:\w+=(.*)$", cache, re.M).group(1)
    assert mpi and f"MPI_C_COMPILER: {mpi}" in manifest


def test_manifest_records_compiler_and_target_options(
    tree: Path, on_binary: Path, tmp_path: Path
) -> None:
    def settings(binary: Path) -> dict[str, str]:
        lines = (binary.parent / "BUILD-MANIFEST.txt").read_text().splitlines()
        return dict(line.split(": ", 1) for line in lines)

    default = settings(on_binary)
    assert default["CMAKE_C_COMPILER_ID"]
    assert default["CMAKE_C_COMPILER_VERSION"]
    options = default["pylatkmc_lib COMPILE_OPTIONS"].split()
    assert "-O3" in options and "-march=native" in options

    overrides = (("CMAKE_INTERPROCEDURAL_OPTIMIZATION", "ON"), ("MPI_C_COMPILE_OPTIONS", "-O0"))
    for key, value in overrides:
        binary = build(
            tree, tmp_path / key, ON, f"-DPYLATKMC_BUILD_HASH={TEST_HASH}", f"-D{key}={value}"
        )
        assert settings(binary)[key] == value
        assert default[key] != value


def test_manifest_follows_a_cadence_change_alone(tree: Path, tmp_path: Path) -> None:
    out = tmp_path / "build"
    on = (ON, f"-DPYLATKMC_BUILD_HASH={TEST_HASH}")
    build(tree, out, *on)
    assert "PYLATKMC_ORACLE_EVERY: 1\n" in (out / "BUILD-MANIFEST.txt").read_text()
    build(tree, out, *on, "-DPYLATKMC_ORACLE_EVERY=5")
    assert "PYLATKMC_ORACLE_EVERY: 5\n" in (out / "BUILD-MANIFEST.txt").read_text()


def test_export_nested_in_another_checkout_does_not_take_its_head(tmp_path: Path) -> None:
    if shutil.which("git") is None:
        pytest.skip("git not on PATH")
    outer = tmp_path / "outer"
    outer.mkdir()
    (outer / "README").write_text("some other checkout\n")
    identity = ("-c", "user.name=test", "-c", "user.email=test@localhost")
    no_hooks = ("-c", "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null")
    for args in (("init", "-q"), ("add", "README"), ("commit", "-q", "-m", "other")):
        assert _git(*identity, *no_hooks, *args, cwd=outer).returncode == 0
    res = configure(source_tree(outer / "export"), tmp_path / "build", ON)
    assert res.returncode != 0
    assert "PYLATKMC_BUILD_HASH" in res.stderr


def test_explicit_base_with_heads_build_inputs_is_refused(tmp_path: Path) -> None:
    if shutil.which("git") is None:
        pytest.skip("git not on PATH")
    repo = tmp_path / "repo"
    (repo / "runtime").mkdir(parents=True)
    identity = ("-c", "user.name=test", "-c", "user.email=test@localhost")
    no_hooks = ("-c", "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null")

    def commit(name: str, text: str) -> str:
        (repo / name).write_text(text)
        for args in (("add", "-A"), ("commit", "-q", "-m", name)):
            assert _git(*identity, *no_hooks, *args, cwd=repo).returncode == 0
        return _git("rev-parse", "HEAD", cwd=repo).stdout.strip()

    assert _git("init", "-q", cwd=repo).returncode == 0
    before = commit("CMakeLists.txt", "# one\n")
    inputs_changed = commit("runtime/main.c", "/* two */\n")
    head = commit("NOTES", "no build input changes here\n")

    assert _sha_base(repo, before) == before
    for vacuous in (head, "HEAD", inputs_changed):  # each has HEAD's build inputs
        with pytest.raises(pytest.fail.Exception, match="PYLATKMC_SHA_BASE"):
            _sha_base(repo, vacuous)
    with pytest.raises(pytest.fail.Exception, match="PYLATKMC_SHA_BASE"):
        _sha_base(repo, "no-such-commit")


def test_base_containing_incremental_package_is_accepted(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    """A base with the package is fine (base_binary builds it off); a default
    OFF_BASE with the checkout's build inputs has nothing to compare."""
    if shutil.which("git") is None:
        pytest.skip("git not on PATH")
    repo = tmp_path / "repo"
    core = repo / "runtime" / "src" / "core"
    core.mkdir(parents=True)
    identity = ("-c", "user.name=test", "-c", "user.email=test@localhost")
    no_hooks = ("-c", "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null")

    def commit(message: str) -> str:
        assert _git("add", "-A", cwd=repo).returncode == 0
        assert _git(*identity, *no_hooks, "commit", "-qm", message, cwd=repo).returncode == 0
        return _git("rev-parse", "HEAD", cwd=repo).stdout.strip()

    assert _git("init", "-q", cwd=repo).returncode == 0
    cmake = repo / "CMakeLists.txt"
    cmake.write_text("# before the package\n")
    before = commit("before")
    cmake.write_text('option(PYLATKMC_INCREMENTAL "Incremental rebuild" OFF)\n')
    option_only = commit("option only")
    (core / "incremental.c").write_text("/* incremental implementation */\n")
    with_source = commit("source too")
    (core / "incremental.c").write_text("/* changed, still compiled out */\n")
    head = commit("change the build inputs again")

    for base in (before, option_only, with_source):
        assert _sha_base(repo, base) == base
        monkeypatch.setattr(sys.modules[__name__], "OFF_BASE", base)
        assert _sha_base(repo, None) == base
    monkeypatch.setattr(sys.modules[__name__], "OFF_BASE", head)
    with pytest.raises(pytest.skip.Exception, match="nothing to compare"):
        _sha_base(repo, None)
    monkeypatch.setattr(sys.modules[__name__], "OFF_BASE", "0" * 40)
    with pytest.raises(pytest.skip.Exception, match="not in this clone"):
        _sha_base(repo, None)
    monkeypatch.setattr(sys.modules[__name__], "OFF_BASE", None)
    with pytest.raises(pytest.skip.Exception, match="changes the off runtime"):
        _sha_base(repo, None)
    assert _sha_base(repo, before) == before  # an explicit base still compares
