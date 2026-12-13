"""Launch a single direct NiCr run from a fresh directory, without a pilot receipt."""

from __future__ import annotations

import argparse
import json
import os
import re
import secrets
import subprocess
import sys
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING or __package__:
    from .parting_protocol import Record, parse_ini, read, sha, single, unique
    from .slab_substrate_patch import Slab, require
else:
    from parting_protocol import parse_ini, read, sha, single, unique
    from slab_substrate_patch import Slab, require


def slab_shape(slab: Slab) -> list[int]:
    return [slab.header["nx"], slab.header["ny"], slab.layers]


def observer_build(binary: Path) -> Record:
    path = binary.parent / "BUILD-MANIFEST.txt"
    require(path.is_file(), "need an incremental OBSERVE build manifest")
    single(path)
    bm = unique(line.split(": ", 1) for line in path.read_text().splitlines() if ": " in line)
    require(
        bm.get("PYLATKMC_OBSERVE") == "ON"
        and bm.get("PYLATKMC_INCREMENTAL") == "ON"
        and bm.get("binary_sha256") == sha(binary),
        "wrong executable or OBSERVE disabled",
    )
    return bm


def check_identity(binary: Path, bm: Record) -> None:
    require(re.fullmatch("[0-9a-f]{40}", bm["commit"]), "need clean build commit")
    mode = "incremental_replay_order" if bm["PYLATKMC_REPLAY_ORDER"] == "ON" else "incremental"
    identity = subprocess.run(
        [binary, "--parting-identity"], check=True, capture_output=True, text=True
    )
    require(
        identity.stdout.split() == [bm["model"], bm["commit"], mode], "binary identity mismatch"
    )


def stage(run: Path, start: Record, pins: dict[str, str]) -> None:
    """Capture private, read-only copies. The simulator opens only these names."""
    with (run / "started.json").open("x") as fp:
        json.dump({**start, "launch_id": secrets.token_hex(16)}, fp)
    directory = run / "inputs"
    directory.mkdir(mode=0o700)
    for name, digest in pins.items():
        single(run / name)
        target = directory / name
        with target.open("xb") as fp:
            fp.write((run / name).read_bytes())
        target.chmod(0o400)
        require(sha(target) == digest, "input changed during staging")


def verify_inputs(run: Path, pins: dict[str, str]) -> None:
    folder = run / "inputs"
    require(
        not folder.is_symlink() and {p.name for p in folder.iterdir()} == set(pins),
        "bad input copies",
    )
    for name, digest in pins.items():
        for directory in (run, folder):
            path = directory / name
            single(path)
            require(sha(path) == digest, "changed input pin")
        require(not (folder / name).stat().st_mode & 0o222, "writable input copy")


def launch(binary: Path, run: Path) -> None:
    directory = run / "inputs"
    uid = read(run / "started.json")["launch_id"]
    try:
        result = subprocess.run(
            [binary, "input.ini"],
            cwd=directory,
            env={**os.environ, "PYLATKMC_LAUNCH_ID": uid},
            check=True,
            stdout=sys.stderr,
            stderr=subprocess.PIPE,
            text=True,
        )
    except subprocess.CalledProcessError as exc:
        if exc.stderr:
            sys.stderr.write(exc.stderr)
        raise
    sys.stderr.write(result.stderr)
    for name in ("replica_0000", "aggregate_summary.json"):
        require(
            not (run / name).exists() and not (run / name).is_symlink(), "output already exists"
        )
        (directory / name).rename(run / name)
    require("input_config_load:" not in result.stderr, "runtime rejected or ignored an INI setting")


def direct(binary: Path, run: Path) -> None:
    binary = binary.resolve()
    bm = observer_build(binary)
    check_identity(binary, bm)
    names = {p.name for p in run.iterdir()}
    require(
        {"input.ini", "slab.kmcinit"} <= names <= {"input.ini", "slab.kmcinit", "builder.json"},
        "direct run directory is not fresh",
    )
    for name in names:
        single(run / name)
    pins = {name: sha(run / name) for name in names}
    ini = parse_ini(run / "input.ini")
    require(
        ini["paths"]["output_root"] == "." and ini["paths"]["initconfig_path"] == "slab.kmcinit",
        "direct runs require local input and output",
    )
    slab = Slab.read(run / "slab.kmcinit")
    stage(run, {"direct": True}, pins)
    launch(binary, run)
    verify_inputs(run, pins)
    require(observer_build(binary) == bm, "changed build")
    rep = run / "replica_0000"
    summary = read(rep / "summary.json")
    require(type(summary["run_rc"]) is int and summary["run_rc"] == 0, "unsuccessful replica")
    if ini["observe"].get("parting"):
        m = read(rep / "manifest.json")
        require(
            m["schema"] == 3
            and m["commit"] == bm["commit"]
            and m["model"] == bm["model"]
            and m["incremental"] == 1
            and m["launch_id"] == read(run / "started.json")["launch_id"]
            and m["binary_sha256"] == sha(binary)
            and m["input_sha256"] == sha(run / "input.ini")
            and m["slab_sha256"] == pins["slab.kmcinit"]
            and m["shape"] == slab_shape(slab)
            and m["n_alloy"] == slab.alloy
            and m["base"] == ("frozen" if ini["physics"].get("frozen_base") else "legacy"),
            "wrong direct-run manifest",
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    direct(args.binary, args.run)
