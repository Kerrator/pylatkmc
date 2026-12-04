"""Tests for the shared Erlebacher dissolution-rate module.

Covers the anchored ε table, the rate formula, the overpotential term, and the
cross-package byte/numeric agreement between the two duplicated copies.
"""

from __future__ import annotations

import hashlib
import importlib.util
import math
import os
import sys
from pathlib import Path

import pytest

from pylatkmc import dissolution_rate as dr
from pylatkmc.rate_expression import KB_EV_PER_K as KB_RATE_EXPR

# tests/unit_py/ -> parents[2] == the pylatkmc repo root
_REPO_ROOT = Path(__file__).resolve().parents[2]
# Vendored copy inside the repo so the test stands alone in a standalone clone.
_EPS_TABLE = _REPO_ROOT / "models/ni_dissolution_demo/epsilon_table.toml"
_HERE_COPY = _REPO_ROOT / "pylatkmc" / "dissolution_rate.py"

# sha256 of the pyKMC twin, pykmc/dissolution_rate.py, in the pyKMC repo
# (~/kmc/pyKMC-develop): branch SK_dissolution 650bd097 and tag
# dissolution-snapshot 8eabee75 (`git show SK_dissolution:pykmc/dissolution_rate.py`;
# the file is git-only there, not on `develop`). Recorded 2026-12-03. The two
# copies must stay BYTE-IDENTICAL; pylatkmc-only additions (e.g. the
# [dissolution].rate_law mirror) belong in pylatkmc/dissolution_rate_law.py.
# If pyKMC's copy changes, copy it here verbatim and update this pin.
PYKMC_DISSOLUTION_RATE_SHA256 = "2379120373524b9974eda4fd0685420e775f34450ec0e1a72b3ee847084020cb"

# Path to a checked-out/extracted copy of pyKMC's pykmc/dissolution_rate.py for
# the live cross-package test below. Unset -> that test skips (with a reason);
# set but empty or missing -> it FAILS (a configured cross-check must not
# silently skip).
_PYKMC_COPY_ENV = "PYKMC_DISSOLUTION_RATE_PATH"


def _inline_params() -> dr.DissolutionParams:
    """Hermetic params (independent of any table retuning)."""
    return dr.DissolutionParams(
        epsilon={
            ("Ni", "Ni"): 0.20,
            ("Cr", "Ni"): 0.25,
            ("Cr", "Cr"): 0.30,
            ("Fe", "Ni"): 0.18,
        },
        nu_E_Hz=1.0e4,
        phi_eV=0.0,
        max_coordination=9,
        min_coordination=3,
    )


# --------------------------------------------------------------------------
# Constant + table provenance
# --------------------------------------------------------------------------


def test_kb_matches_rate_expression() -> None:
    """The duplicated kB must equal pylatkmc's single source of truth."""
    assert dr.KB_EV_PER_K == KB_RATE_EXPR


def test_canonical_table_anchor() -> None:
    """The shipped ε table is anchored to E_bare(9-coord Ni) ~ 1.8 eV."""
    p = dr.load_params(_EPS_TABLE)
    assert dr.e_bare(p, "Ni", {"Ni": 9}) == pytest.approx(1.8, abs=1e-9)
    assert p.nu_E_Hz == pytest.approx(1.0e4)
    assert p.max_coordination == 9
    assert p.min_coordination == 3


def test_canonical_table_rate() -> None:
    p = dr.load_params(_EPS_TABLE)
    k = dr.dissolution_rate(p, "Ni", {"Ni": 9}, T_K=500.0, phi_eV=0.0)
    assert k == pytest.approx(1.0e4 * math.exp(-1.8 / (dr.KB_EV_PER_K * 500.0)))


# --------------------------------------------------------------------------
# e_bare / eps
# --------------------------------------------------------------------------


def test_eps_symmetric() -> None:
    p = _inline_params()
    assert dr.eps(p, "Cr", "Ni") == dr.eps(p, "Ni", "Cr")


def test_eps_unknown_pair_raises() -> None:
    p = _inline_params()
    with pytest.raises(KeyError):
        dr.eps(p, "Ni", "Au")


def test_e_bare_composition_mix() -> None:
    p = _inline_params()
    # 6 Ni + 3 Cr neighbours of a Ni mover
    assert dr.e_bare(p, "Ni", {"Ni": 6, "Cr": 3}) == pytest.approx(6 * 0.20 + 3 * 0.25)


def test_e_bare_ignores_vacant() -> None:
    p = _inline_params()
    assert dr.e_bare(p, "Ni", {"Ni": 9, "Vacant": 3}) == dr.e_bare(p, "Ni", {"Ni": 9})


# --------------------------------------------------------------------------
# Overpotential term
# --------------------------------------------------------------------------


def test_phi_lowers_barrier() -> None:
    p = _inline_params()
    k0 = dr.dissolution_rate(p, "Ni", {"Ni": 9}, T_K=500.0, phi_eV=0.0)
    k1 = dr.dissolution_rate(p, "Ni", {"Ni": 9}, T_K=500.0, phi_eV=0.5)
    assert k1 > k0
    assert k1 == pytest.approx(1.0e4 * math.exp(-(1.8 - 0.5) / (dr.KB_EV_PER_K * 500.0)))


def test_phi_clamps_barrierless() -> None:
    """Φ above E_bare gives a barrierless (clamped) rate equal to ν_E."""
    p = _inline_params()
    k = dr.dissolution_rate(p, "Ni", {"Ni": 9}, T_K=500.0, phi_eV=5.0)
    assert k == pytest.approx(1.0e4)


def test_bad_temperature_raises() -> None:
    p = _inline_params()
    with pytest.raises(ValueError):
        dr.dissolution_rate(p, "Ni", {"Ni": 9}, T_K=0.0)


# --------------------------------------------------------------------------
# Cross-package agreement (the two copies must be identical)
# --------------------------------------------------------------------------


def test_byte_parity_pin_with_pykmc_copy() -> None:
    """Hermetic: this copy's bytes equal the pinned pyKMC copy's sha256.

    Never skips, so a drifted edit to pylatkmc/dissolution_rate.py fails here
    even where no pyKMC checkout exists.
    """
    digest = hashlib.sha256(_HERE_COPY.read_bytes()).hexdigest()
    assert digest == PYKMC_DISSOLUTION_RATE_SHA256, (
        f"pylatkmc/dissolution_rate.py (sha256 {digest}) is no longer byte-identical "
        f"to pyKMC's pykmc/dissolution_rate.py (pinned {PYKMC_DISSOLUTION_RATE_SHA256}). "
        f"Put pylatkmc-only logic in pylatkmc/dissolution_rate_law.py instead."
    )


def _pykmc_copy_path() -> Path:
    raw = os.environ.get(_PYKMC_COPY_ENV)
    if raw is not None and not raw.strip():
        pytest.fail(f"{_PYKMC_COPY_ENV} is set but empty: unset it or name the file")
    if raw is None:
        pytest.skip(
            f"{_PYKMC_COPY_ENV} not set; set it to pyKMC's pykmc/dissolution_rate.py "
            f"(e.g. `git -C <pyKMC> show SK_dissolution:pykmc/dissolution_rate.py > f`) "
            f"to run the live cross-package check (the sha256 pin still ran)"
        )
    path = Path(raw).expanduser()
    if not path.is_file():
        pytest.fail(f"{_PYKMC_COPY_ENV}={raw!r} is set but is not a file")
    return path


@pytest.mark.parametrize(
    ("value", "outcome"),
    [
        (None, pytest.skip.Exception),
        ("", pytest.fail.Exception),
        ("  ", pytest.fail.Exception),
        ("/no/such/dissolution_rate.py", pytest.fail.Exception),
    ],
    ids=["unset", "empty", "blank", "missing-file"],
)
def test_copy_path_env_only_skips_when_unset(
    monkeypatch: pytest.MonkeyPatch, value: str | None, outcome: type[BaseException]
) -> None:
    if value is None:
        monkeypatch.delenv(_PYKMC_COPY_ENV, raising=False)
    else:
        monkeypatch.setenv(_PYKMC_COPY_ENV, value)
    with pytest.raises(outcome):
        _pykmc_copy_path()


def test_copies_agree_on_grid() -> None:
    """The live pyKMC copy is byte-identical and gives identical numbers on a grid."""
    path = _pykmc_copy_path()
    assert path.read_bytes() == _HERE_COPY.read_bytes(), (
        f"{path} differs from pylatkmc/dissolution_rate.py"
    )
    spec = importlib.util.spec_from_file_location("_pykmc_dr", path)
    assert spec and spec.loader
    other = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = other  # needed for dataclass annotation resolution
    spec.loader.exec_module(other)

    assert other.KB_EV_PER_K == dr.KB_EV_PER_K
    p_here = _inline_params()
    p_there = other.DissolutionParams(epsilon=dict(p_here.epsilon), nu_E_Hz=p_here.nu_E_Hz)
    grid = [
        ("Ni", {"Ni": 9}, 500.0, 0.0),
        ("Ni", {"Ni": 6, "Cr": 3}, 500.0, 0.3),
        ("Cr", {"Ni": 8, "Cr": 1}, 700.0, 0.0),
        ("Ni", {"Ni": 9}, 500.0, 5.0),  # clamp branch
    ]
    for mover, hist, T, phi in grid:
        assert dr.dissolution_rate(p_here, mover, hist, T, phi) == pytest.approx(
            other.dissolution_rate(p_there, mover, hist, T, phi), rel=1e-12
        )
