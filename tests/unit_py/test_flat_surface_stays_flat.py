"""On flat Ni(100), no vacancy leaves the top layer except by a move pyKMC recorded.

`ni100_flat` carries no recorded way down, so none may leave. The check counts the atoms in the
top layer of every sampled frame, on a run hot enough that a process with no layer test would
take a vacancy down within the first hundred steps.
"""

from __future__ import annotations

import json
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
MODEL = "ni100_flat"
NX, NZ, N_VAC, STEPS, EVERY = 12, 6, 8, 10_000, 200


def test_no_vacancy_leaves_the_top_layer(tmp_path: Path) -> None:
    if shutil.which("cmake") is None:
        pytest.skip("cmake not on PATH")
    build = tmp_path / "build"
    cfg = subprocess.run(
        ["cmake", "-B", str(build), "-S", str(REPO_ROOT), f"-DMODEL={MODEL}"],
        capture_output=True,
        text=True,
    )
    if "Could NOT find MPI" in cfg.stderr:
        pytest.skip("MPI not available")
    assert cfg.returncode == 0, cfg.stderr
    subprocess.run(["cmake", "--build", str(build), "-j", "4"], check=True, capture_output=True)

    slab = tmp_path / "slab.kmcinit"
    size = ["--nx", str(NX), "--ny", str(NX), "--nz", str(NZ)]
    vacancies = ["--n-vacancies", str(N_VAC), "--vacancy-layer", str(NZ - 1)]
    builder = [sys.executable, str(REPO_ROOT / "tools" / "build_initial_config.py")]
    subprocess.run([*builder, *size, *vacancies, "-o", str(slab)], check=True, capture_output=True)
    ini = tmp_path / "input.ini"
    ini.write_text(
        f"[run]\nmax_steps = {STEPS}\nsample_every = {EVERY}\nbase_seed = 42\n"
        f"[paths]\ninitconfig_path = {slab}\noutput_root = {tmp_path / 'out'}\n"
        "[physics]\ntemperature_K = 1200.0\n"
    )
    subprocess.run([str(build / f"pylatkmc_{MODEL}"), str(ini)], check=True, capture_output=True)
    replica = tmp_path / "out" / "replica_0000"
    summary = json.loads((replica / "summary.json").read_text())
    assert summary["run_rc"] == 0 and summary["n_steps"] == STEPS, summary

    frames = (replica / "trajkmc.xyz").read_text().split("Properties=")[1:]
    heights = [[r.split()[3] for r in f.splitlines() if r.startswith("Ni ")] for f in frames]
    top = max(heights[0], key=float)
    assert len(frames) >= STEPS // EVERY
    assert [NX * NX - z.count(top) for z in heights] == [N_VAC] * len(frames)
