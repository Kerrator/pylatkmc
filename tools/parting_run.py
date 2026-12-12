"""Launch a single direct NiCr run from a fresh directory, without a pilot receipt."""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING or __package__:
    from .parting_protocol import Record, parse_ini, read, sha, unique
    from .slab_substrate_patch import require
else:
    from parting_protocol import parse_ini, read, sha, unique
    from slab_substrate_patch import require


def observer_build(binary: Path) -> Record:
    path = binary.parent / "BUILD-MANIFEST.txt"
    require(path.is_file(), "need an incremental OBSERVE build manifest")
    bm = unique(line.split(": ", 1) for line in path.read_text().splitlines() if ": " in line)
    require(
        bm.get("PYLATKMC_OBSERVE") == "ON" and bm.get("binary_sha256") == sha(binary),
        "wrong executable or OBSERVE disabled",
    )
    return bm


def launch(binary: Path, run: Path) -> None:
    result = subprocess.run(
        [binary, "input.ini"],
        cwd=run,
        check=True,
        stdout=sys.stderr,
        stderr=subprocess.PIPE,
        text=True,
    )
    sys.stderr.write(result.stderr)
    require("input_config_load:" not in result.stderr, "runtime rejected or ignored an INI setting")


def direct(binary: Path, run: Path) -> None:
    binary = binary.resolve()
    observer_build(binary)
    ini = parse_ini(run / "input.ini")
    require(
        ini["paths"]["output_root"] == "." and ini["paths"]["initconfig_path"] == "slab.kmcinit",
        "direct runs require local input and output",
    )
    names = {p.name for p in run.iterdir()}
    require(
        {"input.ini", "slab.kmcinit"} <= names <= {"input.ini", "slab.kmcinit", "builder.json"},
        "direct run directory is not fresh",
    )
    with (run / "started.json").open("x") as fp:
        fp.write('{"direct":true}\n')
    launch(binary, run)
    rep = run / "replica_0000"
    summary = read(rep / "summary.json")
    require(type(summary["run_rc"]) is int and summary["run_rc"] == 0, "unsuccessful replica")
    if ini["observe"].get("parting"):
        m = read(rep / "manifest.json")
        require(
            m["schema"] == 2
            and m["binary_sha256"] == sha(binary)
            and m["input_sha256"] == sha(run / "input.ini")
            and m["base"] == ("frozen" if ini["physics"].get("frozen_base") else "legacy"),
            "wrong direct-run manifest",
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    direct(args.binary, args.run)
