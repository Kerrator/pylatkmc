"""Shared file grammar and run invariants for NiCr parting tools."""

from __future__ import annotations

import hashlib
import json
import math
import re
import sys
from collections.abc import Callable, Iterable, Sequence
from decimal import Decimal
from pathlib import Path
from typing import TYPE_CHECKING, Any

Record = dict[str, Any]
Ini = dict[str, Record]

if TYPE_CHECKING or __package__:
    from .slab_substrate_patch import Slab, require
else:
    from slab_substrate_patch import require


def sha(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for data in iter(lambda: fp.read(1 << 20), b""):
            h.update(data)
    return h.hexdigest()


def unique(pairs: Iterable[Sequence[Any]]) -> Record:
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate key {key}")
        result[key] = value
    return result


def decode(text: str) -> Record:
    result: Record = json.loads(text, object_pairs_hook=unique)
    require(isinstance(result, dict), "expected JSON object")
    json.dumps(result, allow_nan=False)
    return result


def single(path: Path) -> None:
    require(
        path.is_file() and not path.is_symlink() and path.stat().st_nlink == 1,
        f"missing or linked file {path}",
    )


def read(path: Path) -> Record:
    single(path)
    return decode(path.read_text())


def number(value: Any) -> bool:
    return type(value) in (int, float) and math.isfinite(value) and value >= 0


def count(value: Any) -> bool:
    return type(value) is int and value >= 0


def matches(actual: Any, expected: Any) -> bool:
    """JSON equality, with exact integer fields and no boolean coercions."""
    if type(expected) is float:
        return type(actual) in (int, float) and actual == expected
    if type(actual) is not type(expected):
        return False
    if isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(
            matches(actual[k], v) for k, v in expected.items()
        )
    if isinstance(expected, list):
        return len(actual) == len(expected) and all(
            matches(a, b) for a, b in zip(actual, expected, strict=True)
        )
    return bool(actual == expected)


def uint(text: str) -> int:
    require(re.fullmatch("[0-9]+", text) and int(text) < 2**64, f"invalid count {text!r}")
    return int(text)


def real(text: str) -> float:
    require(
        re.fullmatch(r"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?", text),
        f"invalid number {text!r}",
    )
    v = float(text)
    require(
        math.isfinite(v) and (abs(v) >= sys.float_info.min or Decimal(text).is_zero()),
        "number out of range",
    )
    return v


def switch(text: str) -> int:
    require(text in ("0", "1"), "switch must be 0 or 1")
    return int(text)


def targets(text: str) -> list[float]:
    values = [real(item.strip()) for item in text.split(",")]
    require(
        len(values) <= 256 and values[0] > 0 and values == sorted(set(values)), "invalid targets"
    )
    return values


def stop_rule(text: str) -> str:
    require(text in ("max_time", "sample_after_max_time"), "invalid stop rule")
    return text


# Only the case-sensitive section.key pairs consumed by config_reader.c.
KEYS: dict[str, dict[str, Callable[[str], Any]]] = {
    "run": dict(
        max_steps=uint,
        max_time_s=real,
        sample_every=uint,
        summary_every=uint,
        base_seed=uint,
        write_xyz=switch,
        write_log=switch,
        stop_rule=stop_rule,
    ),
    "paths": dict(initconfig_path=str, output_root=str, ratetable_path=str),
    "physics": dict(
        temperature_K=real,
        overpotential_phi_eV=real,
        dissolution_prefactor_Hz=real,
        max_dissolution_events=uint,
        detached_removal_every=uint,
        frozen_base=switch,
    ),
    "observe": dict(
        parting=switch,
        snapshots=switch,
        targets_s=targets,
        event_counts=switch,
        fixed_clock_count=uint,
        fixed_clock_hz=real,
    ),
    "validation": dict(rng_replay_path=str),
}


def parse_ini(path: Path, *, launching: bool = True) -> Ini:
    """Reject anything that C would ignore, truncate, or parse only in part."""
    ini: Ini = {}
    section = ""
    for line in path.read_bytes().split(b"\n"):
        require(len(line) < 8191 and b"\0" not in line, "invalid INI line")
        text = re.split(rb"[#;]", line, maxsplit=1)[0].strip().decode("ascii")
        if not text:
            continue
        if text.startswith("["):
            section = text[1:-1]
            require(
                text.endswith("]") and section in KEYS and section not in ini,
                f"invalid or duplicate INI section {text}",
            )
            ini[section] = {}
            continue
        key, eq, val = text.partition("=")
        key, val = key.rstrip(), val.lstrip()
        require(
            section and eq and key in KEYS[section] and key not in ini[section],
            f"invalid or duplicate INI key {section}.{key}",
        )
        parser = KEYS[section][key]
        if parser is str:
            require(0 < len(val) < 510, "invalid path length")
        ini[section][key] = parser(val)
    run, phys = ini["run"], ini["physics"]
    obs = ini.setdefault("observe", {})
    require(
        phys.get("temperature_K", 500) > 0
        and phys.get("dissolution_prefactor_Hz", 0) >= 0
        and run.get("max_time_s", 0) >= 0
        and run.get("max_steps", 1000000) > 0,
        "invalid physics or limits",
    )
    if run.get("stop_rule") == "sample_after_max_time":
        require(run.get("max_time_s", 0) > 0 and run.get("sample_every", 1000) > 0, "bad stop rule")
    if launching:
        require(
            "summary_every" not in run
            and "ratetable_path" not in ini["paths"]
            and "rng_replay_path" not in ini.get("validation", {}),
            "inert launch key",
        )
        require(not obs.get("parting") or obs.get("event_counts", 1), "conflicting event_counts")
        require(not obs.get("fixed_clock_hz") or obs.get("fixed_clock_count"), "inert fixed clock")
    require(not obs.get("snapshots") or obs.get("parting"), "snapshots require parting")
    if obs.get("parting"):
        require(
            run.get("sample_every", 1000) > 0 and not obs.get("fixed_clock_count"),
            "invalid parting sampling",
        )
        if launching:
            require(
                run.get("max_time_s", 0) >= obs.get("targets_s", [2])[-1],
                "time limit below last target",
            )
    else:
        require("targets_s" not in obs, "targets require parting")
    return ini


def check_bracket(row: Record, final_step: int) -> None:
    """Only targets and pre-event records can predict the next event time."""
    kind, t, target, nxt = row["kind"], row["time_s"], row["target_s"], row["next_s"]
    if nxt is not None:
        require(row["step"] < final_step and number(nxt) and t < nxt, "bad next time")
    if kind == "target":
        require(
            number(target)
            and t <= target
            and (target < nxt if nxt is not None else t == target and row["step"] == final_step),
            "bad target bracket",
        )
    elif kind.startswith("before_"):
        require(target is None and nxt is not None, "invalid pre-event")
    else:
        require(target is None and nxt is None, "invalid time fields")


def check_next_time(prev: Record, row: Record) -> None:
    if row["step"] > prev["step"]:
        require(row["time_s"] > prev["time_s"], "nonadvancing clock")
    nxt = prev["next_s"]
    if nxt is None:
        return
    gap = row["step"] - prev["step"]
    if gap == 0:
        require(row["next_s"] == nxt, "inconsistent bracket")
    elif gap == 1:
        require(row["time_s"] == nxt, "bad next time")
    else:
        require(row["time_s"] > nxt, "next time beyond sample")


def check_stop(rows: list[Record], run: Record) -> None:
    """A bracket fixes the first eligible stop even between native samples."""
    limit = run.get("max_time_s", 0)
    if not limit:
        return
    last = rows[-1]
    require(last["time_s"] >= limit, "trace stopped before time limit")
    stride = run.get("sample_every", 1000) if run.get("stop_rule") == "sample_after_max_time" else 1
    for row in rows:
        if row["time_s"] >= limit:
            due = ((row["step"] + stride - 1) // stride) * stride
            require(last["step"] <= due, "earlier eligible stop")
    for row in rows:
        step, t, nxt = row["step"], row["time_s"], row["next_s"]
        if t == limit or (t < limit and nxt is not None and nxt >= limit):
            first = step + int(t < limit)
            due = ((first + stride - 1) // stride) * stride
            require(
                last["step"] == due
                and (due != first or last["time_s"] == (t if t == limit else nxt)),
                "invalid stop bracket",
            )


def check_summary(summary: Record, slab: Slab, ini: Ini) -> None:
    """Validate the singleton status and the only supported loss channels."""
    run, physics = ini["run"], ini["physics"]
    for key in (
        "run_rc",
        "rank",
        "n_sites",
        "n_vac",
        "base_seed",
        "n_steps",
        "n_dissolution",
        "n_procs",
    ):
        require(count(summary[key]), f"invalid {key}")
    require(
        summary["rank"] == summary["run_rc"] == 0
        and summary["n_sites"] == len(slab.positions)
        and summary["base_seed"] == run.get("base_seed", 42),
        "wrong rank, status, seed or size",
    )
    require(
        number(summary["temperature_K"])
        and summary["temperature_K"] == float(f"{physics.get('temperature_K', 500):.3f}"),
        "wrong temperature",
    )
    require(
        summary.get("stop_rule", "max_time") == run.get("stop_rule", "max_time"), "wrong stop rule"
    )
    steps, elapsed = summary["n_steps"], summary["total_time_s"]
    cap, limit = run.get("max_steps", 1000000), run.get("max_time_s", 0)
    require(
        number(elapsed)
        and 0 < steps <= cap
        and (elapsed >= float(f"{limit:.9e}") if limit else steps == cap),
        "incomplete run or step cap exceeded",
    )
    cleanup = physics.get("detached_removal_every", 0)
    removed = 0
    for name in ("Ni", "Fe", "Cr"):
        key = f"n_detached_removed_{name}"
        if cleanup:
            require(count(summary[key]), "bad cleanup count")
            removed += summary[key]
        if not cleanup or name == "Fe":
            require(matches(summary.get(key, 0), 0), "unsupported cleanup")
        for family in ("escaped_top", "returned"):
            require(
                matches(summary.get(f"n_{family}_{name}", 0), 0), "unsupported escape or return"
            )
        key = f"n_dissolution_{name}"
        if key in summary:
            require(
                matches(summary[key], summary["n_dissolution"] if name == "Cr" else 0),
                "wrong dissolution species",
            )
    for key in ("n_escaped_top", "n_returned"):
        require(matches(summary.get(key, 0), 0), "unsupported loss channel")
    require(
        matches(summary.get("n_detached_removed", None if cleanup else 0), removed)
        and (not removed or steps >= cleanup),
        "wrong cleanup total",
    )
    require(
        summary["n_vac"] == slab.species.count(0) + removed + summary["n_dissolution"]
        and summary["n_dissolution"] <= steps,
        "wrong vacancy or dissolution total",
    )
