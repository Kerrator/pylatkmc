"""Codegen plumbing for the hop landing-site gate.

`rate_data.hop_min_final_coordination` (m) flows spec -> translate_all ->
proclist.c, and proclist.h gains `#define PYLATKMC_HOP_MIN_FINAL_COORDINATION m`
only when the EMITTED Processes actually carry the gate on every hop. With the
gate off (m = 0, every in-repo model) both files stay byte-identical.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

from pylatkmc import load
from pylatkmc.codegen import _build_proclist_h, generate
from pylatkmc.translator import load_family_rate_table, translate_all

REPO_ROOT = Path(__file__).resolve().parents[2]
NI_EXAMPLE = REPO_ROOT / "models" / "ni_example" / "ni_example.kmcspec.toml"
DISS_DEMO = REPO_ROOT / "models" / "ni_dissolution_demo" / "ni_dissolution_demo.kmcspec.toml"
MACRO = "#define PYLATKMC_HOP_MIN_FINAL_COORDINATION"


def _gated_spec(tmp_path: Path, src: Path, m: int) -> Path:
    """Copy `src` into tmp with absolute data paths and the gate set to m."""
    text = src.read_text()
    for key in ("family_table", "epsilon_table"):
        for line in text.splitlines():
            if line.strip().startswith(key):
                rel = line.split("=", 1)[1].strip().strip('"')
                text = text.replace(line, f'{key} = "{(src.parent / rel).resolve()}"')
    text = text.replace("[rate_data]\n", f"[rate_data]\nhop_min_final_coordination = {m}\n")
    out = tmp_path / f"{src.stem.split('.')[0]}_m{m}.kmcspec.toml"
    out.write_text(text)
    return out


def _ni_example_processes(m: int):
    spec = load(NI_EXAMPLE)
    rows = load_family_rate_table(spec.rate_data.family_table)
    return spec, translate_all(rows, style="htst", min_final_coordination=m)


def test_header_without_gate_is_byte_identical_to_committed() -> None:
    spec, procs = _ni_example_processes(0)
    committed = (NI_EXAMPLE.parent / "generated" / "proclist.h").read_text()
    assert _build_proclist_h(spec, procs) == committed
    assert MACRO not in committed
    # Without the Process list there is no gate macro and no observation
    # channel table; the header is otherwise the committed one.
    channels = committed[committed.index("/* Observation channels.") : committed.rindex("#endif")]
    assert _build_proclist_h(spec) == committed.replace(channels, "")


@pytest.mark.parametrize("m", [1, 3])
def test_macro_present_when_every_hop_is_gated(m: int) -> None:
    spec, procs = _ni_example_processes(m)
    h = _build_proclist_h(spec, procs)
    assert h.count(MACRO) == 1
    assert f"{MACRO} {m}\n" in h


def test_macro_derived_from_processes_not_spec(tmp_path: Path) -> None:
    """A spec that says m=1 but Processes built WITHOUT the keyword (an
    out-of-repo generator that forgot it) must not claim the gate."""
    gated_spec = load(_gated_spec(tmp_path, NI_EXAMPLE, 1))
    _, ungated = _ni_example_processes(0)
    assert MACRO not in _build_proclist_h(gated_spec, ungated)


def test_macro_absent_if_any_hop_is_ungated() -> None:
    spec, gated = _ni_example_processes(1)
    _, ungated = _ni_example_processes(0)
    assert MACRO not in _build_proclist_h(spec, gated[:-1] + ungated[-1:])


def test_macro_absent_without_hops(tmp_path: Path) -> None:
    """Dissolution-only Process lists carry no hop gate."""
    from pylatkmc.codegen import _build_dissolution_processes

    spec = load(DISS_DEMO)
    assert spec.dissolution is not None
    diss = _build_dissolution_processes(spec, spec.dissolution)
    assert diss and MACRO not in _build_proclist_h(spec, diss)


def test_generate_gated_prints_gate_and_emits_macro(tmp_path: Path, capsys) -> None:
    spec_path = _gated_spec(tmp_path, NI_EXAMPLE, 1)
    generate(load(spec_path), tmp_path / "gen", spec_path=spec_path)
    out = capsys.readouterr().out
    gate_lines = [ln for ln in out.splitlines() if "hop_min_final_coordination" in ln]
    assert len(gate_lines) == 1 and "= 1" in gate_lines[0]
    h = (tmp_path / "gen" / "proclist.h").read_text()
    assert f"{MACRO} 1\n" in h
    c = (tmp_path / "gen" / "proclist.c").read_text()
    assert c.count("int nr_1nn_occupied_at_anchor = -1;") == 1
    assert c.count("if (nr_1nn_occupied_at_anchor >= 2) {") == 1
    assert c.count("if (nr_1nn_occupied_at_anchor >= 1) {") == 1


def test_generate_ungated_prints_nothing_and_matches_committed(tmp_path: Path, capsys) -> None:
    generate(load(NI_EXAMPLE), tmp_path, spec_path=NI_EXAMPLE)
    assert "hop_min_final_coordination" not in capsys.readouterr().out
    for name in ("proclist.c", "proclist.h"):
        committed = (NI_EXAMPLE.parent / "generated" / name).read_bytes()
        assert (tmp_path / name).read_bytes() == committed, name


def test_generate_gated_dissolution_model_keeps_exact_dissolution_gates(tmp_path: Path) -> None:
    spec_path = _gated_spec(tmp_path, DISS_DEMO, 1)
    generate(load(spec_path), tmp_path / "gen", spec_path=spec_path)
    c = (tmp_path / "gen" / "proclist.c").read_text()
    committed = (DISS_DEMO.parent / "generated" / "proclist.c").read_text()
    # Every dissolution gate line of the ungated model is emitted unchanged.
    diss_lines = [ln for ln in committed.splitlines() if "P_dissolution__" in ln and "if (" in ln]
    assert diss_lines and all(ln in c for ln in diss_lines)
    assert c.count("int nr_1nn_occupied_at_anchor = -1;") == 1
    assert f"{MACRO} 1\n" in (tmp_path / "gen" / "proclist.h").read_text()


_GEN_SNIPPET = r"""
import sys
from pathlib import Path
from pylatkmc import load
from pylatkmc.codegen import generate
spec_path, out = Path(sys.argv[1]), Path(sys.argv[2])
generate(load(spec_path), out, spec_path=spec_path)
"""


def test_gated_proclist_is_byte_identical_across_hash_seeds(tmp_path: Path) -> None:
    spec_path = _gated_spec(tmp_path, DISS_DEMO, 1)
    outs = []
    for seed in ("1", "424242"):
        out = tmp_path / f"seed_{seed}"
        subprocess.run(
            [sys.executable, "-c", _GEN_SNIPPET, str(spec_path), str(out)],
            env={**os.environ, "PYTHONHASHSEED": seed, "PYTHONPATH": str(REPO_ROOT)},
            check=True,
            capture_output=True,
        )
        outs.append(out)
    for name in ("proclist.c", "proclist.h"):
        assert (outs[0] / name).read_bytes() == (outs[1] / name).read_bytes(), name
    assert "nr_1nn_occupied_at_anchor" in (outs[0] / "proclist.c").read_text()


@pytest.mark.skipif(shutil.which("cc") is None, reason="cc not on PATH")
@pytest.mark.parametrize("src", [NI_EXAMPLE, DISS_DEMO], ids=lambda p: p.parent.name)
def test_gated_proclist_compiles_werror(tmp_path: Path, src: Path) -> None:
    """The gated proclist.c and proclist.h compile against the real runtime
    headers with -std=c11 -Wall -Wextra -Werror."""
    spec_path = _gated_spec(tmp_path, src, 1)
    gen = tmp_path / "gen"
    generate(load(spec_path), gen, spec_path=spec_path)
    core = REPO_ROOT / "runtime" / "src" / "core"
    probe = tmp_path / "probe.c"
    probe.write_text(
        '#include "proclist.h"\n'
        "int probe_gate(void) { return PYLATKMC_HOP_MIN_FINAL_COORDINATION; }\n"
    )
    for tu in (gen / "proclist.c", probe):
        res = subprocess.run(
            [
                "cc",
                "-std=c11",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-I",
                str(gen),
                "-I",
                str(core),
                "-c",
                str(tu),
                "-o",
                str(tmp_path / (tu.stem + ".o")),
            ],
            capture_output=True,
            text=True,
        )
        assert res.returncode == 0, f"{tu.name}:\n{res.stderr}"


def test_cli_info_and_processes_honour_the_gate(tmp_path: Path, capsys) -> None:
    """`info` shows the gate (so a misspelt key is visible before a build) and
    the read-only `processes` preview translates with the same keyword as
    `build`, so it raises on the same unknown bucket axes."""
    from pylatkmc.cli import main

    gated = _gated_spec(tmp_path, NI_EXAMPLE, 1)
    assert main(["info", str(gated)]) == 0
    assert "hop_min_final_coordination = 1" in capsys.readouterr().out
    assert main(["info", str(NI_EXAMPLE)]) == 0
    assert "hop_min_final_coordination" not in capsys.readouterr().out

    bad_csv = tmp_path / "bad.csv"
    src_csv = NI_EXAMPLE.parent / "data" / "rate_lookup_table_family.csv"
    lines = src_csv.read_text().splitlines()
    header, first = lines[0], lines[1]
    bucket = first.split(",")[header.split(",").index("family_bucket_id")]
    bad_csv.write_text(header + "\n" + first.replace(bucket, bucket + "_nfe1=2", 1) + "\n")
    assert main(["processes", str(NI_EXAMPLE), "--family-csv", str(bad_csv)]) == 0
    with pytest.raises(ValueError, match="nfe1"):
        main(["processes", str(gated), "--family-csv", str(bad_csv)])
