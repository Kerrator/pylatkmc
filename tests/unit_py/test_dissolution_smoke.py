"""End-to-end smoke test for the electrochemical dissolution feature.

Builds the `ni_dissolution_demo` model with CMake and runs it on a
vacancy-free pure-Ni slab (so hops, which need a Vacant anchor, cannot fire and
dissolution is the only available event). Asserts:

  * the dissolution-enabled C compiles and links,
  * at least one dissolution event fires (n_dissolution >= 1) and a vacancy is
    created (n_vac >= 1),
  * the first event's logged rate scales with the overpotential exactly as
    exp(phi/kT) between two runs of the SAME binary (proves runtime-Phi).

Skipped if cmake is unavailable or the curated CSV / generated proclist is
missing. Once built, every run must exit 0 with run_rc 0 and write its
summary; anything else fails the test.
"""

from __future__ import annotations

import json
import math
import shutil
import subprocess
from pathlib import Path

import pytest

from pylatkmc import load
from pylatkmc.codegen import generate
from pylatkmc.dissolution_rate import KB_EV_PER_K

REPO_ROOT = Path(__file__).resolve().parents[2]  # pylatkmc/
DEMO_DIR = REPO_ROOT / "models" / "ni_dissolution_demo"
DEMO_SPEC = DEMO_DIR / "ni_dissolution_demo.kmcspec.toml"
SLAB = DEMO_DIR / "examples" / "slab_ni_0vac.kmcinit"


def _have(tool: str) -> bool:
    return shutil.which(tool) is not None


@pytest.fixture(scope="module")
def demo_binary(tmp_path_factory: pytest.TempPathFactory) -> Path:
    if not _have("cmake"):
        pytest.skip("cmake not on PATH")
    if not DEMO_SPEC.is_file():
        pytest.skip(f"demo spec missing: {DEMO_SPEC}")

    # Regenerate proclist (idempotent). Fall back to committed generated/ if the
    # curated CSV / epsilon table is unavailable (standalone clone).
    spec = load(DEMO_SPEC)
    gen_dir = DEMO_DIR / "generated"
    try:
        generate(spec, gen_dir, spec_path=DEMO_SPEC)
    except (FileNotFoundError, ValueError) as e:
        if not (gen_dir / "proclist.c").exists():
            pytest.skip(f"cannot generate and no committed proclist.c: {e}")

    build_dir = tmp_path_factory.mktemp("build_diss")
    cfg = subprocess.run(
        [
            "cmake",
            "-B",
            str(build_dir),
            "-S",
            str(REPO_ROOT),
            "-DMODEL=ni_dissolution_demo",
            "-DREQUIRE_GENERATED=ON",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    if cfg.returncode != 0:
        if "MPI" in cfg.stderr:
            pytest.skip(f"MPI not available: {cfg.stderr[:200]}")
        raise AssertionError(f"cmake configure failed:\n{cfg.stdout}\n{cfg.stderr}")

    bld = subprocess.run(
        ["cmake", "--build", str(build_dir), "-j", "4"],
        capture_output=True,
        text=True,
        check=False,
    )
    if bld.returncode != 0:
        raise AssertionError(f"cmake build failed:\n{bld.stdout}\n{bld.stderr}")

    bin_path = build_dir / "pylatkmc_ni_dissolution_demo"
    assert bin_path.is_file(), f"expected binary at {bin_path}"
    return bin_path


def _run(
    binary: Path,
    work: Path,
    phi: float,
    max_events: int = 100,
    T_K: float = 500.0,
    extra: str = "",
    tag: str = "",
    steps: int = 50,
) -> dict:
    """Run the demo at overpotential `phi`; return its parsed summary.json.
    `extra` adds [physics] lines; `tag` keeps the output folder apart."""
    out_root = work / f"out_phi{phi}{tag}"
    ini = work / f"input_phi{phi}{tag}.ini"
    ini.write_text(
        "[run]\n"
        f"max_steps = {steps}\n"
        "sample_every = 1\n"
        "base_seed = 7\n"
        "[paths]\n"
        f"initconfig_path = {SLAB}\n"
        f"output_root = {out_root}\n"
        "[physics]\n"
        f"temperature_K = {T_K}\n"
        f"overpotential_phi_eV = {phi}\n"
        f"max_dissolution_events = {max_events}\n" + extra
    )
    proc = subprocess.run([str(binary), str(ini)], capture_output=True, text=True, check=False)
    summary = out_root / "replica_0000" / "summary.json"
    assert proc.returncode == 0, f"exit {proc.returncode}:\n{proc.stderr}"
    assert summary.is_file(), f"no summary.json:\n{proc.stderr}"
    data = json.loads(summary.read_text())
    assert data["run_rc"] == 0, data
    return data


def _first_k_event(work: Path, phi: float, tag: str = "") -> float:
    """k_event of the first logged step (the dissolution from the vacancy-free state)."""
    log = work / f"out_phi{phi}{tag}" / "replica_0000" / "pykmc.out"
    for line in log.read_text().splitlines():
        if line.startswith("#") or not line.strip():
            continue
        # cols: step time_s dt_s n_vac k_tot k_event Ea_eV proc_id site
        return float(line.split()[5])
    raise AssertionError("no data rows in pykmc.out")


def test_dissolution_fires_and_creates_vacancy(demo_binary: Path, tmp_path: Path) -> None:
    summary = _run(demo_binary, tmp_path, phi=0.5)
    assert summary["n_dissolution"] >= 1, "expected at least one dissolution event"
    assert summary["n_vac"] >= 1, "dissolution should leave at least one vacancy"


@pytest.mark.parametrize(("temperature", "steps"), [(500.0, 1), (800.0, 50)])
def test_overpotential_scales_first_rate(
    demo_binary: Path, tmp_path: Path, temperature: float, steps: int
) -> None:
    # At 500 K and zero bias the first dissolution takes billions of seconds.
    # The subsequent hop cannot advance that clock. Keep the original rate
    # comparison there and exercise a full 50 steps at a higher temperature.
    for phi in (0.0, 0.5):
        summary = _run(demo_binary, tmp_path, phi=phi, T_K=temperature, steps=steps)
        assert summary["n_steps"] == steps
    k0 = _first_k_event(tmp_path, 0.0)
    k5 = _first_k_event(tmp_path, 0.5)
    # k = nu_E * exp(-(E_bare - phi)/kT)  =>  k(phi)/k(0) = exp(phi/kT)
    assert k5 / k0 == pytest.approx(math.exp(0.5 / (KB_EV_PER_K * temperature)), rel=1e-6)


def test_k_event_logs_the_prefactor_override(demo_binary: Path, tmp_path: Path) -> None:
    """physics.dissolution_prefactor_Hz replaces the baked nu_E for event
    selection, and pykmc.out's k_event must report that rate, not the baked
    one. The demo's law is clamped (no ceiling), so k scales with nu_E."""
    spec = load(DEMO_SPEC)
    assert spec.dissolution is not None
    nu_e = 3.0 * spec.dissolution.nu_E_Hz
    _run(demo_binary, tmp_path, phi=0.5)
    _run(demo_binary, tmp_path, phi=0.5, extra=f"dissolution_prefactor_Hz = {nu_e!r}\n", tag="_nu")
    k_baked = _first_k_event(tmp_path, 0.5)
    k_over = _first_k_event(tmp_path, 0.5, tag="_nu")
    assert k_over / k_baked == pytest.approx(3.0, rel=1e-5)


def test_events_past_the_vacancy_cap_are_not_counted(demo_binary: Path, tmp_path: Path) -> None:
    """max_dissolution_events = 0 leaves room for 4. Every later dissolution is
    rejected, removed from that step's table and redrawn, so the count equals
    the atoms that really left and the steps go on as hops. At 300 K and 2 eV
    dissolution outruns the hops, so the cap is hit in the first few steps."""
    summary = _run(demo_binary, tmp_path, phi=2.0, max_events=0, T_K=300.0)
    assert (summary["n_dissolution"], summary["n_vac"], summary["n_steps"]) == (4, 4, 50)


def test_an_exact_budget_caps_at_that_many(demo_binary: Path, tmp_path: Path) -> None:
    """On the vacancy-free slab a budget of 10 leaves room for exactly 10."""
    summary = _run(demo_binary, tmp_path, phi=2.0, max_events=10, T_K=300.0)
    assert (summary["n_dissolution"], summary["n_vac"], summary["n_steps"]) == (10, 10, 50)


@pytest.mark.parametrize("max_events", [2**31 - 1, 2**31, 2**32 + 3, 2**64 - 1])
def test_huge_budgets_saturate_instead_of_wrapping(
    demo_binary: Path, tmp_path: Path, max_events: int
) -> None:
    """physics.max_dissolution_events is a uint64; a budget at or past INT32_MAX
    sizes the vacancy list to every site. Cast straight to int32, 2**31 and
    2**64 - 1 went negative and 2**32 + 3 became 3, each leaving the default 4
    slots, so the cap bound after 4 dissolutions."""
    summary = _run(demo_binary, tmp_path, phi=2.0, max_events=max_events, T_K=300.0)
    assert summary["n_dissolution"] > 4, summary
    assert summary["n_vac"] == summary["n_dissolution"]
