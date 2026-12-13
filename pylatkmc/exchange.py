"""Surface/subsurface place-exchange family (``[exchange]`` in the spec; opt-in).

A pair swap between an EXPOSED atom and a 1NN atom of the other species in the
lattice layer directly below it. The family is its own Process family: it does
not go through the catalogue hop path (``translator.translate_all``, whose
movers are hardcoded to ``'Ni'``) and has its own observation channels.

Geometry (fcc(100), surface at +z): the anchor is the TOP atom. Its partner is
one of the four ``NC_NN1_DOWN_*`` neighbours (z - 1 layer, 1NN). The anchor is
exposed when it has at least ``min_vacant_nn1`` Vacant 1NN sites (a missing
neighbour above the top lattice layer is not a vacancy). Each (top, below)
pair is enumerated exactly once, from its upper atom: the lower atom sees the
upper one through an ``NC_NN1_UP_*`` code, which no exchange Process reads.

For a pair (A, B) this emits 8 Processes: 4 down directions x 2 orientations
(A on top / B below, and B on top / A below), all with the same
``prefactor_Hz`` and ``Ea_eV``. A swap leaves the occupancy unchanged, so the
anchor's exposure is the same after it, and the reverse swap of the same pair
is enrolled at the same anchor with the same rate: the family is detailed-
balance neutral and moves no net species by itself.

Each Process has two Actions (anchor A -> B, partner B -> A), so
``state_apply_actions`` marks both sites changed and the incremental rebuild
re-matches the union of their inverse reaches (the reach template is derived
from the emitted ``touchup_a``, which reads the anchor, its ``NC_NN1_DOWN_*``
partners and the anchor's 1NN shell).

Observation channels name the species that moves UP: ``surface_exchange_<b>_up``
for A on top / B below. The net upward flux of B by exchange is therefore
``<b>_up - <a>_up`` in ``event_counts.csv``.
"""

from __future__ import annotations

import math

from pylatkmc.processes import ANCHOR_COORD, Action, Condition, CoordOffset, Process, ShellCondition
from pylatkmc.rate_expression import KB_EV_PER_K
from pylatkmc.spec import ExchangeSpec

EXCHANGE_FAMILY_ID = "surface_exchange"

# The partner of the top (anchor) atom: its four 1NN in the layer below.
EXCHANGE_PARTNER_DIRS: tuple[CoordOffset, ...] = tuple(
    CoordOffset(code=f"NC_NN1_DOWN_{s}") for s in ("PP", "PM", "MP", "MM")
)


def exchange_channel(up_species: str) -> str:
    """Observation channel of a swap that moves ``up_species`` up one layer."""
    return f"{EXCHANGE_FAMILY_ID}_{up_species.lower()}_up"


def exchange_rate_Hz(ex: ExchangeSpec, T_K: float) -> float:
    """Per-pair rate k = prefactor_Hz * exp(-Ea_eV / (kB*T)) (same law the
    generated C ``rateconst_eval`` applies to a non-electrochemical Process)."""
    return ex.prefactor_Hz * math.exp(-ex.Ea_eV / (KB_EV_PER_K * T_K))


def translate_exchange_family(ex: ExchangeSpec, T_K: float) -> list[Process]:
    """The exchange Processes for ``ex`` (empty unless ``ex.enabled``).

    Order: for each orientation (``species`` as written, then reversed), the
    four partner directions in ``EXCHANGE_PARTNER_DIRS`` order. ``T_K`` sets
    only the diagnostic ``rate_constant``; the runtime evaluates the rate from
    ``prefactor_Hz`` and ``Ea_eV`` at its own temperature.
    """
    if not ex.enabled:
        return []
    a, b = ex.species
    exposed = ShellCondition(
        coord=ANCHOR_COORD,
        shell="1nn",
        species="Vacant",
        count=ex.min_vacant_nn1,
        op="ge",
    )
    rate = exchange_rate_Hz(ex, T_K)
    out: list[Process] = []
    for top, below in ((a, b), (b, a)):
        for d in EXCHANGE_PARTNER_DIRS:
            direction = d.code.removeprefix("NC_").lower()
            out.append(
                Process(
                    name=f"{EXCHANGE_FAMILY_ID}__{top.lower()}_top_{below.lower()}_below__{direction}",
                    family_id=EXCHANGE_FAMILY_ID,
                    channel=exchange_channel(below),
                    Ea_eV=ex.Ea_eV,
                    rate_constant=rate,
                    prefactor_Hz=ex.prefactor_Hz,
                    conditions=(
                        Condition(coord=ANCHOR_COORD, species=top),
                        Condition(coord=d, species=below),
                    ),
                    actions=(
                        Action(coord=ANCHOR_COORD, before=top, after=below),
                        Action(coord=d, before=below, after=top),
                    ),
                    shell_conditions=(exposed,),
                )
            )
    return out


__all__ = (
    "EXCHANGE_FAMILY_ID",
    "EXCHANGE_PARTNER_DIRS",
    "exchange_channel",
    "exchange_rate_Hz",
    "translate_exchange_family",
)
