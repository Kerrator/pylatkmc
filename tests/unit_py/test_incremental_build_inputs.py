"""An on-build compiles exactly what was checked.

* A pt_reach_template.h or pylatkmc_build_info.h in a source include directory
  fails configure. One that appears later is not compiled: the depfile names
  the derived file only.
* In a reused build directory a proclist with a preserved mtime (cp -p, rsync
  -a, tar) cannot keep another proclist's template or objects, and the nn2
  refusal fires through a plain `cmake --build`.
* generated/ holds exactly one .c, proclist.c.
"""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import time
from pathlib import Path

import pytest

from ._incremental_helpers import (
    B1,
    FIXTURES,
    REPO_ROOT,
    TEST_HASH,
    build,
    configure,
    source_tree,
    write_1nn_only_template,
    write_synthetic_model,
)

ON = ("-DPYLATKMC_INCREMENTAL=ON", f"-DPYLATKMC_BUILD_HASH={TEST_HASH}")
B1_GENERATED = FIXTURES / B1 / "generated"
INCLUDE_DIRS = (
    f"models/{B1}/generated",
    "runtime/src",
    "runtime/src/core",
    "runtime/src/io",
    "runtime/src/mpi",
)
DERIVED = {  # header -> the source that includes it
    "pt_reach_template.h": "incremental.c",
    "pylatkmc_build_info.h": "replica.c",
}


def _plant(directory: Path, header: str) -> None:
    """A stray header that compiles, so only the depfile shows it was used."""
    if header == "pt_reach_template.h":
        write_1nn_only_template(directory)
    else:
        (directory / header).write_text('#define PYLATKMC_BUILD_HASH "planted"\n')


@pytest.mark.parametrize("header", sorted(DERIVED))
@pytest.mark.parametrize("where", INCLUDE_DIRS)
def test_stray_derived_header_fails_configure(where: str, header: str, tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    _plant(tree / where, header)
    res = configure(tree, tmp_path / "build", *ON)
    assert res.returncode != 0
    assert header in res.stderr
    assert "stray" in res.stderr


def test_hash_in_build_path_is_refused_only_for_incremental(tmp_path: Path) -> None:
    """Default generator, no Ninja: source and build share one folder named c#1.

    GNU Make builds that layout, but not a build folder whose own name holds a
    '#' beside a plain source folder, even at the base.
    """
    root = tmp_path / "c#1"
    tree = source_tree(root / "src")
    out = root / "b"
    res = configure(tree, out, *ON)
    assert res.returncode != 0
    assert "'#'" in res.stderr
    assert "compile definitions" in res.stderr
    build(tree, out, "-DPYLATKMC_INCREMENTAL=OFF")


def test_a_stray_is_never_what_gets_compiled(tmp_path: Path) -> None:
    """Planted after configure, in all five directories at once."""
    tree = source_tree(tmp_path / "src")
    out = tmp_path / "build"
    res = configure(tree, out, "-G", "Unix Makefiles", *ON)  # Make keeps the depfiles
    assert res.returncode == 0, res.stderr
    for where in INCLUDE_DIRS:
        for header in DERIVED:
            _plant(tree / where, header)
    res = subprocess.run(["cmake", "--build", str(out)], capture_output=True, text=True)
    assert res.returncode == 0, res.stderr
    for header, source in DERIVED.items():
        (depfile,) = out.rglob(f"{source}.o.d")
        # Make escapes spaces in paths; none of these names has one.
        compiled = [w for w in depfile.read_text().split() if w.endswith(header)]
        assert compiled, f"{depfile.name} does not name {header}"
        assert {Path(w).resolve() for w in compiled} == {(out / "incremental" / header).resolve()}


def test_hash_change_relinks_with_cmake_include_scanner(tmp_path: Path) -> None:
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    options = (
        "-G",
        "Unix Makefiles",
        "-DCMAKE_DEPENDS_USE_COMPILER=OFF",
        "-DPYLATKMC_INCREMENTAL=ON",
    )
    old, new = "scanner-hash-A", "scanner-hash-B"
    binary = build(tree, out, *options, f"-DPYLATKMC_BUILD_HASH={old}")
    assert old.encode() in binary.read_bytes()
    time.sleep(1.1)  # Isolate dependency tracking from whole-second make timestamps.
    build(tree, out, *options, f"-DPYLATKMC_BUILD_HASH={new}")
    assert f"commit: {new}" in (out / "BUILD-MANIFEST.txt").read_text().splitlines()
    data = binary.read_bytes()
    assert new.encode() in data
    assert old.encode() not in data


def _install(tree: Path, generated: Path, mtime: float, *names: str) -> None:
    """Copy as `cp -p` does: content changes, mtime is the older one."""
    for name in names or ("proclist.c", "proclist.h"):
        dst = tree / "models" / B1 / "generated" / name
        shutil.copyfile(generated / name, dst)
        os.utime(dst, (mtime, mtime))


def _sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def test_build_refuses_an_unfinished_configure(tmp_path: Path) -> None:
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    build(tree, out, *ON)
    config = out / "incremental" / "build-config.txt"
    assert f"model: {B1}\n" in config.read_text()
    config.write_text(config.read_text().replace(f"model: {B1}\n", "model: interrupted\n"))
    res = subprocess.run(["cmake", "--build", str(out)], capture_output=True, text=True)
    assert res.returncode != 0
    assert "configure again" in res.stdout + res.stderr
    build(tree, out, *ON)


def _assert_is_a_fresh_build(tree: Path, reused: Path, scratch: Path) -> None:
    """Header and binary: what a fresh build directory gives for the same source."""
    fresh = scratch / "fresh"
    binary = build(tree, fresh, *ON)
    for rel in (Path("incremental") / "pt_reach_template.h", Path(binary.name)):
        assert _sha256(reused / rel) == _sha256(fresh / rel), rel


@pytest.mark.parametrize("wide_first", [True, False], ids=["wide-to-B1", "B1-to-wide"])
def test_s1_older_proclist_then_configure_and_build(wide_first: bool, tmp_path: Path) -> None:
    wide = write_synthetic_model(tmp_path / "wide")  # READ and SHELL outside nn1
    first, second = (wide, B1_GENERATED) if wide_first else (B1_GENERATED, wide)
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    _install(tree, first, time.time())
    build(tree, out, *ON)
    _install(tree, second, time.time() - 3600)
    build(tree, out, *ON)
    _assert_is_a_fresh_build(tree, out, tmp_path)


@pytest.mark.parametrize("wide_first", [True, False], ids=["wide-to-B1", "B1-to-wide"])
def test_s2_older_proclist_then_build_only(wide_first: bool, tmp_path: Path) -> None:
    wide = write_synthetic_model(tmp_path / "wide")
    first, second = (wide, B1_GENERATED) if wide_first else (B1_GENERATED, wide)
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    _install(tree, first, time.time() - 3600)
    build(tree, out, *ON)
    built = time.time()
    time.sleep(2.2)
    assert configure(tree, out, *ON).returncode == 0
    _install(tree, second, built + 1.1)  # newer than the objects, older than that configure
    res = subprocess.run(["cmake", "--build", str(out)], capture_output=True, text=True)
    assert res.returncode == 0, res.stdout + res.stderr
    _assert_is_a_fresh_build(tree, out, tmp_path)


def test_changed_header_alone_with_an_older_mtime_is_compiled(tmp_path: Path) -> None:
    """proclist.h reaches kmc.c and replica.c, not only proclist.c."""
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    build(tree, out, *ON)
    gated = tmp_path / "gated"
    gated.mkdir()
    text = (B1_GENERATED / "proclist.h").read_text()
    end = text.rindex("#endif")
    macro = "#define PYLATKMC_HOP_MIN_FINAL_COORDINATION 1\n"  # any new macro: the header changes
    (gated / "proclist.h").write_text(text[:end] + macro + text[end:])
    _install(tree, gated, time.time() - 3600, "proclist.h")
    res = subprocess.run(["cmake", "--build", str(out)], capture_output=True, text=True)
    assert res.returncode == 0, res.stderr
    _assert_is_a_fresh_build(tree, out, tmp_path)


def test_changed_build_info_header_outdates_built_outputs(tmp_path: Path) -> None:
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    binary = build(tree, out, *ON)
    incremental = out / "incremental"
    header = incremental / "pylatkmc_build_info.h"
    original = header.read_bytes()
    config = incremental / "build-config.txt"
    config.write_text(config.read_text() + "cadence test\n")
    hash_command = ["cmake", "-DMODE=hash", "-P", str(incremental / "provenance.cmake")]

    # Leave nearly a full second for hash mode on the old, unguarded build.
    outputs = [*out.rglob("*.o"), out / "libpylatkmc_lib.a", binary]
    time.sleep(1 - time.time() % 1)
    now = time.time_ns()
    for path in outputs:
        os.utime(path, ns=(now, now))

    subprocess.run(hash_command, check=True)
    assert header.read_bytes() != original
    changed = header.stat().st_mtime_ns
    assert changed // 10**9 > max(path.stat().st_mtime_ns for path in outputs) // 10**9
    subprocess.run(hash_command, check=True)
    assert header.stat().st_mtime_ns == changed


def test_nn2_refusal_fires_through_a_plain_build(tmp_path: Path) -> None:
    tree, out = source_tree(tmp_path / "src"), tmp_path / "build"
    _install(tree, B1_GENERATED, time.time() - 3600)
    build(tree, out, *ON)
    built = time.time()
    time.sleep(2.2)
    assert configure(tree, out, *ON).returncode == 0
    _install(tree, REPO_ROOT / "models" / "ni_example" / "generated", built + 1.1)
    for attempt in ("first", "again"):  # and it keeps failing
        res = subprocess.run(["cmake", "--build", str(out)], capture_output=True, text=True)
        assert res.returncode != 0, attempt
        assert "nn2_offsets" in res.stdout + res.stderr, attempt


@pytest.mark.parametrize("extra", ["proclist.bak.c", "proclist 2.c", "proclist_old.c"])
def test_second_generated_source_fails_configure(extra: str, tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    generated = tree / "models" / B1 / "generated"
    shutil.copy2(generated / "proclist.c", generated / extra)
    res = configure(tree, tmp_path / "build_on", *ON)
    assert res.returncode != 0
    assert extra in res.stderr
    off = configure(tree, tmp_path / "build_off")
    assert off.returncode == 0, off.stderr  # the base's glob is untouched
