"""Configurable dissolution rate law (``[dissolution].rate_law``).

Covers:
  * the ``DissolutionSpec`` validator (``ceiling_Hz`` required and > ``nu_E_Hz``
    under ``tafel_ceiling``; forbidden under ``clamped``) and the TOML loader;
  * byte-identity of the DEFAULT law: regenerating the committed
    ``ni_dissolution_demo`` reproduces its committed ``generated/proclist.{c,h}``,
    the fixture's default header keeps its pre-``rate_law`` sha256, and an
    explicit ``rate_law = "clamped"`` equals the key omitted;
  * the ``tafel_ceiling`` emission (proclist.c law-independent; the law tag,
    ceiling #define and ``rateconst_eval`` slots in proclist.h), byte-identical
    at hop gate m = 0 to the header emitted by the original rate-law commit
    (6db9eb6, the Pub 3 A12 pin; the header only), and well-formed beside the hop
    gate (m = 1);
  * codegen determinism across PYTHONHASHSEED with both laws and the gate on;
  * the Python law mirror (``dissolution_rate_law``) on the Pub-3 Tier-1 numbers;
  * C <-> Python agreement: the generated ``rateconst_eval`` (compiled via cc +
    ctypes) matches ``dissolution_rate_law.dissolution_rate_with_law`` under both
    laws, and hop (non-electrochemical) rates are bit-identical across laws.
"""

from __future__ import annotations

import ctypes
import hashlib
import math
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest
from pydantic import ValidationError

from pylatkmc import codegen, loader
from pylatkmc import dissolution_rate as dr
from pylatkmc import dissolution_rate_law as drl
from pylatkmc.spec import DissolutionSpec

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
RUNTIME_CORE = REPO_ROOT / "runtime" / "src" / "core"
NI_EXAMPLE_CSV = REPO_ROOT / "models" / "ni_example" / "data" / "rate_lookup_table_family.csv"

DISS_DEMO_DIR = REPO_ROOT / "models" / "ni_dissolution_demo"
DISS_DEMO_SPEC = DISS_DEMO_DIR / "ni_dissolution_demo.kmcspec.toml"

# Golden sha256s of the fixture's proclist.h at hop gate m = 0 (proclist.c is
# not pinned: it tracks the catalogue/translator, and the committed-model check
# below covers the default law end to end). The header depends only on the
# spec name, kB, the gate and the rate law, so these move only on an
# INTENTIONAL template change; re-baseline from a regeneration and say so in
# the commit. Both are hashed without the observation channel table
# (_without_channel_block), which the observe hooks append at the end of the
# header; it holds only channel metadata read by PYLATKMC_OBSERVE builds.
#   default: the pre-rate_law header (pylatkmc 5cf8fb5 and 42a5378 emit it).
#   tafel_ceiling (ceiling 1e13): the proclist.h that the original rate-law
#   commit 6db9eb6 (origin/SK_dissolution_rate_law, the Pub 3 A12 pin) emits.
#   Only that header is matched; proclist.c, the translator and the runtime
#   here are not 6db9eb6's, so A12 rebuilds still need 6db9eb6 itself.
GOLDEN_DEFAULT_H_SHA256 = "3046c99ff8e2b5674e67131944861e40717635e0e8fc10fe101c048c5130c0bf"
GOLDEN_TAFEL_CEILING_H_SHA256 = "7dcd640f0e8a5ca9646464e12e7b6bc6b75c4996237178813bfd8bd756b61c15"
# sha256 of models/ni_dissolution_demo/generated/proclist.c (hop gate m = 0,
# default law), committed in 7ae3ef0. Hermetic: the committed-model check
# below compares a regeneration with the committed file, which a regeneration
# committed together with an emitter change would also pass. Re-pin only with
# an intentional proclist.c change, and say so in the commit.
GOLDEN_DISS_DEMO_C_SHA256 = "35a313e5d61708f85ba9d80238c34630ef565c185598b2cb396c9c8f12b02bbe"

# Pub-3 Tier-1 w9 dissolution energetics (epsilon_table_tier1_w9.toml).
EPS_FE_FE = 0.33388
EPS_FE_NI = 0.36357
T_TIER1 = 623.0
PHI_TIER1 = 3.30

_FIXTURE_EPS_TOML = f"""\
[meta]
nu_E_Hz = 1.0e4
default_phi_eV = 0.0
min_coordination = 1
max_coordination = 9

[epsilon_eV_per_bond]
"Fe-Fe" = {EPS_FE_FE}
"Fe-Ni" = {EPS_FE_NI}
"Ni-Ni" = {EPS_FE_NI}
"""

_FIXTURE_SPEC_TOML = """\
name    = "golden_dissolution"
lattice = "fcc"
species = ["Vacant", "Ni", "Fe"]

[[shells]]
name = "nn1"
cutoff_mult = 1.05

[[shells]]
name = "nn2"
cutoff_mult = 1.50

[[key.axes]]
name = "mover_species"
kind = "enum"
max  = 2
skip_vacant = true

[[key.axes]]
name  = "n_vac_nn1"
kind  = "count"
shell = "nn1"
match = "vac"
max   = 8

[rate_data]
family_table    = "{csv}"
temperature_K   = 623.0
k0_Hz           = 1.0e13
prefactor_style = "htst"
{gate_lines}
[dissolution]
enabled          = true
epsilon_table    = "eps.toml"
nu_E_Hz          = 1.0e4
default_phi_eV   = 0.0
min_coordination = 1
max_coordination = 9
shell            = "1nn"
{law_lines}"""


def write_fixture(dirpath: Path, law_lines: str = "", m: int = 0) -> Path:
    """Write the golden dissolution-bearing fixture spec (+ ε table) into
    ``dirpath`` and return the spec path. Hops come from the vendored
    ni_example catalogue; dissolution covers Ni and Fe movers, n = 1..9.
    ``m > 0`` turns the hop landing-site gate on."""
    dirpath.mkdir(parents=True, exist_ok=True)
    (dirpath / "eps.toml").write_text(_FIXTURE_EPS_TOML)
    spec_path = dirpath / "golden_dissolution.kmcspec.toml"
    gate_lines = f"hop_min_final_coordination = {m}\n" if m else ""
    spec_path.write_text(
        _FIXTURE_SPEC_TOML.format(
            csv=NI_EXAMPLE_CSV.as_posix(), law_lines=law_lines, gate_lines=gate_lines
        )
    )
    return spec_path


def _generate(dirpath: Path, law_lines: str = "", m: int = 0) -> tuple[bytes, bytes]:
    spec_path = write_fixture(dirpath, law_lines, m)
    spec = loader.load(spec_path)
    out = dirpath / "generated"
    codegen.generate(spec, out, spec_path=spec_path)
    return (out / "proclist.c").read_bytes(), (out / "proclist.h").read_bytes()


def _sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


_CHANNEL_BLOCK_START = b"/* Observation channels. GENERATED"
_CHANNEL_BLOCK_END = b"#endif /* PYLATKMC_OBSERVE_TABLES */\n\n"


def _without_channel_block(h: bytes) -> bytes:
    """proclist.h minus the observation channel table (observe-only metadata
    appended after the rate-law slots), so the header goldens keep matching
    the pre-observe headers they were taken from."""
    start, end = h.index(_CHANNEL_BLOCK_START), h.index(_CHANNEL_BLOCK_END)
    assert h.count(_CHANNEL_BLOCK_START) == 1 and start < end
    return h[:start] + h[end + len(_CHANNEL_BLOCK_END) :]


# --------------------------------------------------------------------------
# Validator + loader
# --------------------------------------------------------------------------


def test_default_rate_law_is_clamped(tmp_path: Path) -> None:
    d = DissolutionSpec(epsilon_table=tmp_path / "eps.toml")
    assert d.rate_law == "clamped"
    assert d.ceiling_Hz is None


def test_tafel_ceiling_accepts_valid_ceiling(tmp_path: Path) -> None:
    d = DissolutionSpec(
        epsilon_table=tmp_path / "eps.toml", rate_law="tafel_ceiling", ceiling_Hz=1.0e13
    )
    assert d.rate_law == "tafel_ceiling"
    assert d.ceiling_Hz == 1.0e13


@pytest.mark.parametrize(
    "kwargs",
    [
        {"rate_law": "tafel_ceiling"},  # ceiling missing
        {"rate_law": "tafel_ceiling", "ceiling_Hz": 1.0e4},  # == nu_E
        {"rate_law": "tafel_ceiling", "ceiling_Hz": 5.0e3},  # < nu_E
        {"rate_law": "tafel_ceiling", "ceiling_Hz": math.inf},  # not finite
        {"rate_law": "tafel_ceiling", "ceiling_Hz": math.nan},  # not finite
        {"rate_law": "clamped", "ceiling_Hz": 1.0e13},  # ceiling under clamped
        {"ceiling_Hz": 1.0e13},  # ceiling under the default (clamped) law
        {"rate_law": "tafel"},  # unknown law
    ],
)
def test_rate_law_validator_rejects(tmp_path: Path, kwargs: dict[str, object]) -> None:
    with pytest.raises(ValidationError):
        DissolutionSpec(epsilon_table=tmp_path / "eps.toml", nu_E_Hz=1.0e4, **kwargs)


def test_loader_reads_rate_law(tmp_path: Path) -> None:
    spec_path = write_fixture(
        tmp_path, 'rate_law         = "tafel_ceiling"\nceiling_Hz       = 1.0e13\n'
    )
    spec = loader.load(spec_path)
    assert spec.dissolution is not None
    assert spec.dissolution.rate_law == "tafel_ceiling"
    assert spec.dissolution.ceiling_Hz == 1.0e13
    assert codegen.dissolution_rate_law(spec) == ("tafel_ceiling", 1.0e13)


# --------------------------------------------------------------------------
# Default law: byte-identical to the pre-rate_law pin
# --------------------------------------------------------------------------


def test_default_law_regenerates_committed_dissolution_demo(tmp_path: Path) -> None:
    """ni_dissolution_demo (no rate_law key = the default law) regenerates to
    exactly its committed generated/proclist.{c,h}."""
    spec = loader.load(DISS_DEMO_SPEC)
    assert spec.dissolution is not None and spec.dissolution.enabled
    assert codegen.dissolution_rate_law(spec) == ("clamped", None)
    out = tmp_path / "generated"
    codegen.generate(spec, out, spec_path=DISS_DEMO_SPEC)
    for name in ("proclist.c", "proclist.h"):
        committed = (DISS_DEMO_DIR / "generated" / name).read_bytes()
        assert (out / name).read_bytes() == committed, (
            f"default-law {name} differs from committed models/ni_dissolution_demo/generated/"
        )


def test_dissolution_demo_proclist_c_matches_pin(tmp_path: Path) -> None:
    """The m = 0 ni_dissolution_demo proclist.c, committed and regenerated,
    has the pinned sha256."""
    committed = (DISS_DEMO_DIR / "generated" / "proclist.c").read_bytes()
    assert _sha(committed) == GOLDEN_DISS_DEMO_C_SHA256, "committed proclist.c moved"
    spec = loader.load(DISS_DEMO_SPEC)
    assert spec.rate_data.hop_min_final_coordination == 0
    codegen.generate(spec, tmp_path / "generated", spec_path=DISS_DEMO_SPEC)
    regenerated = (tmp_path / "generated" / "proclist.c").read_bytes()
    assert _sha(regenerated) == GOLDEN_DISS_DEMO_C_SHA256, "regenerated proclist.c drifted"


def test_dissolution_spec_rejects_unknown_keys(tmp_path: Path) -> None:
    """A misspelt key must not silently fall back to the default law."""
    with pytest.raises(ValidationError, match="ceiling_hz"):
        DissolutionSpec(
            epsilon_table=tmp_path / "eps.toml", rate_law="tafel_ceiling", ceiling_hz=1.0e13
        )
    spec_path = write_fixture(tmp_path, 'ratelaw = "tafel_ceiling"\n')
    with pytest.raises(ValidationError, match="ratelaw"):
        loader.load(spec_path)


def test_tafel_ceiling_codegen_warns_about_the_prefactor_override(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    _generate(tmp_path / "tafel", _TAFEL_LINES)
    out = capsys.readouterr().out
    assert "physics.dissolution_prefactor_Hz" in out and "bypasses it" in out
    # The cap follows the exponential: only barriers up to kT*ln(prefactor/ceiling)
    # are pinned, so the warning must not claim every rate is.
    assert "after the exponential" in out and "kB*T*ln(prefactor/ceiling_Hz)" in out
    assert "pins every dissolution rate" not in out
    _generate(tmp_path / "default")
    assert "dissolution_prefactor_Hz" not in capsys.readouterr().out


def test_default_law_header_matches_pre_rate_law_golden(tmp_path: Path) -> None:
    _, h = _generate(tmp_path / "default")
    assert _sha(_without_channel_block(h)) == GOLDEN_DEFAULT_H_SHA256, (
        "default-law proclist.h drifted"
    )


def test_explicit_clamped_is_byte_identical_to_omitted(tmp_path: Path) -> None:
    c0, h0 = _generate(tmp_path / "omitted")
    c1, h1 = _generate(tmp_path / "explicit", 'rate_law         = "clamped"\n')
    assert c1 == c0
    assert h1 == h0


# --------------------------------------------------------------------------
# tafel_ceiling emission
# --------------------------------------------------------------------------

_TAFEL_LINES = 'rate_law         = "tafel_ceiling"\nceiling_Hz       = 1.0e13\n'


def test_tafel_ceiling_emission(tmp_path: Path) -> None:
    c0, h0 = _generate(tmp_path / "default")
    c1, h1 = _generate(tmp_path / "tafel", _TAFEL_LINES)
    # The rate table / decision tree / apply functions are law-independent.
    assert c1 == c0
    h0s, h1s = h0.decode(), h1.decode()
    assert h1s != h0s
    assert "#define PYLATKMC_DISSOLUTION_CEILING_HZ 10000000000000.0\n" in h1s
    assert "Dissolution rate law: tafel_ceiling" in h1s
    assert "PYLATKMC_DISSOLUTION_CEILING_HZ" not in h0s
    # Exactly one rateconst_eval; the RateConst layout line + size assert unchanged.
    assert h1s.count("static inline double rateconst_eval(") == 1
    for line in h0s.splitlines():
        if line.startswith("typedef struct {") or line.startswith("_Static_assert("):
            assert line in h1s.splitlines()
    # Every default line except the clamped rateconst_eval block survives, in order.
    clamped_block = set(codegen._RATECONST_EVAL_CLAMPED.splitlines())
    kept = [ln for ln in h0s.splitlines() if ln not in clamped_block]
    it = iter(h1s.splitlines())
    assert all(any(ln == x for x in it) for ln in kept)


def test_tafel_ceiling_header_matches_6db9eb6_golden(tmp_path: Path) -> None:
    """At m = 0 the slot-based emission reproduces 6db9eb6's tafel_ceiling
    proclist.h. Only the header: A12 rebuilds still need 6db9eb6."""
    _, h = _generate(tmp_path / "tafel", _TAFEL_LINES)
    assert _sha(_without_channel_block(h)) == GOLDEN_TAFEL_CEILING_H_SHA256


_GATE_DEFINE = "#define PYLATKMC_HOP_MIN_FINAL_COORDINATION 1\n"
_CEILING_DEFINE = "#define PYLATKMC_DISSOLUTION_CEILING_HZ 10000000000000.0\n"


@pytest.mark.parametrize("law_lines", ["", _TAFEL_LINES], ids=["clamped", "tafel_ceiling"])
def test_rate_law_with_hop_gate(tmp_path: Path, law_lines: str) -> None:
    """With the hop gate on (m = 1) each law renders cleanly: the m = 1 header is
    the m = 0 header plus exactly the gate block, placed after the ceiling
    block (if any) and before the N_PROCS declaration."""
    c0, h0 = _generate(tmp_path / "m0", law_lines)
    c1, h1 = _generate(tmp_path / "m1", law_lines, m=1)
    h0s, h1s = h0.decode(), h1.decode()
    assert c1 != c0  # the gate changes the hop Processes
    assert h1s.count(_GATE_DEFINE) == 1
    assert h1s.count("static inline double rateconst_eval(") == 1
    gate_block = codegen._HOP_GATE_BLOCK.format(m=1)
    anchor = "/* Number of Processes in this model."
    assert h1s == h0s.replace(anchor, gate_block + anchor, 1)
    if law_lines:
        assert h1s.count(_CEILING_DEFINE) == 1
        assert h1s.index(_CEILING_DEFINE) < h1s.index(_GATE_DEFINE)
    else:
        assert "PYLATKMC_DISSOLUTION_CEILING_HZ" not in h1s
    # proclist.c stays law-independent with the gate on.
    c1_default, _ = _generate(tmp_path / "m1_default", "", m=1)
    assert c1 == c1_default


_GEN_SNIPPET = (
    "import sys; from pathlib import Path; from pylatkmc import codegen, loader; "
    "p = Path(sys.argv[1]); codegen.generate(loader.load(p), Path(sys.argv[2]), spec_path=p)"
)


@pytest.mark.parametrize("law_lines", ["", _TAFEL_LINES], ids=["clamped", "tafel_ceiling"])
def test_rate_law_codegen_deterministic_across_hash_seeds(tmp_path: Path, law_lines: str) -> None:
    spec_path = write_fixture(tmp_path / "spec", law_lines, m=1)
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


# --------------------------------------------------------------------------
# Python law mirror (dissolution_rate_law): Pub-3 Tier-1 w9 numbers
# k = min(ceiling, nu_E * exp((phi - E_bare)/kT)) at T 623 K, phi 3.30,
# eps Fe-Fe 0.33388 / Fe-Ni 0.36357, nu_E 1e4, ceiling 1e13.
# --------------------------------------------------------------------------


def _tier1_params() -> dr.DissolutionParams:
    return dr.DissolutionParams(
        epsilon={("Fe", "Fe"): EPS_FE_FE, ("Fe", "Ni"): EPS_FE_NI, ("Ni", "Ni"): EPS_FE_NI},
        nu_E_Hz=1.0e4,
        min_coordination=1,
        max_coordination=9,
    )


def _tafel(hist: dict[str, int], T_K: float = T_TIER1, phi: float = PHI_TIER1) -> float:
    return drl.dissolution_rate_with_law(
        _tier1_params(), "Fe", hist, T_K, phi, rate_law="tafel_ceiling", ceiling_Hz=1.0e13
    )


def test_law_mirror_kb_is_the_single_source() -> None:
    assert drl.KB_EV_PER_K is dr.KB_EV_PER_K


def test_tafel_ceiling_n5_all_fe_at_ceiling() -> None:
    assert _tafel({"Fe": 5}) == 1.0e13  # unclamped Tafel would be ~1.55e17


def test_tafel_ceiling_n8_all_ni() -> None:
    k = _tafel({"Ni": 8})
    assert k == pytest.approx(1.4675e7, rel=1e-3)  # numbers-sheet "1.47e7"
    assert k == pytest.approx(
        1.0e4 * math.exp((PHI_TIER1 - 8 * EPS_FE_NI) / (dr.KB_EV_PER_K * T_TIER1)), rel=1e-12
    )


def test_tafel_ceiling_n9_all_ni() -> None:
    k = _tafel({"Ni": 9})
    assert k == pytest.approx(1.6806e4, rel=1e-3)  # numbers-sheet "1.68e4"
    assert k == pytest.approx(
        1.0e4 * math.exp((PHI_TIER1 - 9 * EPS_FE_NI) / (dr.KB_EV_PER_K * T_TIER1)), rel=1e-12
    )


def test_clamped_law_is_the_parity_module() -> None:
    """The default law delegates to dissolution_rate.dissolution_rate unchanged;
    at phi 3.30 every n <= 9 Fe sits at exactly nu_E (the w9 clamp)."""
    p = _tier1_params()
    for hist in ({"Fe": 5}, {"Ni": 8}, {"Ni": 9}, {"Fe": 9}):
        k = drl.dissolution_rate_with_law(p, "Fe", hist, T_TIER1, PHI_TIER1)
        assert k == dr.dissolution_rate(p, "Fe", hist, T_TIER1, PHI_TIER1) == 1.0e4


def test_tafel_ceiling_equals_clamped_below_barrier() -> None:
    """Where E_bare > phi the two laws coincide (the floor never binds)."""
    p = _tier1_params()
    for hist in ({"Ni": 8}, {"Fe": 9}, {"Fe": 3, "Ni": 6}):
        if dr.e_bare(p, "Fe", hist) >= 2.50:
            assert _tafel(hist, phi=2.50) == dr.dissolution_rate(p, "Fe", hist, T_TIER1, 2.50)


def test_tafel_ceiling_overflow_caps() -> None:
    """A huge phi overflows exp(); the law must return the ceiling, not raise."""
    assert _tafel({"Fe": 1}, T_K=10.0, phi=100.0) == 1.0e13


def test_tafel_ceiling_requires_ceiling() -> None:
    with pytest.raises(ValueError):
        drl.dissolution_rate_with_law(
            _tier1_params(), "Fe", {"Fe": 3}, T_TIER1, 1.0, rate_law="tafel_ceiling"
        )


def test_unknown_rate_law_raises() -> None:
    with pytest.raises(ValueError):
        drl.dissolution_rate_with_law(
            _tier1_params(), "Fe", {"Fe": 3}, T_TIER1, 1.0, rate_law="tafel"
        )


def test_tafel_ceiling_bad_temperature_raises() -> None:
    with pytest.raises(ValueError):
        drl.dissolution_rate_with_law(
            _tier1_params(), "Fe", {"Fe": 3}, 0.0, 1.0, rate_law="tafel_ceiling", ceiling_Hz=1e13
        )


# --------------------------------------------------------------------------
# C rateconst_eval (compiled from the generated header) vs the Python mirror
# --------------------------------------------------------------------------

_SHIM_C = """\
#include "proclist.h"
double shim_rateconst_eval(double prefactor, double Ea, int echem, double T_K, double phi) {
    RateConst rc = { prefactor, Ea, echem, 0 };
    return rateconst_eval(rc, T_K, phi);
}
"""


def _compile_shim(gen_dir: Path, tag: str) -> ctypes.CDLL:
    shim = gen_dir / "shim.c"
    shim.write_text(_SHIM_C)
    ext = "dylib" if os.uname().sysname == "Darwin" else "so"
    lib = gen_dir / f"libshim_{tag}.{ext}"
    cmd = [
        "cc",
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-O2",
        "-fPIC",
        "-shared",
        "-I",
        str(gen_dir),
        "-I",
        str(RUNTIME_CORE),
        str(shim),
        "-o",
        str(lib),
        "-lm",
    ]
    res = subprocess.run(cmd, capture_output=True, text=True, check=False)
    if res.returncode != 0:
        pytest.fail(f"shim build failed ({tag}):\n{res.stderr}")
    so = ctypes.CDLL(str(lib))
    so.shim_rateconst_eval.restype = ctypes.c_double
    so.shim_rateconst_eval.argtypes = [
        ctypes.c_double,
        ctypes.c_double,
        ctypes.c_int,
        ctypes.c_double,
        ctypes.c_double,
    ]
    return so


@pytest.mark.skipif(shutil.which("cc") is None, reason="cc not on PATH")
@pytest.mark.parametrize("m", [0, 1], ids=["ungated", "gate_m1"])
def test_c_rateconst_eval_matches_python_mirror(tmp_path: Path, m: int) -> None:
    _generate(tmp_path / "default", m=m)
    _generate(tmp_path / "tafel", _TAFEL_LINES, m=m)
    c_clamped = _compile_shim(tmp_path / "default" / "generated", "clamped")
    c_tafel = _compile_shim(tmp_path / "tafel" / "generated", "tafel")

    eps = {("Fe", "Fe"): EPS_FE_FE, ("Fe", "Ni"): EPS_FE_NI, ("Ni", "Ni"): EPS_FE_NI}
    p = dr.DissolutionParams(epsilon=eps, nu_E_Hz=1.0e4)
    n_at_ceiling = 0
    for phi in (0.0, 2.50, PHI_TIER1, 6.0):
        for n in range(1, 10):
            for n_fe in range(n + 1):
                hist = {"Fe": n_fe, "Ni": n - n_fe}
                E = dr.e_bare(p, "Fe", hist)
                py_c = drl.dissolution_rate_with_law(p, "Fe", hist, T_TIER1, phi)
                py_t = drl.dissolution_rate_with_law(
                    p, "Fe", hist, T_TIER1, phi, rate_law="tafel_ceiling", ceiling_Hz=1.0e13
                )
                c_c = c_clamped.shim_rateconst_eval(1.0e4, E, 1, T_TIER1, phi)
                c_t = c_tafel.shim_rateconst_eval(1.0e4, E, 1, T_TIER1, phi)
                assert c_c == pytest.approx(py_c, rel=1e-13)
                assert c_t == pytest.approx(py_t, rel=1e-13)
                assert c_t >= c_c  # lifting the floor can only raise the rate
                if phi == PHI_TIER1 and c_t == 1.0e13:
                    n_at_ceiling += 1
    # Fe-only window n <= 9 at phi 3.30 (cf. the w9 table's 54 Fe rows): 27 at the ceiling.
    assert n_at_ceiling == 27

    # Hop (non-electrochemical) rows: bit-identical under both laws, phi ignored.
    for Ea in (-0.1, 0.0, 0.0535, 0.4026, 1.7988, 2.48972):
        for phi in (0.0, PHI_TIER1):
            a = c_clamped.shim_rateconst_eval(1.0e13, Ea, 0, T_TIER1, phi)
            b = c_tafel.shim_rateconst_eval(1.0e13, Ea, 0, T_TIER1, phi)
            assert a == b
            assert a == pytest.approx(
                1.0e13 * math.exp(-max(Ea, 0.0) / (dr.KB_EV_PER_K * T_TIER1)), rel=1e-13
            )
