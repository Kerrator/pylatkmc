"""Model specification — the stable contract between the TOML spec, the
code generator, and the rate-data builder.

A ModelSpec fully determines:
  - which species exist in the rate key and in which roles (mover vs shell)
  - which neighbour shells are scanned and what they count
  - the ordered list of key axes that index the rate cube
  - the rate-data source files and the physics parameters (T, k0)

Everything the generator emits is a pure function of ModelSpec. The TOML
loader is kept in loader.py; this file only defines the data shape and
its invariants.
"""

from __future__ import annotations

import math
from pathlib import Path
from typing import Literal

from pydantic import BaseModel, ConfigDict, Field, field_validator, model_validator

# ------------------------------------------------------------------
# Compile-time limits. Raise these deliberately; the cube size grows
# multiplicatively so a bigger limit means a bigger .kmcrt on disk.
# ------------------------------------------------------------------
MAX_COUNT_CAP = 8  # per-axis bin cap
MAX_CUBE_ENTRIES = 100_000_000  # hard stop at ~1.2 GB cube

# Fixed axes that exist in every spec. Extra axes live in ModelSpec.key.axes.
PERMANENT_AXES: tuple[str, ...] = ("site_class", "direction")


class Shell(BaseModel):
    """A neighbour shell. The generator emits one scan_shell pass per shell.

    `name` must be unique within a spec and is referenced by KeyAxis.shell.
    `cutoff_mult` is the upper bound of the shell, in units of the 1NN
    distance. For FCC: 1NN ~ 1.0, 2NN ~ sqrt(2) ~ 1.414.
    """

    model_config = ConfigDict(frozen=True)

    name: str
    cutoff_mult: float = Field(gt=0.0, le=3.0)

    @field_validator("name")
    @classmethod
    def _name_simple(cls, v: str) -> str:
        if not v.isidentifier() or "__" in v:
            raise ValueError(f"shell name {v!r} must be a simple identifier")
        return v


class KeyAxis(BaseModel):
    """One dimension of the rate-cube key.

    Two kinds:
      kind='enum'  — values are an enum with `max` variants (e.g. site_class,
                     direction, mover_species). The generator emits an integer
                     0..max-1 per row.
      kind='count' — a species-count over one shell, bucketed 0..max-1. The
                     generator emits a scalar counter variable in scan_shell
                     that increments when species[neighbor] == match.

    The permanent axes `site_class` and `direction` are implicitly axis 0 and 1
    and do not appear in ModelSpec.key.axes; user-specified axes start at 2.
    """

    model_config = ConfigDict(frozen=True)

    name: str
    kind: Literal["enum", "count"]
    max: int = Field(gt=0, le=MAX_COUNT_CAP)

    # Only for kind='count'
    shell: str | None = None
    match: str | None = None  # species name, or literal "vac"

    # Only for kind='enum' with a species role
    skip_vacant: bool = False  # True => mover_species only enumerates non-vacant

    @field_validator("name")
    @classmethod
    def _name_simple(cls, v: str) -> str:
        if not v.isidentifier() or "__" in v:
            raise ValueError(f"axis name {v!r} must be a simple identifier")
        return v

    @model_validator(mode="after")
    def _shape_consistent(self) -> KeyAxis:
        if self.kind == "count":
            if self.shell is None or self.match is None:
                raise ValueError(f"count axis {self.name!r} requires shell and match")
        else:  # enum
            if self.shell is not None or self.match is not None:
                raise ValueError(f"enum axis {self.name!r} cannot specify shell/match")
        return self


class Key(BaseModel):
    """Ordered list of user-specified key axes. The permanent axes site_class
    (3 values) and direction (5 values) are prepended implicitly at codegen."""

    model_config = ConfigDict(frozen=True)

    axes: list[KeyAxis]

    @field_validator("axes")
    @classmethod
    def _unique_names(cls, v: list[KeyAxis]) -> list[KeyAxis]:
        names = [a.name for a in v]
        for permanent in PERMANENT_AXES:
            if permanent in names:
                raise ValueError(f"axis name {permanent!r} is reserved (implicit permanent axis)")
        if len(set(names)) != len(names):
            dups = {n for n in names if names.count(n) > 1}
            raise ValueError(f"duplicate axis names: {sorted(dups)}")
        return v


class RateData(BaseModel):
    """Paths to the training data and the physics parameters."""

    model_config = ConfigDict(frozen=True)

    primary: Path | None = None  # classified_events_with_families.csv; never opened by
    # codegen (only family_table is read), so a self-contained model may omit it and
    # avoid vendoring the large per-event catalogue.
    family_table: Path | None = None  # rate_lookup_table_family.csv (tier-6 fallback)
    fallback_scalar: Path | None = None  # rate_lookup_table.csv (tier-7 fallback, <110> only)
    temperature_K: float = Field(gt=0.0)
    k0_Hz: float = Field(gt=0.0)  # global prefactor; also the per-family HTST fallback
    prefactor_style: Literal["constant", "htst"] = "constant"
    # Hop landing-site gate m (0 = off, the default): a hop may fire only if the
    # mover keeps >= m occupied 1NN at the landing site, excluding its own origin.
    # Passed to translator.translate_all(min_final_coordination=m). NOTE: this
    # model does not forbid extra keys, so a misspelt key is silently ignored;
    # `pylatkmc-gen build` prints one line confirming the gate when m > 0.
    # strict: a TOML bool/string/float (true, "1", 1.0) is rejected, not coerced.
    hop_min_final_coordination: int = Field(default=0, ge=0, le=11, strict=True)

    @field_validator("primary", "family_table", "fallback_scalar")
    @classmethod
    def _absolute_or_relative(cls, v: Path | None) -> Path | None:
        # Paths are left unresolved here; the loader is responsible for rooting
        # them relative to the spec file's directory if relative.
        return v


class DissolutionSpec(BaseModel):
    """Analytical electrochemical-dissolution family parameters.

    When ``enabled``, the codegen appends one 1-action dissolution Process per
    (mover, occupied-neighbour histogram) for occupied coordinations in
    ``[min_coordination, max_coordination]``. The bare barrier ``E_bare`` is
    baked from ``epsilon_table`` (a per-bond ε table; see
    ``pylatkmc.dissolution_rate``); the overpotential term is applied at runtime
    via ``physics.overpotential_phi_eV`` so one binary runs at any potential.

    ``rate_law`` selects the electrochemical rate law the generated C
    ``rateconst_eval`` applies (``proclist.h``):

    - ``"clamped"`` (default) — ``k = nu_E * exp(-max(E_bare - phi, 0)/(kB*T))``:
      the barrier is floored at 0, so no Process exceeds ``nu_E``. The emitted
      ``proclist.{c,h}`` are byte-identical to the pre-``rate_law`` codegen.
    - ``"tafel_ceiling"`` — ``k = min(ceiling_Hz, nu_E * exp((phi - E_bare)/(kB*T)))``:
      no barrier floor (the Tafel branch continues past ``phi = E_bare``) and
      the rate is capped at ``ceiling_Hz`` (required, finite, ``> nu_E_Hz``).

    Non-electrochemical (hop) Processes are evaluated identically under both.

    The ``ceiling_Hz > nu_E_Hz`` check covers only the spec. The runtime INI
    override ``physics.dissolution_prefactor_Hz > 0`` replaces ``nu_E`` in the
    compiled binary without that check. The ceiling caps the rate after the
    exponential, so an override at or above the ceiling pins at the ceiling
    every electrochemical rate whose barrier ``Ea - phi`` is at most
    ``kB*T*ln(override/ceiling_Hz)`` (not only barrierless ones), while larger
    barriers still give ``override*exp(-(Ea - phi)/(kB*T))`` (codegen warns).

    Unknown keys are rejected (``extra="forbid"``): a misspelt ``rate_law`` or
    ``ceiling_Hz`` must not fall back silently to the default law.
    """

    model_config = ConfigDict(frozen=True, extra="forbid")

    enabled: bool = False
    epsilon_table: Path  # epsilon_table.toml; resolved relative to the spec dir
    nu_E_Hz: float = Field(default=1.0e4, gt=0.0)
    default_phi_eV: float = 0.0
    min_coordination: int = Field(default=3, ge=0)
    max_coordination: int = Field(default=9, gt=0)
    shell: Literal["1nn", "2nn"] = "1nn"
    rate_law: Literal["clamped", "tafel_ceiling"] = "clamped"
    ceiling_Hz: float | None = None  # required iff rate_law == "tafel_ceiling"

    @model_validator(mode="after")
    def _coord_range_ok(self) -> DissolutionSpec:
        if self.min_coordination > self.max_coordination:
            raise ValueError(
                f"min_coordination ({self.min_coordination}) must not exceed "
                f"max_coordination ({self.max_coordination})"
            )
        return self

    @model_validator(mode="after")
    def _rate_law_ok(self) -> DissolutionSpec:
        if self.rate_law == "tafel_ceiling":
            if self.ceiling_Hz is None:
                raise ValueError("rate_law = 'tafel_ceiling' requires ceiling_Hz")
            if not math.isfinite(self.ceiling_Hz) or self.ceiling_Hz <= self.nu_E_Hz:
                raise ValueError(
                    f"ceiling_Hz ({self.ceiling_Hz!r}) must be finite and > nu_E_Hz "
                    f"({self.nu_E_Hz!r}) for rate_law = 'tafel_ceiling'"
                )
        elif self.ceiling_Hz is not None:
            raise ValueError(
                f"ceiling_Hz ({self.ceiling_Hz!r}) is only valid with "
                f"rate_law = 'tafel_ceiling' (got rate_law = {self.rate_law!r})"
            )
        return self


class ExchangeSpec(BaseModel):
    """Surface/subsurface place exchange between two species (opt-in family).

    When ``enabled``, the codegen appends a pair-swap family
    (``pylatkmc.exchange.translate_exchange_family``): an EXPOSED atom of one
    species of ``species`` (at least ``min_vacant_nn1`` Vacant 1NN sites) swaps
    labels with a 1NN atom of the other species in the lattice layer directly
    below it (z - 1; on fcc(100) the four ``NC_NN1_DOWN_*`` neighbours). Both
    orientations (A on top / B below and B on top / A below) are emitted with
    the same rate, so the move is detailed-balance neutral. Occupancy does not
    change, only species labels.

    The rate is ``k = prefactor_Hz * exp(-Ea_eV / (kB*T))`` per (top, below)
    pair, evaluated at the runtime temperature like every other Process; it
    does not depend on coordination (a deliberate simplification).

    Exposure counts Vacant sites only: a missing neighbour (above the top
    lattice layer, which has no up neighbours) is not a vacancy, so an atom of
    a full top layer is never exposed.

    No field has a default: every physics value must be written in the spec.
    Unknown keys are rejected (``extra="forbid"``).
    """

    model_config = ConfigDict(frozen=True, extra="forbid")

    enabled: bool
    species: tuple[str, str]  # the exchanging pair, e.g. ["Ni", "Cr"]
    prefactor_Hz: float = Field(gt=0.0)  # nu_X, attempt frequency per pair
    Ea_eV: float = Field(ge=0.0)  # E_X, fixed barrier
    # Exposure: the top atom needs >= this many Vacant 1NN. >= 1 keeps every
    # eligible anchor next to a vacancy, i.e. inside the runtime active filter.
    min_vacant_nn1: int = Field(ge=1, le=12, strict=True)

    @model_validator(mode="after")
    def _pair_ok(self) -> ExchangeSpec:
        a, b = self.species
        if a == b:
            raise ValueError(f"exchange.species must be two different species; got {a!r} twice")
        if "Vacant" in self.species:
            raise ValueError("exchange.species must not include 'Vacant'")
        if not math.isfinite(self.prefactor_Hz) or not math.isfinite(self.Ea_eV):
            raise ValueError("exchange.prefactor_Hz and exchange.Ea_eV must be finite")
        return self


class ModelSpec(BaseModel):
    """Top-level specification for a compiled pylatkmc model.

    A single .kmcspec.toml deserialises into one ModelSpec. Everything the
    codegen and rate builder do is a pure function of this struct.
    """

    model_config = ConfigDict(frozen=True)

    name: str
    lattice: Literal["fcc"] = "fcc"  # scope-locked to FCC in this iteration
    species: list[str]  # first element must be "Vacant"
    shells: list[Shell]
    key: Key
    rate_data: RateData
    dissolution: DissolutionSpec | None = None
    exchange: ExchangeSpec | None = None

    # --------------------------------------------------------------
    # Invariants beyond what pydantic field validators can express.
    # --------------------------------------------------------------
    @field_validator("name")
    @classmethod
    def _name_simple(cls, v: str) -> str:
        if not v.isidentifier() or "__" in v:
            raise ValueError(f"model name {v!r} must be a simple identifier")
        return v

    @field_validator("species")
    @classmethod
    def _species_starts_with_vacant(cls, v: list[str]) -> list[str]:
        if not v or v[0] != "Vacant":
            raise ValueError(
                f"species list must start with 'Vacant'; got {v[0] if v else '<empty>'!r}"
            )
        if len(set(v)) != len(v):
            raise ValueError(f"duplicate species in list: {v}")
        # "Occupied" is the reserved ShellCondition pseudo-species (any
        # non-Vacant neighbour; pylatkmc.processes.OCCUPIED). A real species of
        # that name (any case) would collide with it in the generated C.
        reserved = [s for s in v if s.lower() == "occupied"]
        if reserved:
            raise ValueError(
                f"species name {reserved[0]!r} is reserved (the 'Occupied' "
                f"ShellCondition pseudo-species); rename it"
            )
        return v

    @model_validator(mode="after")
    def _shells_and_axes_cross_check(self) -> ModelSpec:
        shell_names = {s.name for s in self.shells}
        species_set = set(self.species) | {"vac"}  # 'vac' is alias for Vacant
        for axis in self.key.axes:
            if axis.kind == "count":
                if axis.shell not in shell_names:
                    raise ValueError(
                        f"axis {axis.name!r} references unknown shell "
                        f"{axis.shell!r}; known: {sorted(shell_names)}"
                    )
                if axis.match not in species_set:
                    raise ValueError(
                        f"axis {axis.name!r} matches unknown species "
                        f"{axis.match!r}; known: {sorted(species_set)}"
                    )
        return self

    @model_validator(mode="after")
    def _exchange_species_known(self) -> ModelSpec:
        if self.exchange is not None:
            unknown = [s for s in self.exchange.species if s not in self.species]
            if unknown:
                raise ValueError(f"exchange.species {unknown} are not spec species {self.species}")
        return self

    @model_validator(mode="after")
    def _cube_size_within_cap(self) -> ModelSpec:
        n = self.n_cube_entries()
        if n > MAX_CUBE_ENTRIES:
            raise ValueError(
                f"model cube has {n:,} entries which exceeds "
                f"MAX_CUBE_ENTRIES={MAX_CUBE_ENTRIES:,}. Reduce max on some "
                f"count axes or remove axes."
            )
        return self

    # --------------------------------------------------------------
    # Derived quantities used by the generator and rate builder.
    # --------------------------------------------------------------
    def all_axes(self) -> list[tuple[str, int]]:
        """Full axis list (permanent + user-specified) as (name, max_bin) tuples.
        The generator iterates this to emit the flat-key expression."""
        permanent = [("site_class", 3), ("direction", 5)]
        user = [(a.name, a.max) for a in self.key.axes]
        return permanent + user

    def n_cube_entries(self) -> int:
        n = 1
        for _, m in self.all_axes():
            n *= m
        return n

    def strides(self) -> list[int]:
        """Row-major strides for a flat key index (last axis is stride 1)."""
        axes = self.all_axes()
        strides = [1] * len(axes)
        for i in range(len(axes) - 2, -1, -1):
            strides[i] = strides[i + 1] * axes[i + 1][1]
        return strides

    def counted_species_in_shell(self, shell_name: str) -> list[str]:
        """Return the list of species (except 'vac') counted in `shell_name`.
        The generator uses this to emit the else-if cascade in scan_shell."""
        out: list[str] = []
        for axis in self.key.axes:
            if axis.kind == "count" and axis.shell == shell_name and axis.match != "vac":
                out.append(axis.match)  # type: ignore[arg-type]  # mypy: covered by validator
        return out

    def has_mover_species_axis(self) -> bool:
        return any(a.name == "mover_species" for a in self.key.axes)

    def axis_index(self, name: str) -> int:
        """Return the 0-based position of `name` in all_axes(). KeyError if unknown."""
        for i, (n, _) in enumerate(self.all_axes()):
            if n == name:
                return i
        raise KeyError(f"unknown axis: {name!r}")

    def linear_index(self, key_values: tuple[int, ...]) -> int:
        """Flatten an N-tuple key (in all_axes() order) to a cube index.

        Raises ValueError if any value is out of range for its axis.
        """
        axes = self.all_axes()
        if len(key_values) != len(axes):
            raise ValueError(f"expected {len(axes)} key values, got {len(key_values)}")
        strides = self.strides()
        out = 0
        for v, (name, max_bin), s in zip(key_values, axes, strides, strict=True):
            if v < 0 or v >= max_bin:
                raise ValueError(f"axis {name!r} value {v} out of range [0, {max_bin})")
            out += v * s
        return out
