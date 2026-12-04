"""tools/gen_reach_template.py: the reach template of a generated touchup_a.

* READ / SHELL 12 / 13 on the B1 and tier1_nife_w9 fixtures, and on a hoisted
  landing-site gate as the decision-tree emitter writes it.
* Anything the runtime cannot model is rejected with its line: nn2 shells
  (ni_example and the other committed models), other arrays, other forms.
* CMake runs the tool for on-builds only and writes into the build directory.
* Superset: every anchor whose enrolments change when one site's species
  flips has that site in its reach. A 1NN-only reach fails this.
"""

from __future__ import annotations

import ctypes
import re
import subprocess
import sys
from collections.abc import Iterable
from pathlib import Path

import pytest

from pylatkmc.decision_tree import compile_decision_tree
from pylatkmc.translator import BULK_1NN_DIRS, FamilyBucketRow, translate_simple_hop_family

from ._incremental_helpers import (
    B1,
    B1_PHI,
    FIXTURES,
    REPO_ROOT,
    RUNTIME,
    TEST_HASH,
    Kmcinit,
    Sim,
    configure,
    make_slab,
    runtime_lib,
    source_tree,
)

TOOL = REPO_ROOT / "tools" / "gen_reach_template.py"
TIER1 = "tier1_nife_w9"
FIRST_NEIGHBOURS = [f"NC_NN1_{d}" for d in ("PX", "MX", "PY", "MY")] + [
    f"NC_NN1_{z}_{xy}" for z in ("DOWN", "UP") for xy in ("PP", "PM", "MP", "MM")
]


def _codes_in_enum() -> list[str]:
    text = (RUNTIME / "core" / "coord_codes.h").read_text()
    body = text[text.index("typedef enum {") : text.index("} NeighbourCode;")]
    return re.findall(r"^\s+(NC_\w+)\s*(?:=\s*0)?\s*,", body, re.M)


def _tool(proclist: Path, out: Path) -> subprocess.CompletedProcess:
    cmd = [sys.executable, "-I", str(TOOL), str(proclist), str(out)]
    return subprocess.run(cmd, capture_output=True, text=True)


def _template(header: Path) -> tuple[list[str], list[str]]:
    text = header.read_text()
    out = []
    for name in ("READ", "SHELL"):
        listed = re.search(rf"PT_{name}_CODES\[\] = \{{([^}}]*)\}};", text).group(1)
        count = int(re.search(rf"PT_N_{name} = (\d+);", text).group(1))
        out.append(re.findall(r"NC_\w+", listed)[:count])
        assert len(out[-1]) == count
    return out[0], out[1]


@pytest.mark.parametrize("model", [B1, TIER1])
def test_fixture_template_is_12_13(model: str, tmp_path: Path) -> None:
    out = tmp_path / "pt_reach_template.h"
    res = _tool(FIXTURES / model / "generated" / "proclist.c", out)
    assert res.returncode == 0, res.stderr
    assert _template(out) == (FIRST_NEIGHBOURS, ["NC_ANCHOR", *FIRST_NEIGHBOURS])


def test_hoisted_gate_is_understood(tmp_path: Path) -> None:
    """op=ge anchor counts (hop landing-site gate) are nn1 reads at the anchor."""
    # One synthetic nn1-only bucket: the catalogue's own buckets count nn2 too.
    rows = [FamilyBucketRow("bulk_1NN_inplane", "nv1=3", 1, 0.5, 0.0, 0.5, 0.5, None)]
    procs = translate_simple_hop_family(
        rows, "bulk_1NN_inplane", BULK_1NN_DIRS, "Ni", 1e13, 600.0, min_final_coordination=1
    )
    assert len(procs) == len(BULK_1NN_DIRS)
    body = compile_decision_tree(procs, "touchup_a")
    assert "_sp < SP_COUNT" in body
    src = tmp_path / "proclist.c"
    src.write_text(body + "\n")
    out = tmp_path / "pt_reach_template.h"
    res = _tool(src, out)
    assert res.returncode == 0, res.stderr
    read, shell = _template(out)
    assert read == FIRST_NEIGHBOURS
    assert "NC_ANCHOR" in shell


@pytest.mark.parametrize("model", ["ni_example", "ni_dissolution_demo", "ni_fe_cr_v1"])
def test_nn2_shell_models_are_rejected_with_the_line(model: str, tmp_path: Path) -> None:
    src = REPO_ROOT / "models" / model / "generated" / "proclist.c"
    out = tmp_path / "pt_reach_template.h"
    res = _tool(src, out)
    assert res.returncode != 0
    assert not out.exists()
    lineno = int(re.search(r"proclist\.c:(\d+):", res.stderr).group(1))
    line = src.read_text().split("\n")[lineno - 1].strip()
    assert "nn2_offsets" in line or "nn2_indices" in line
    assert line in res.stderr
    assert "second-neighbour" in res.stderr


_LOOP = "for (int _i = lat->nn1_offsets[_m]; _i < lat->nn1_offsets[_m + 1]; ++_i) {"
_DOCTORED = {
    "other lattice array": (_LOOP, "if (lat->layer_index[site] > 0) {"),
    "other state array": (_LOOP, "if (st->vac_idx_of[site] < 0) {"),
    "nested coord": (
        "int _m = site;",
        "int _m = lat->coord_table[lat->coord_table[site] * N_NEIGHBOUR_CODES + NC_NN1_PX];",
    ),
    "unknown coord code": (
        "int _m = site;",
        "int _m = lat->coord_table[site * N_NEIGHBOUR_CODES + NC_NN3_PX];",
    ),
    "second hop": ("int _m = site;", "int _m = lat->nn1_indices[site];"),
    "alias": ("int _m = site;", "const uint8_t *occ = st->species;"),
    "undeclared counter": (_LOOP, "if (nr_elsewhere == 1) {"),
    "code between comments": (
        "/* shell-count loops for bucket-key gating */",
        "/* a */ int q = st->species[0]; /* b */",
    ),
    "preprocessor": ("int _m = site;", '#include "more_reads.h"'),
}


@pytest.mark.parametrize("case", sorted(_DOCTORED))
def test_doctored_read_is_rejected_with_the_line(case: str, tmp_path: Path) -> None:
    old, new = _DOCTORED[case]
    text = (FIXTURES / B1 / "generated" / "proclist.c").read_text()
    at = text.index(old, text.index(_SIGNATURE))
    src = tmp_path / "proclist.c"
    src.write_text(text[:at] + new + text[at + len(old) :])
    out = tmp_path / "pt_reach_template.h"
    out.write_text("stale\n")
    res = _tool(src, out)
    assert res.returncode != 0
    lineno = text[:at].count("\n") + 1
    assert f"proclist.c:{lineno}:" in res.stderr
    assert new in res.stderr
    assert not out.exists(), "a rejected proclist must not leave a template behind"


@pytest.mark.parametrize("where", ["on the signature line", "inside the body"])
def test_commented_out_body_is_not_read(where: str, tmp_path: Path) -> None:
    """An old body in a comment is no code: the live one still gives 12 / 13."""
    text = (FIXTURES / B1 / "generated" / "proclist.c").read_text()
    at = text.index(_SIGNATURE) + len(_SIGNATURE)
    if where == "inside the body":
        at = text.index("\n        case SP_VACANT:", at)
    old_body = " /* old body\n    avail_sites_add(as, P_old, site);\n}\n*/"
    src = tmp_path / "proclist.c"
    src.write_text(text[:at] + old_body + text[at:])
    out = tmp_path / "pt_reach_template.h"
    res = _tool(src, out)
    assert res.returncode == 0, res.stderr
    assert _template(out) == (FIRST_NEIGHBOURS, ["NC_ANCHOR", *FIRST_NEIGHBOURS])


def test_enrolment_away_from_the_anchor_is_rejected(tmp_path: Path) -> None:
    text = (FIXTURES / B1 / "generated" / "proclist.c").read_text()
    start = text.index(_SIGNATURE)
    add = re.compile(r"(avail_sites_add\(as, \w+, )site\);").search(text, start)
    src = tmp_path / "proclist.c"
    src.write_text(text[: add.start()] + add.group(1) + "_m);" + text[add.end() :])
    res = _tool(src, tmp_path / "pt_reach_template.h")
    assert res.returncode != 0
    assert f"proclist.c:{text[: add.start()].count(chr(10)) + 1}:" in res.stderr


def test_non_ascii_in_comments_and_literals_is_accepted(tmp_path: Path) -> None:
    src = tmp_path / "proclist.c"
    head = '/* caf\u00e9 \u2192 */ static const char *note = "\u2192";  // \u2192\n'
    src.write_text(_touchup(*_COUNT, before=head))
    res = _tool(src, tmp_path / "pt_reach_template.h")
    assert res.returncode == 0, res.stderr


def test_undecodable_proclist_leaves_no_template(tmp_path: Path) -> None:
    src = tmp_path / "proclist.c"
    src.write_bytes(b"/* \xff */\n")
    out = tmp_path / "pt_reach_template.h"
    out.write_text("stale\n")
    res = _tool(src, out)
    assert res.returncode == 1
    assert "Traceback" not in res.stderr
    assert not out.exists()


def test_proclist_without_a_readable_touchup_is_rejected(tmp_path: Path) -> None:
    src = tmp_path / "proclist.c"
    out = tmp_path / "pt_reach_template.h"
    head = "void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {\n"
    for text in ("int x;\n", head, head + "}\n"):  # none, unterminated, enrols nothing
        src.write_text(text)
        assert _tool(src, out).returncode != 0
        assert not out.exists()


def test_code_list_matches_the_enum() -> None:
    codes = _codes_in_enum()
    assert len(codes) == 23
    listed = re.search(r"^CODES = \((.*?)^\)", TOOL.read_text(), re.M | re.S).group(1)
    assert re.findall(r"NC_\w+", listed) == codes


def _touchup(*body: str, before: str = "") -> str:
    """A proclist holding a small touchup_a with `body` as its lines."""
    head = "void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {"
    return before + "\n".join([head, *(f"    {line}" for line in body), "}", ""])


_COUNT = (
    "{",
    "int nr_v = -1;  /* sentinel: stub-site mover → no match */",
    "{",
    "int _m = site;",
    "if (_m >= 0 && _m < lat->n_sites) {",
    "nr_v = 0;",
    _LOOP,
    "if (st->species[lat->nn1_indices[_i]] == SP_VACANT) nr_v++;",
    "}",
    "}",
    "}",
    "if (nr_v == 1) avail_sites_add(as, P_a, site);",
    "}",
)
_SIGNATURE = "void touchup_a(const Lattice *lat, const State *st, AvailSites *as, int site) {"
_OTHER_LAYOUT = (
    "void touchup_a (const Lattice *lat, const State *st, AvailSites *as, int site)\n"
    "{ avail_sites_add(as, st->species[7], site); }\n"
)
_DECOY_BODY = f"{_SIGNATURE}\n    avail_sites_add(as, P_a, site);\n}}\n"
_PARENTHESISED = (
    "void (touchup_a)(const Lattice *lat, const State *st, AvailSites *as, int site)\n"
    "{ avail_sites_add(as, st->species[7], site); }\n"
)
_BROKEN = {
    "decoy in a comment": f"/*\n{_SIGNATURE}\n    avail_sites_add(as, P_a, site);\n}}\n*/\n"
    + _OTHER_LAYOUT,
    "decoy under #if 0": f"#if 0\n{_SIGNATURE}\n    avail_sites_add(as, P_a, site);\n}}\n#endif\n"
    + _OTHER_LAYOUT,
    "two definitions": _touchup(*_COUNT) + _OTHER_LAYOUT,
    "macro": _touchup(*_COUNT, before="#define SP_VACANT st->species[7]\n"),
    "unknown include": _touchup(*_COUNT, before='#include "extra_reads.h"\n'),
    "shell loop without the stub guard": _touchup(*_COUNT[:4], *_COUNT[6:9], *_COUNT[10:]),
    "case inside the loop": _touchup(*_COUNT[:7], "case SP_FE:", *_COUNT[7:]),
    "neighbour read outside the loop": _touchup(_COUNT[1], _COUNT[7], *_COUNT[11:12]),
    "other definition in parentheses": _DECOY_BODY + _PARENTHESISED,
    "spliced line comment": "// old \\\n" + _DECOY_BODY,
    "spliced block comment": "/\\\n*\n" + _DECOY_BODY + "*\\\n/\n" + _PARENTHESISED,
    "trigraph": "// old ??/\n" + _DECOY_BODY,
    "byte order mark": '\ufeff#include "extra_reads.h"\n' + _DECOY_BODY,
    "U+180E before a directive": "\u180e#define P_a (st->species[7])\n" + _DECOY_BODY,
    "non-ASCII in code": "static int caf\u00e9;\n" + _DECOY_BODY,
    "counter named after avail_sites_add": _touchup(
        "if (nr_avail_sites_add_total == 1) avail_sites_add(as, P_a, site);"
    ),
    "NUL before a directive": "\0#define P_a (st->species[7])\n" + _DECOY_BODY,
    "comment marks inside strings": 'static const char *a = "/*";\n'
    "#define P_a (st->species[7])\n"
    'static const char *b = "*/";\n' + _DECOY_BODY,
    "unclosed comment": _DECOY_BODY + "/* never closed\n",
    "undeclared counter at body level": _touchup("if (nr_v == 1) avail_sites_add(as, P_a, site);"),
    "counter out of its block": _touchup(
        "{",
        _COUNT[1],
        "}",
        "if (nr_v == 1) avail_sites_add(as, P_a, site);",
    ),
    "counter declared in a switch, before its cases": _touchup(
        "switch (st->species[site]) {",
        _COUNT[1],
        "case SP_FE:",
        "avail_sites_add(as, P_a, site);",
        "break;",
        "}",
    ),
    "stub guard without a centre": _touchup(*_COUNT[:3], *_COUNT[4:]),
    # A guard straight after the closed block: placement alone would accept it.
    "centre with nothing after it": _touchup(
        "{",
        _COUNT[1],
        "{",
        "int _m = site;",
        "}",
        *_COUNT[4:10],
        *_COUNT[11:],
    ),
    "unknown species name": _touchup(
        *_COUNT[:7], _COUNT[7].replace("SP_VACANT", "SP_X"), *_COUNT[8:]
    ),
    "indented closing brace": _touchup(*_COUNT[:-1], "}", "}", "int q = st->species[7];"),
}


def test_minimal_body_is_accepted(tmp_path: Path) -> None:
    """The reference for the broken bodies below."""
    src = tmp_path / "proclist.c"
    src.write_text(_touchup(*_COUNT, before='#include "state.h"\n'))
    out = tmp_path / "pt_reach_template.h"
    res = _tool(src, out)
    assert res.returncode == 0, res.stderr
    assert _template(out) == ([], ["NC_ANCHOR"])


@pytest.mark.parametrize("case", sorted(_BROKEN))
def test_broken_structure_is_rejected(case: str, tmp_path: Path) -> None:
    src = tmp_path / "proclist.c"
    src.write_text(_BROKEN[case])
    out = tmp_path / "pt_reach_template.h"
    res = _tool(src, out)
    assert res.returncode != 0, f"{case}: accepted as {res.stdout}"
    assert not out.exists()


@pytest.mark.parametrize("which", ["first", "middle", "last"])
def test_inner_brace_at_column_0_does_not_end_the_body(which: str, tmp_path: Path) -> None:
    """One lost indent is still valid C: it must not silently shrink the reach."""
    lines = (FIXTURES / B1 / "generated" / "proclist.c").read_text().split("\n")
    start = lines.index(_SIGNATURE)
    end = lines.index("}", start)
    inner = [i for i in range(start, end) if lines[i].strip() == "}"]
    at = {"first": inner[0], "middle": inner[len(inner) // 2], "last": inner[-1]}[which]
    lines[at] = "}"
    src = tmp_path / "proclist.c"
    src.write_text("\n".join(lines))
    out = tmp_path / "pt_reach_template.h"
    res = _tool(src, out)
    assert res.returncode != 0, res.stdout
    assert f"proclist.c:{at + 1}:" in res.stderr
    assert not out.exists()


# ---------------------------------------------------------------------------
# CMake
# ---------------------------------------------------------------------------

ON = ("-DPYLATKMC_INCREMENTAL=ON", f"-DPYLATKMC_BUILD_HASH={TEST_HASH}")


def test_on_build_writes_the_header_into_the_build_dir(tmp_path: Path) -> None:
    tree = source_tree(tmp_path / "src")
    build = tmp_path / "build"
    res = configure(tree, build, *ON)
    assert res.returncode == 0, res.stderr
    assert _template(build / "incremental" / "pt_reach_template.h")[0] == FIRST_NEIGHBOURS
    assert not list((tree / "models").rglob("pt_reach_template.h"))

    # The check repeats when the proclist changes, with no manual reconfigure.
    proclist = tree / "models" / B1 / "generated" / "proclist.c"
    proclist.write_text(proclist.read_text().replace("int _m = site;", "int _m = site + 1;"))
    res = subprocess.run(["cmake", "--build", str(build)], capture_output=True, text=True)
    assert res.returncode != 0
    assert "int _m = site + 1;" in res.stdout + res.stderr


def test_nn2_model_fails_configure_on_but_not_off(tmp_path: Path) -> None:
    model = "ni_example"
    tree = source_tree(tmp_path / "src", model, REPO_ROOT / "models" / model)
    on = configure(tree, tmp_path / "build_on", *ON, model=model)
    assert on.returncode != 0
    assert re.search(r"proclist\.c:\d+:", on.stderr)
    assert "nn2_offsets" in on.stderr
    off = configure(tree, tmp_path / "build_off", model=model)
    assert off.returncode == 0, off.stderr
    assert not list((tmp_path / "build_off").rglob("pt_reach_template.h"))


# ---------------------------------------------------------------------------
# Superset check
# ---------------------------------------------------------------------------


def _reaches(sim: Sim, slab: Kmcinit, read: list[str], shell: list[str]) -> list[set[int]]:
    """anchor + nn1(anchor) + READ codes + nn1 of each SHELL centre, per anchor."""
    code = {c: i for i, c in enumerate(_codes_in_enum())}
    table, width, n = sim.lib.inc_test_coord_table(sim.h), len(code), sim.n_sites

    def resolve(a: int, codes: Iterable[str]) -> list[int]:
        # An absent neighbour is the stub site n_sites, whose species never changes.
        return [t for c in codes if (t := table[a * width + code[c]]) < n]

    out = []
    for a in range(n):
        reach = {a, *slab.nn1(a), *resolve(a, read)}
        for centre in resolve(a, shell):
            reach.update(slab.nn1(centre))
        out.append(reach)
    return out


def _flip_outside_reach(sim: Sim, reaches: dict[str, list[set[int]]]) -> tuple[int, dict]:
    """Flip every site to each other species in turn: (n changed anchors, misses per reach)."""
    lib, n, P = sim.lib, sim.n_sites, sim.n_procs
    buf = (ctypes.c_uint8 * (n * P))()
    lib.inc_test_full_rebuild(sim.h, buf)
    base = bytes(buf)
    base_rows = [base[a * P : (a + 1) * P] for a in range(n)]
    species = sim.species()
    n_changed, misses = 0, dict.fromkeys(reaches, 0)
    for s in range(n):
        for other in {0, 1, 2} - {species[s]}:  # both models: Vacant, Ni, Fe
            assert lib.inc_test_set_species(sim.h, s, other) == 0
            lib.inc_test_full_rebuild(sim.h, buf)
            now = bytes(buf)
            for a in range(n):
                if now[a * P : (a + 1) * P] != base_rows[a]:
                    n_changed += 1
                    for name, reach in reaches.items():
                        misses[name] += s not in reach[a]
            assert lib.inc_test_set_species(sim.h, s, species[s]) == 0
    assert sim.species() == species
    return n_changed, misses


@pytest.mark.parametrize("steps", [0, 3000], ids=["pristine", "rough"])
@pytest.mark.parametrize(("model", "phi"), [(B1, B1_PHI), (TIER1, 3.30)])
def test_reach_is_a_superset_and_1nn_only_is_not(
    model: str, phi: float, steps: int, tmp_path: Path
) -> None:
    out = tmp_path / "pt_reach_template.h"
    res = _tool(FIXTURES / model / "generated" / "proclist.c", out)
    assert res.returncode == 0, res.stderr
    read, shell = _template(out)

    lib = runtime_lib(tmp_path, model=model)
    path = make_slab(tmp_path / "slab.kmcinit", "b1_8x8x10" if model == B1 else "tier1_8x8x10")
    slab = Kmcinit.read(path)
    with Sim(lib, path, phi=phi) as sim:
        if steps:
            rc = lib.inc_test_run(sim.h, steps)
            assert rc == 0, rc
        reaches = {
            "template": _reaches(sim, slab, read, shell),
            "1NN only": _reaches(sim, slab, [], []),
        }
        n_changed, misses = _flip_outside_reach(sim, reaches)
    assert n_changed > 1000
    assert misses["template"] == 0
    assert misses["1NN only"] > 0, "negative control: a 1NN-only reach must fail"
