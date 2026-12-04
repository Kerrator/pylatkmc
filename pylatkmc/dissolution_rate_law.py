"""Python mirror of the generated C ``rateconst_eval`` for each dissolution rate law.

``[dissolution].rate_law`` in the spec selects which electrochemical rate law
the generated ``proclist.h`` ``rateconst_eval`` applies (``E = E_bare - phi``):

  - ``"clamped"`` (default):  k = nu_E * exp(-max(E, 0) / (kB*T))           (k <= nu_E)
  - ``"tafel_ceiling"``:      k = min(ceiling_Hz, nu_E * exp(-E / (kB*T)))   (no floor)

This module is pylatkmc-only. It exists so that ``pylatkmc/dissolution_rate.py``
can stay BYTE-IDENTICAL to its pyKMC twin (``pykmc/dissolution_rate.py``,
pinned by sha256 in ``tests/unit_py/test_dissolution_rate.py``): the law
selection is layered on top of that module instead of being added to it.
The default law delegates to ``dissolution_rate.dissolution_rate`` unchanged,
and ``KB_EV_PER_K`` / ``e_bare`` are reused from it (no second kB).

Pure stdlib (``math``) plus the pure-stdlib ``dissolution_rate`` module. Used
by tests (C <-> Python agreement of the generated ``rateconst_eval``) and by
callers that want the law-aware rate in Python; codegen itself does not need it
because the law lives only in the emitted C.
"""

from __future__ import annotations

import math

from pylatkmc.dissolution_rate import (
    KB_EV_PER_K,
    DissolutionParams,
    dissolution_rate,
    e_bare,
)

RATE_LAWS: tuple[str, ...] = ("clamped", "tafel_ceiling")


def dissolution_rate_with_law(
    params: DissolutionParams,
    mover: str,
    neighbour_hist: dict[str, int],
    T_K: float,
    phi_eV: float | None = None,
    *,
    rate_law: str = "clamped",
    ceiling_Hz: float | None = None,
) -> float:
    """Dissolution rate (Hz) under ``rate_law``, matching the generated C.

    ``"clamped"`` returns ``dissolution_rate.dissolution_rate(...)`` verbatim.
    ``"tafel_ceiling"`` does NOT floor the barrier and caps the rate at
    ``ceiling_Hz`` (required); an ``exp()`` overflow maps to the ceiling, as
    C's ``exp()`` returning ``+inf`` does under ``min()``.
    """
    if rate_law == "clamped":
        return dissolution_rate(params, mover, neighbour_hist, T_K, phi_eV)
    if rate_law != "tafel_ceiling":
        raise ValueError(f"unknown rate_law {rate_law!r}; expected one of {RATE_LAWS}")
    if ceiling_Hz is None:
        raise ValueError("rate_law 'tafel_ceiling' requires ceiling_Hz")
    if not (T_K > 0):
        raise ValueError(f"T_K must be positive; got {T_K}")
    phi = params.phi_eV if phi_eV is None else phi_eV
    barrier = e_bare(params, mover, neighbour_hist) - phi
    try:
        k = params.nu_E_Hz * math.exp(-barrier / (KB_EV_PER_K * T_K))
    except OverflowError:  # C exp() returns +inf here; min() then caps it
        k = math.inf
    return float(k if k < ceiling_Hz else ceiling_Hz)
