"""Independent event and rate checks for the four mapped NiCr pilot tables."""

from __future__ import annotations

import math
import re
from collections.abc import Iterator
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING or __package__:
    from .parting_protocol import Record, matches
    from .slab_substrate_patch import CR, NI, VAC, Slab, require
else:
    from parting_protocol import matches
    from slab_substrate_patch import CR, NI, VAC, Slab, require


def partner(slab: Slab, site: int, direction: str) -> int:
    nx, ny = int(slab.header["nx"]), int(slab.header["ny"])
    z, xy = divmod(site, slab.area)
    x, y = divmod(xy, ny)
    if "_" in direction:
        vertical, signs = direction.split("_")
        dx, dy = (z % 2 - (sign == "m") for sign in signs)
        z += {"up": 1, "down": -1}[vertical]
    else:
        dx, dy = {"px": (1, 0), "mx": (-1, 0), "py": (0, 1), "my": (0, -1)}[direction]
    require(0 <= z < slab.layers, "event across a free surface")
    return z * slab.area + (x + dx) % nx * ny + (y + dy) % ny


def event_channel(label: str) -> str:
    if label.startswith("dissolution__cr__"):
        return "dissolution_cr"
    if label.startswith("hop_cr__nv1_"):
        return "hop_cr_" + label.split("__")[-1]
    for pair, rising in (("ni_top_cr_below", "cr"), ("cr_top_ni_below", "ni")):
        if label.startswith(f"surface_exchange__{pair}__nn1_down_"):
            return f"surface_exchange_{rising}_up"
    raise ValueError(f"unsupported process {label}")


def dissolution_ceiling(header: str) -> float | None:
    """Identify the two supported rate laws in the pinned generated evaluator."""
    evaluator = header.split("static inline double rateconst_eval(", 1)[1].split("\n}", 1)[0]
    macro = "PYLATKMC_DISSOLUTION_CEILING_HZ"
    values = re.findall(rf"^#define {macro} (\S+)", header, re.MULTILINE)
    if not values and macro not in evaluator:
        require("rc.is_electrochemical ? phi_eV : 0.0" in evaluator, "unknown rate law")
        return None
    require(len(values) == 1 and macro in evaluator, "inconsistent rate ceiling")
    ceiling = float(values[0])
    require(0 < ceiling < math.inf, "invalid rate ceiling")
    return ceiling


def event_rate(prefactor: float, barrier: float, thermal: float, ceiling: float | None) -> float:
    if ceiling is None:
        return prefactor * math.exp(-max(barrier, 0.0) / thermal)
    try:
        return min(ceiling, prefactor * math.exp(-barrier / thermal))
    except OverflowError:
        return ceiling


class Events:
    """Read names and constants from pinned code. Evaluate gates on the FCC graph."""

    def __init__(self, slab: Slab, m: Record, n_procs: int):
        self.slab = slab
        self.first = 2 * slab.area if m["base"] == "frozen" else 0
        folder = Path(__file__).resolve().parents[1] / "models" / m["model"] / "generated"
        source = (folder / "proclist.c").read_text()
        header = (folder / "proclist.h").read_text()
        self.labels = re.findall(r"^    P_(\w+),$", source, re.MULTILINE)
        self.indices = {label: i for i, label in enumerate(self.labels)}
        self.channels = [event_channel(label) for label in self.labels]
        self.exchange = "surface_exchange_cr_up" in self.channels
        self.directions = [
            next((f[4:] for f in label.split("__") if f.startswith("nn1_")), None)
            for label in self.labels
        ]
        constants = re.findall(
            r"\[P_(\w+)\] = \{ \.prefactor_Hz = (\S+), \.Ea_eV = (\S+), \.is_electrochemical = (\d)",
            source,
        )
        require(
            len(self.indices) == len(self.labels) == n_procs == len(constants)
            and {row[0] for row in constants} == self.indices.keys(),
            "bad generated rate table",
        )
        self.gate = int(re.findall(r"#define PYLATKMC_HOP_MIN_FINAL_COORDINATION (\d+)", header)[0])
        kb = float(re.findall(r"#define PYLATKMC_KB_EV_PER_K (\S+)", header)[0])
        ceiling = dissolution_ceiling(header)
        self.rates: dict[int, float] = {}
        self.energies: dict[int, float] = {}
        for name, hz, e, chemical in constants:
            i = self.indices[name]
            prefactor = float(hz)
            barrier = self.energies[i] = float(e)
            require((chemical == "1") == (self.channels[i] == "dissolution_cr"), "bad rate family")
            if chemical == "1":
                barrier -= m["phi_eV"]
                prefactor = m["dissolution_prefactor_Hz"] or prefactor
                require(
                    matches(m["effective_prefactor_Hz"], prefactor), "wrong effective_prefactor_Hz"
                )
            self.rates[i] = event_rate(
                prefactor, barrier, kb * m["temperature_K"], ceiling if chemical == "1" else None
            )
        self.links: dict[int, list[tuple[int, str]]] = {}

    def geometry(self, proc: int, site: int) -> None:
        direction = self.directions[proc]
        require(site >= self.first, "frozen event anchor")
        if direction:
            require(partner(self.slab, site, direction) >= self.first, "frozen event partner")

    def neighbors(self, site: int) -> list[tuple[int, str]]:
        if site not in self.links:
            z = site // self.slab.area
            directions = ["px", "mx", "py", "my"]
            for side, ok in (("up", z + 1 < self.slab.layers), ("down", z > 0)):
                if ok:
                    directions.extend(side + "_" + pair for pair in ("pp", "pm", "mp", "mm"))
            self.links[site] = [(partner(self.slab, site, d), d) for d in directions]
        return self.links[site]

    def eligible(self, state: bytearray, site: int) -> Iterator[int]:
        """Model gates use explicit vacancies, never the missing-neighbor stub."""
        if site < self.first:
            return
        graph = self.slab.adjacency
        shell = graph[site]
        ni = sum(state[j] == NI for j in shell)
        cr = sum(state[j] == CR for j in shell)
        if state[site] == CR:
            key = "_".join(f"{s}{n}" for s, n in (("ni", ni), ("cr", cr)) if n)
            idx = self.indices.get("dissolution__cr__" + key)
            if idx is not None:
                yield idx
        if state[site] == VAC:
            if ni + cr - 1 < self.gate:
                return
            for j, d in self.neighbors(site):
                if j < self.first or not state[j]:
                    continue
                nv = sum(state[k] == VAC for k in graph[j])
                species = "ni" if state[j] == NI else "cr"
                idx = self.indices.get(f"hop_cr__nv1_{nv}__nn1_{d}__{species}")
                if idx is not None:
                    yield idx
        elif self.exchange and ni + cr < len(shell):
            pair = "ni_top_cr_below" if state[site] == NI else "cr_top_ni_below"
            for j, d in self.neighbors(site):
                if (
                    d.startswith("down_")
                    and j >= self.first
                    and state[j]
                    and state[j] != state[site]
                ):
                    yield self.indices[f"surface_exchange__{pair}__nn1_{d}"]

    def check(self, pre: bytearray, proc: int, site: int, total: str | None = None) -> None:
        self.geometry(proc, site)
        require(
            proc in self.eligible(pre, site) and self.rates[proc] > 0,
            "ineligible process at pre-event site",
        )
        if total is not None:
            rate = math.fsum(
                self.rates[i] for j in range(self.first, len(pre)) for i in self.eligible(pre, j)
            )
            require(total == f"{rate:.6e}", "wrong total rate")

    def check_rate(self, proc: int, fields: list[str]) -> None:
        require(
            fields[5] == f"{self.rates[proc]:.6e}" and fields[6] == f"{self.energies[proc]:.4f}",
            "wrong selected rate or activation energy",
        )
