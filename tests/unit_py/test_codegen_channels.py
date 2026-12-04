"""Observation channel metadata (Process.channel -> proclist.h).

Each Process carries a `channel` label (default: its family_id). The
translator labels per mover: hops `<family_id>_<mover>`, dissolution
`dissolution_<mover>`. Codegen numbers the distinct labels in sorted order and
emits the table at the end of proclist.h, guarded by PYLATKMC_OBSERVE_TABLES,
which only runtime/src/core/observe.c defines. proclist.c never sees a label.
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest
from pydantic import ValidationError

from pylatkmc import load
from pylatkmc.codegen import (
    _build_proclist_c,
    _build_proclist_h,
    build_processes,
    channel_table,
)
from pylatkmc.processes import ANCHOR_COORD, Action, Condition, CoordOffset, Process
from pylatkmc.translator import (
    _emit_simple_2action_hop,
    observation_channel,
    observation_channel_collisions,
)

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
MODELS = ("ni_example", "ni_fe_cr_v1", "ni_dissolution_demo")
DISS_DEMO = REPO_ROOT / "models" / "ni_dissolution_demo" / "ni_dissolution_demo.kmcspec.toml"


def _spec_path(model: str) -> Path:
    return REPO_ROOT / "models" / model / f"{model}.kmcspec.toml"


def _proc(name: str, family: str, channel: str | None = None) -> Process:
    return Process(
        name=name,
        family_id=family,
        Ea_eV=0.5,
        rate_constant=1.0,
        prefactor_Hz=1.0,
        conditions=(Condition(coord=ANCHOR_COORD, species="Ni"),),
        actions=(Action(coord=ANCHOR_COORD, before="Ni", after="Vacant"),),
        channel=channel,
    )


def _block(header: str) -> str:
    m = re.search(
        r"#ifdef PYLATKMC_OBSERVE_TABLES\n(.*?)#endif /\* PYLATKMC_OBSERVE_TABLES \*/",
        header,
        re.S,
    )
    assert m, "no channel block in proclist.h"
    return m.group(1)


def test_channel_defaults_to_family_id() -> None:
    assert _proc("a", "surface_1NN_inplane").channel == "surface_1NN_inplane"
    assert _proc("a", "fam", channel="custom").channel == "custom"


@pytest.mark.parametrize("bad", ["has space", "1starts_with_digit", "comma,", 'quote"', ""])
def test_channel_must_be_a_c_identifier(bad: str) -> None:
    with pytest.raises(ValidationError):
        _proc("a", "fam", channel=bad)


def test_channel_survives_json_round_trip() -> None:
    p = _proc("a", "fam", channel="other")
    assert Process.model_validate_json(p.model_dump_json()) == p


def test_dissolution_channels_are_per_mover() -> None:
    spec = load(DISS_DEMO)
    procs = build_processes(spec, DISS_DEMO, log=lambda _m: None)
    diss = [p for p in procs if p.is_electrochemical]
    assert diss
    for p in diss:
        mover = p.actions[0].before
        assert p.family_id == "dissolution"
        assert p.channel == f"dissolution_{mover.lower()}"
    hops = [p for p in procs if not p.is_electrochemical]
    assert hops
    for p in hops:
        mover = p.actions[1].before  # the atom that leaves the direction site
        assert p.channel == f"{p.family_id}_{mover.lower()}"


def test_hop_channels_split_by_mover() -> None:
    """Two species hopping in one family get two channels (AuAg-style)."""
    hop = CoordOffset(code="NC_NN1_PX")
    procs = [
        _emit_simple_2action_hop("bulk_1NN_inplane", "b0", hop, mover, 0.5, 1.0)
        for mover in ("Ni", "Fe", "Ni")
    ]
    assert [p.channel for p in procs] == [
        "bulk_1NN_inplane_ni",
        "bulk_1NN_inplane_fe",
        "bulk_1NN_inplane_ni",
    ]
    names, ids = channel_table(procs)
    assert names == ["bulk_1NN_inplane_fe", "bulk_1NN_inplane_ni"] and ids == [1, 0, 1]


@pytest.mark.parametrize(
    ("family", "mover", "label"),
    [
        ("surface_1NN_inplane", "Ni", "surface_1NN_inplane_ni"),
        ("dissolution", "Cr", "dissolution_cr"),
        ("fam-with.dots", "Fe", "fam_with_dots_fe"),
        ("9lives", "Ni", "_9lives_ni"),
    ],
)
def test_observation_channel_is_a_c_identifier(family: str, mover: str, label: str) -> None:
    assert observation_channel(family, mover) == label
    assert re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", label)


@pytest.mark.parametrize("bad", ['quote"', "back\\slash", "new\nline", "has space", "1x", ""])
def test_channel_block_rejects_labels_that_skipped_validation(bad: str) -> None:
    """model_copy(update=...) skips the pattern check; codegen checks again
    before writing a label into a C string literal."""
    spec = load(_spec_path("ni_example"))
    procs = [_proc("p0", "fam"), _proc("p1", "fam").model_copy(update={"channel": bad})]
    with pytest.raises(ValueError, match="C identifiers"):
        _build_proclist_h(spec, procs)


@pytest.mark.parametrize(
    ("first", "second"),
    [
        (("a-b", "Ni"), ("a.b", "Ni")),
        (("fam", "Ni"), ("fam", "NI")),
        (("a_b", "Ni"), ("a-b", "Ni")),
        (("x/y", "z"), ("x", "y/z")),
    ],
    ids=["dash-vs-dot", "mover-case", "underscore-vs-dash", "slash-moves-across-the-join"],
)
def test_colliding_default_channels_fail_codegen(
    first: tuple[str, str], second: tuple[str, str]
) -> None:
    """observation_channel is many-to-one, so two families (or movers) could
    land in one channel; codegen refuses rather than merge their counts."""
    hop = CoordOffset(code="NC_NN1_PX")
    procs = [
        _emit_simple_2action_hop(family, "b0", hop, mover, 0.5, 1.0)
        for family, mover in (first, second)
    ]
    assert procs[0].channel == procs[1].channel  # the sanitised labels agree
    assert list(observation_channel_collisions(procs)) == [procs[0].channel]
    spec = load(_spec_path("ni_example"))
    with pytest.raises(ValueError, match="share one observation channel"):
        _build_proclist_h(spec, procs)


def test_shared_channels_that_are_not_collisions_still_build() -> None:
    """Same family and mover in several directions, and explicit labels shared
    on purpose, are one channel each by design."""
    dirs = [CoordOffset(code=c) for c in ("NC_NN1_PX", "NC_NN1_MX")]
    same = [_emit_simple_2action_hop("a-b", "b0", d, "Ni", 0.5, 1.0) for d in dirs]
    grouped = [
        _proc("p0", "fam_a", channel="hops"),
        _proc("p1", "fam_b", channel="hops"),
    ]
    for procs in (same, grouped):
        assert observation_channel_collisions(procs) == {}
        assert _block(_build_proclist_h(load(_spec_path("ni_example")), procs))


def test_channel_ids_are_sorted_labels_independent_of_order() -> None:
    procs = [_proc("p0", "zeta"), _proc("p1", "alpha"), _proc("p2", "mid"), _proc("p3", "alpha")]
    names, ids = channel_table(procs)
    assert names == ["alpha", "mid", "zeta"]
    assert ids == [2, 0, 1, 0]
    names_r, ids_r = channel_table(list(reversed(procs)))
    assert names_r == names
    assert ids_r == list(reversed(ids))


def test_proclist_h_channel_block_contents() -> None:
    spec = load(_spec_path("ni_example"))
    procs = [_proc("p0", "zeta"), _proc("p1", "alpha"), _proc("p2", "alpha", channel="beta")]
    block = _block(_build_proclist_h(spec, procs))
    assert "#define PYLATKMC_N_CHANNELS 3\n" in block
    assert "#define PYLATKMC_N_PROC_CHANNELS 3\n" in block
    assert re.search(r'\{\n    "alpha",\n    "beta",\n    "zeta",\n\};', block)
    assert "pylatkmc_proc_channel[3] = {\n    2, 0, 1,\n};" in block


def test_proclist_h_without_processes_has_no_channel_block() -> None:
    spec = load(_spec_path("ni_example"))
    assert "PYLATKMC_OBSERVE_TABLES" not in _build_proclist_h(spec)
    empty = _block(_build_proclist_h(spec, []))
    assert "#define PYLATKMC_N_CHANNELS 0\n" in empty
    assert "pylatkmc_proc_channel[1]" in empty  # never a zero-length array


def test_channel_labels_never_reach_proclist_c() -> None:
    """Relabelling every Process changes proclist.h only."""
    spec = load(_spec_path("ni_example"))
    a = [_proc("p0", "fam_a"), _proc("p1", "fam_b")]
    b = [_proc("p0", "fam_a", channel="x"), _proc("p1", "fam_b", channel="x")]
    assert _build_proclist_c(a, spec) == _build_proclist_c(b, spec)
    assert _build_proclist_h(spec, a) != _build_proclist_h(spec, b)


@pytest.mark.parametrize("model", MODELS)
def test_committed_proclist_matches_regeneration(model: str, tmp_path: Path) -> None:
    """The committed generated/ pair is what the current emitter writes."""
    spec_path = _spec_path(model)
    spec = load(spec_path)
    procs = build_processes(spec, spec_path, log=lambda _m: None)
    gen = spec_path.parent / "generated"
    assert (gen / "proclist.c").read_text() == _build_proclist_c(procs, spec)
    assert (gen / "proclist.h").read_text() == _build_proclist_h(spec, procs)


_GEN_SNIPPET = r"""
import sys
from pathlib import Path
from pylatkmc import load
from pylatkmc.codegen import generate
spec_path, out = Path(sys.argv[1]), Path(sys.argv[2])
generate(load(spec_path), out, spec_path=spec_path)
"""


def test_channel_block_is_byte_identical_across_hash_seeds(tmp_path: Path) -> None:
    outs = []
    for seed in ("1", "424242"):
        out = tmp_path / f"seed_{seed}"
        subprocess.run(
            [sys.executable, "-c", _GEN_SNIPPET, str(DISS_DEMO), str(out)],
            env={**os.environ, "PYTHONHASHSEED": seed, "PYTHONPATH": str(REPO_ROOT)},
            check=True,
            capture_output=True,
        )
        outs.append(out)
    assert (outs[0] / "proclist.h").read_bytes() == (outs[1] / "proclist.h").read_bytes()
    assert "dissolution_ni" in (outs[0] / "proclist.h").read_text()


@pytest.mark.skipif(shutil.which("cc") is None, reason="cc not on PATH")
def test_channel_tables_compile_werror(tmp_path: Path) -> None:
    """With PYLATKMC_OBSERVE_TABLES the tables compile cleanly (-Werror) and
    their sizes agree with the generated enum."""
    gen = REPO_ROOT / "models" / "ni_dissolution_demo" / "generated"
    probe = tmp_path / "probe.c"
    probe.write_text(
        "#define PYLATKMC_OBSERVE_TABLES\n"
        '#include "proclist.h"\n'
        "_Static_assert(sizeof pylatkmc_channel_names / sizeof *pylatkmc_channel_names\n"
        '               == PYLATKMC_N_CHANNELS, "names");\n'
        "_Static_assert(sizeof pylatkmc_proc_channel / sizeof *pylatkmc_proc_channel\n"
        '               == PYLATKMC_N_PROC_CHANNELS, "ids");\n'
        "int probe(int p) { return pylatkmc_channel_names[pylatkmc_proc_channel[p]][0]; }\n"
    )
    res = subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
         "-I", str(gen), "-I", str(REPO_ROOT / "runtime" / "src" / "core"),
         "-c", str(probe), "-o", str(tmp_path / "probe.o")],
        capture_output=True, text=True,
    )  # fmt: skip
    assert res.returncode == 0, res.stderr


def test_cli_info_lists_channels(capsys: pytest.CaptureFixture[str]) -> None:
    from pylatkmc.cli import main

    assert main(["info", str(DISS_DEMO)]) == 0
    out = capsys.readouterr().out
    assert "channels:        9" in out
    lines = [
        ln.split() for ln in out.splitlines() if re.match(r"^\s+\d+\s+\w+\s+\d+ Processes", ln)
    ]
    assert [ln[1] for ln in lines] == sorted(ln[1] for ln in lines)
    assert [int(ln[0]) for ln in lines] == list(range(9))
    assert lines[0][1] == "dissolution_cr"
