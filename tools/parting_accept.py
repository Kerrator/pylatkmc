"""Run one predeclared NiCr pilot or validate the complete batch. See docs/PARTING.md."""

from __future__ import annotations

import argparse
import csv
import itertools
import json
import math
import re
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING or __package__:
    from . import strict_parting as strict
    from .parting_protocol import (
        Ini,
        Record,
        check_summary,
        count,
        decode,
        matches,
        number,
        parse_ini,
        read,
        real,
        sha,
        uint,
    )
    from .parting_run import launch, observer_build
    from .slab_substrate_patch import CR, NI, VAC, Slab, builder_record, require
else:
    import strict_parting as strict
    from parting_protocol import (
        check_summary,
        count,
        decode,
        matches,
        number,
        parse_ini,
        read,
        real,
        sha,
        uint,
    )
    from parting_run import launch, observer_build
    from slab_substrate_patch import CR, NI, VAC, Slab, builder_record, require

ROOT = Path(__file__).resolve().parents[1]
MODELS = {
    "nicr_sharedhop_cr_" + name: n
    for name, n in (
        ("mehl001", 318),
        ("slope032", 318),
        ("mehl001_m3x141", 326),
        ("mehl001_m3x120", 326),
    )
}
CHANNELS = ["dissolution_cr", "hop_cr_cr", "hop_cr_ni"]
SWAPS = ["surface_exchange_cr_up", "surface_exchange_ni_up"]
LOG = ["step", "time_s", "dt_s", "n_vac", "k_tot", "k_event", "Ea_eV", "proc_id", "site"]
DET = ["n_det_Ni", "n_det_Fe", "n_det_Cr"]
KINDS = {
    "zero",
    "native",
    "target",
    "hit",
    "cleanup_hit",
    "cleanup_restored",
    "recross",
    "before_crossing",
    "before_bottom",
    "bottom",
    "stop",
}


def balance(
    initial: int, remaining: int, dissolved: int, removed: int, escaped: int, returned: int
) -> None:
    require(
        all(map(count, (initial, remaining, dissolved, removed, escaped, returned))),
        "invalid ledger",
    )
    require(initial + returned == remaining + dissolved + removed + escaped, "species imbalance")


def plan_runs(plan: Record) -> dict[str, Record]:
    """Require the declared Cartesian product, including completely absent groups."""
    require(re.fullmatch("[a-f0-9]{40}", plan["commit"]), "need a clean commit pin")
    axes = [plan[k] for k in ("models", "cr_pct", "bases", "seeds")]
    for axis in axes:
        require(
            isinstance(axis, list) and axis and len(axis) == len(set(axis)), "bad or duplicate axis"
        )
    require(
        set(axes[0]) <= MODELS.keys() and set(axes[2]) <= {"legacy", "frozen"}, "unknown model/base"
    )
    require(
        all(count(c) and 0 < c < 100 for c in axes[1]) and all(map(count, axes[3])),
        "invalid composition/seed",
    )
    targets = plan["targets_s"]
    require(
        all(number(t) and t > 0 for t in targets)
        and 2 in targets
        and sorted(set(targets)) == targets,
        "invalid targets",
    )
    expected = set(itertools.product(*axes))
    runs: dict[str, Record] = {}
    pairs: dict[tuple[int, int], tuple[str, str, int]] = {}
    physical: set[tuple[str, str, int, str]] = set()
    for r in plan["runs"]:
        key = (r["model"], r["cr_pct"], r["base"], r["seed"])
        tag = r["tag"]
        require(
            re.fullmatch(r"[A-Za-z0-9_-]+", tag) and tag not in runs and key in expected,
            "unexpected/duplicate run",
        )
        expected.remove(key)
        require(
            count(r["base_seed"]) and count(r["seed"]) and count(r["cr_pct"]),
            "bad seed/composition",
        )
        identity = r["model"], r["base"], r["seed"], r["slab_sha256"]
        require(identity not in physical, "identical slab across composition groups")
        physical.add(identity)
        pair = (r["slab_sha256"], r["builder_sha256"], r["base_seed"])
        require(pairs.setdefault((r["cr_pct"], r["seed"]), pair) == pair, "unmatched slab/kinetics")
        runs[tag] = r
    require(not expected, f"missing declared runs {expected}")
    return runs


def preflight(root: Path, plan: Record, r: Record) -> tuple[Path, Slab, Ini]:
    run = root / r["tag"]
    require(run.is_dir() and not run.is_symlink(), "bad run directory")
    model = r["model"]
    build = plan["builds"][model]
    binary = (root / build["binary"]).resolve()
    inputs = {
        "binary_sha256": binary,
        "slab_sha256": run / "slab.kmcinit",
        "builder_sha256": run / "builder.json",
        "input_sha256": run / "input.ini",
    }
    for k, path in inputs.items():
        require(
            not path.is_symlink() and sha(path) == (build if k == "binary_sha256" else r)[k],
            f"wrong {k} pin",
        )
    bm = observer_build(binary)
    pins = {
        "commit": plan["commit"],
        "model": model,
        "binary_sha256": build["binary_sha256"],
        "PYLATKMC_INCREMENTAL": "ON",
        "PYLATKMC_OBSERVE": "ON",
        "PYLATKMC_REPLAY_ORDER": "ON",
        "PYLATKMC_INCREMENTAL_ORACLE": "OFF",
        "CMAKE_BUILD_TYPE": "Release",
    }
    for ext in ("c", "h"):
        pins[f"proclist_{ext}_sha256"] = sha(
            ROOT / "models" / model / "generated" / f"proclist.{ext}"
        )
    pins["reach_template_sha256"] = sha(binary.parent / "incremental/pt_reach_template.h")
    require(pins.items() <= bm.items(), "wrong build, model, flags or generated inputs")
    slab = Slab.read(run / "slab.kmcinit")
    record = read(run / "builder.json")
    require(matches(record, builder_record(slab, r["cr_pct"])), "wrong builder record")
    ini = parse_ini(run / "input.ini")
    settings, physics, obs = ini["run"], ini["physics"], ini["observe"]
    require(
        ini["paths"]["output_root"] == "." and ini["paths"]["initconfig_path"] == "slab.kmcinit",
        "wrong paths",
    )
    require(
        obs["parting"] == 1
        and not obs.get("fixed_clock_hz")
        and slab.header["seed"] == r["seed"]
        and settings["base_seed"] == r["base_seed"],
        "wrong observer/seeds",
    )
    require(
        obs.get("targets_s", [2]) == plan["targets_s"] and settings["sample_every"] > 0,
        "wrong targets/stride",
    )
    require(
        not settings.get("write_xyz", 1) or settings["sample_every"] == 1,
        "XYZ pilot requires stride 1",
    )
    require(physics.get("frozen_base", 0) == int(r["base"] == "frozen"), "wrong base")
    require(
        physics["max_dissolution_events"] > slab.composition()["Cr"] > 0,
        "insufficient dissolution budget or missing Cr",
    )
    require(
        settings["max_steps"] > 0
        and settings["max_time_s"] >= plan["targets_s"][-1]
        and physics["temperature_K"] > 0
        and math.isfinite(physics["overpotential_phi_eV"]),
        "bad stopping limits or physics",
    )
    return binary, slab, ini


def check_layers(row: Record, slab: Slab, initial: list[list[int]], frozen: bool) -> None:
    layers = row["layers"]
    require(len(layers) == slab.layers, "missing layers")
    for z, (layer, orig) in enumerate(zip(layers, initial, strict=True)):
        require(
            isinstance(layer, list)
            and len(layer) == 12
            and all(map(count, layer[:10]))
            and all(type(v) is int for v in layer[10:]),
            "bad layer row",
        )
        require(
            sum(layer[:3]) == slab.area
            and layer[3] <= layer[2]
            and layer[4] <= layer[0]
            and layer[5] <= layer[1],
            "impossible layer",
        )
        for s in (0, 1):
            require(
                orig[s] + layer[10 + s] == layer[s] + layer[6 + s] + layer[8 + s],
                "layer transfer mismatch",
            )
        if frozen and z < 2:
            require(layer == orig, "frozen base changed")
    # Every path must cross the intervening planes. A completely
    # connected plane supports every matching site in the adjacent plane.
    solid = wet = slab.area
    for lower, upper in zip(layers, reversed(layers), strict=True):
        attached = lower[4] + lower[5]
        require(
            (solid or not attached) and (solid != slab.area or attached == sum(lower[:2])),
            "impossible solid connectivity",
        )
        require(
            (wet or not upper[3]) and (wet != slab.area or upper[3] == upper[2]),
            "impossible wet connectivity",
        )
        solid, wet = attached, upper[3]
    for s in (0, 1):
        # The four supported binaries have neither a return nor an escape family.
        balance(
            sum(layer[s] for layer in initial),
            sum(layer[s] for layer in layers),
            sum(layer[6 + s] for layer in layers),
            sum(layer[8 + s] for layer in layers),
            0,
            0,
        )
    require(
        sum(layer[6] for layer in layers) == 0
        and sum(layer[7] for layer in layers)
        == row["dissolved_cr"]
        == row["channels"]["dissolution_cr"],
        "chemistry mismatch",
    )
    require(
        strict.depth(slab, [layer[1] for layer in initial], [layer[1] for layer in layers])
        == row["depth"],
        "wrong depth",
    )
    facts = strict.structure(layers, slab.alloy)
    require(
        row["bottom_access"] == facts["bottom_access"]
        and row["breakup"] == (10 * facts["floating_ni"] > facts["ni_above"]),
        "bad topology flags",
    )


def check_interval(prev: Record, row: Record, cadence: int) -> None:
    delta = {k: v - prev["channels"][k] for k, v in row["channels"].items()}
    swaps = sum(delta.get(name, 0) for name in SWAPS)
    due = cadence and row["step"] // cadence > prev["step"] // cadence
    pairs = list(zip(prev["layers"], row["layers"], strict=True))
    if not due:
        require(all(a[8:10] == b[8:10] for a, b in pairs), "unscheduled cleanup")
    # Net traffic across each horizontal cut is a lower bound on the
    # number of adjacent-plane moves. A swap moves one atom of each species.
    for idx, hop in ((10, "hop_cr_ni"), (11, "hop_cr_cr")):
        flux = moves = 0
        for a, b in pairs:
            flux += b[idx] - a[idx]
            moves += abs(flux)
        require(flux == 0 and moves <= delta[hop] + swaps, "impossible layer transfer")
    if row["kind"] in ("cleanup_hit", "cleanup_restored"):
        removed = row["cleanup_cr"]
        require(
            due and len(removed) == len(pairs) and all(map(count, removed)) and sum(removed) > 0,
            "bad cleanup transition",
        )
        require(
            all(
                n <= b[9] - a[9] and (prev["step"] + 1 != row["step"] or n == b[9] - a[9])
                for n, (a, b) in zip(removed, pairs, strict=True)
            ),
            "bad cleanup deltas",
        )


def observations(
    rep: Path, slab: Slab, manifest: Record, summary: Record
) -> tuple[list[Record], list[Record]]:
    names = CHANNELS + (SWAPS if summary["n_procs"] == 326 else [])
    processes = process_channels(manifest["model"], names)
    events: dict[int, tuple[int, int]] = {}
    initial = [layer + [0] * 6 for layer in strict.topology(slab, slab.species)]
    rows: list[Record] = []
    seen = set()
    targets = []
    threshold = (46 * slab.alloy + 99) // 100
    for line in (rep / "parting.jsonl").open():
        require(line.endswith("\n"), "truncated observation")
        row = decode(line)
        kind, step, t = row["kind"], row["step"], row["time_s"]
        target, nxt = row["target_s"], row["next_s"]
        require(
            kind in KINDS
            and count(step)
            and number(t)
            and count(row["rejects"])
            and row["rejects"] == 0,
            "invalid kind, clock or rejected draw",
        )
        fields = {
            "schema",
            "kind",
            "step",
            "time_s",
            "target_s",
            "next_s",
            "rejects",
            "depth",
            "channels",
            "layers",
            "dissolved_cr",
            "bottom_access",
            "breakup",
        }
        if kind in ("bottom", "before_bottom"):
            fields.update(("attached_before", "wet_before"))
            require(
                all(count(row[k]) and row[k] <= 1 for k in ("attached_before", "wet_before")),
                "bad bottom flags",
            )
        if kind.startswith("cleanup_"):
            fields.add("cleanup_cr")
        if kind not in ("zero", "target", "stop"):
            fields.update(("site", "proc"))
        require(set(row) == fields and matches(row["schema"], 2), "bad checkpoint schema")
        key = (kind, step, target)
        require(
            key not in seen
            and all(count(row[k]) for k in ("depth", "dissolved_cr", "bottom_access", "breakup")),
            "duplicate/bad observation",
        )
        seen.add(key)
        channels = row["channels"]
        require(
            list(channels) == names
            and all(map(count, channels.values()))
            and sum(channels.values()) == step,
            "bad channel ledger",
        )
        if kind == "target":
            require(
                number(target)
                and t <= target
                and (
                    (number(nxt) and target < nxt)
                    or (nxt is None and t == target and step == summary["n_steps"])
                ),
                "bad target bracket",
            )
            targets.append(target)
        elif kind.startswith("before_"):
            require(
                target is None and number(nxt) and t <= nxt,
                "invalid pre-event",
            )
        else:
            require(target is None and nxt is None, "invalid time fields")
        if kind not in ("zero", "target", "stop"):
            require(
                count(row["site"])
                and row["site"] < len(slab.positions)
                and count(row["proc"])
                and row["proc"] < summary["n_procs"],
                "bad event identity",
            )
            event_step = step + int(kind.startswith("before_"))
            event = row["proc"], row["site"]
            require(events.setdefault(event_step, event) == event, "mismatched event identity")
        check_layers(row, slab, initial, manifest["base"] == "frozen")
        if not rows:
            require(kind == "zero" and t == step == 0 and row["layers"] == initial, "bad zero")
        else:
            prev = rows[-1]
            require(
                kind != "zero"
                and prev["kind"] != "stop"
                and t >= prev["time_s"]
                and step >= prev["step"],
                "bad order",
            )
            require(
                all(channels[k] >= prev["channels"][k] for k in names)
                and all(
                    a[j] <= b[j]
                    for a, b in zip(prev["layers"], row["layers"], strict=True)
                    for j in range(6, 10)
                ),
                "decreasing counter",
            )
            check_interval(prev, row, manifest["detached_removal_every"])
            if step in events and step > prev["step"]:
                proc, site = events[step]
                channel = processes[proc]
                require(channels[channel] > prev["channels"][channel], "event channel mismatch")
                if channel == "dissolution_cr":
                    z = site // slab.area
                    require(row["layers"][z][7] > prev["layers"][z][7], "wrong dissolution plane")
            if step == prev["step"]:
                require(
                    t == prev["time_s"] and row["layers"] == prev["layers"],
                    "inconsistent repeated state",
                )
            if prev["next_s"] is not None:
                if step == prev["step"]:
                    require(nxt == prev["next_s"], "inconsistent bracket")
                elif step == prev["step"] + 1:
                    require(t == prev["next_s"], "bad next time")
                else:
                    require(t >= prev["next_s"], "next time beyond sample")
        rows.append(row)
    require(targets == manifest["targets_s"], "incomplete target schedule")
    stop = rows[-1]
    require(
        stop["kind"] == "stop"
        and stop["step"] == summary["n_steps"] == summary["observe"]["total_events"]
        and stop["channels"] == summary["observe"]["channel_counts"]
        and stop["dissolved_cr"] == summary["n_dissolution"]
        and sum(layer[2] for layer in stop["layers"]) == summary["n_vac"]
        and float(f"{stop['time_s']:.9e}") == summary["total_time_s"],
        "stop mismatch",
    )
    for i, name in enumerate(("Ni", "Cr")):
        require(
            sum(layer[8 + i] for layer in stop["layers"])
            == summary.get(f"n_detached_removed_{name}", 0),
            "cleanup mismatch",
        )
    native = [row for row in rows if row["kind"] == "native"]
    stride = manifest["sample_every"]
    require(
        len(native) == stop["step"] // stride
        and all(row["step"] == i * stride for i, row in enumerate(native, 1)),
        "incomplete native schedule",
    )
    bottom = [r for r in rows if r["kind"] == "bottom"]
    before = [r for r in rows if r["kind"] == "before_bottom"]
    require(
        len(bottom) == len(before) and bool(bottom) == bool(stop["layers"][2][7]),
        "missing bottom checkpoint",
    )
    qualified = False
    for i, (a, b) in enumerate(zip(before, bottom, strict=True)):
        require(
            a["step"] + 1 == b["step"]
            and a["next_s"] == b["time_s"]
            and (a["proc"], a["site"]) == (b["proc"], b["site"])
            and processes[a["proc"]] == "dissolution_cr"
            and a["site"] // slab.area == 2
            and not qualified
            and a["layers"][2][7] == i
            and b["layers"][2][7] == i + 1
            and all(a[k] == b[k] and a[k] in (0, 1) for k in ("wet_before", "attached_before")),
            "bad bottom event",
        )
        qualified = bool(b["attached_before"] and b["wet_before"])
    require(qualified or len(bottom) == stop["layers"][2][7], "missing unqualified attack")
    pre = [r for r in rows if r["kind"] == "before_crossing"]
    post = [r for r in rows if r["kind"] in ("hit", "recross", "cleanup_restored")]
    require(len(pre) == len(post), "missing crossing pair")
    for a, b in zip(pre, post, strict=True):
        # Reconstruct the state immediately after the ordinary event and
        # before any cleanup from the per-plane removal deltas.
        event_cr = [y[1] + y[9] - x[9] for x, y in zip(a["layers"], b["layers"], strict=True)]
        require(
            (strict.depth(slab, [layer[1] for layer in initial], event_cr) >= threshold)
            == (b["kind"] == "hit"),
            "wrong ordinary crossing cause",
        )
        require(
            a["step"] + 1 == b["step"]
            and a["next_s"] == b["time_s"]
            and (a["proc"], a["site"]) == (b["proc"], b["site"]),
            "bad crossing pair",
        )
    above = False
    for row in rows:
        if row["kind"].startswith("cleanup_"):
            cr = [layer[1] + n for layer, n in zip(row["layers"], row["cleanup_cr"], strict=True)]
            require(
                strict.depth(slab, [layer[1] for layer in initial], cr) < threshold
                and above == (row["kind"] == "cleanup_restored"),
                "false cleanup crossing",
            )
            above = True
        elif row["kind"] in ("hit", "recross"):
            require(above != (row["kind"] == "hit"), "duplicate threshold transition")
            above = not above
        require(above == (row["depth"] >= threshold), "missing threshold transition")
    return rows, native


def process_channels(model: str, names: list[str]) -> list[str]:
    """Map process IDs with the pinned channel dictionary emitted beside the rates."""
    header = (ROOT / "models" / model / "generated/proclist.h").read_text()
    labels = header.split("pylatkmc_channel_names[", 1)[1].split("};", 1)[0]
    require(re.findall(r'"(\w+)"', labels) == names, "bad generated channel names")
    table = header.rsplit("pylatkmc_proc_channel[", 1)[-1].split("{", 1)[1].split("}", 1)[0]
    indices = [int(i) for i in table.split(",") if i.strip()]
    require(
        len(indices) == MODELS[model] and all(0 <= i < len(names) for i in indices),
        "bad process dictionary",
    )
    return [names[i] for i in indices]


def process_directions(model: str) -> list[str | None]:
    """Read the direction of each two-site action in generated enum order."""
    source = (ROOT / "models" / model / "generated/proclist.c").read_text()
    labels = re.findall(r"^    P_(\w+),$", source, re.MULTILINE)
    require(len(labels) == MODELS[model], "bad generated process enum")
    return [
        next((field[4:] for field in label.split("__") if field.startswith("nn1_")), None)
        for label in labels
    ]


def partner(slab: Slab, site: int, direction: str) -> int:
    ny = int(slab.header["ny"])
    z, xy = divmod(site, slab.area)
    x, y = divmod(xy, ny)
    if "_" in direction:
        vertical, signs = direction.split("_")
        dx, dy = (z % 2 - (sign == "m") for sign in signs)
        z += {"up": 1, "down": -1}[vertical]
    else:
        dx, dy = {"px": (1, 0), "mx": (-1, 0), "py": (0, 1), "my": (0, -1)}[direction]
    require(0 <= z < slab.layers, "event across a free surface")
    return z * slab.area + (x + dx) % int(slab.header["nx"]) * ny + (y + dy) % ny


def check_action(
    slab: Slab,
    previous: bytearray,
    state: bytearray,
    prior: Record,
    row: Record,
    channel: str,
    direction: str | None,
    manifest: Record,
) -> None:
    """Independently apply the generated event, then any scheduled cleanup."""
    site = row["site"]
    expected = bytearray(previous)
    dissolved = [layer[7] for layer in prior["layers"]]
    removed = [layer[8:10] for layer in prior["layers"]]
    if channel == "dissolution_cr":
        require(previous[site] == CR and state[site] == VAC, "wrong Cr dissolution site")
        expected[site] = VAC
        dissolved[site // slab.area] += 1
    else:
        if direction is None:
            raise ValueError("missing generated direction")
        other = partner(slab, site, direction)
        pair = {
            "hop_cr_cr": (VAC, CR),
            "hop_cr_ni": (VAC, NI),
            "surface_exchange_cr_up": (NI, CR),
            "surface_exchange_ni_up": (CR, NI),
        }[channel]
        require((previous[site], previous[other]) == pair, "wrong event endpoints")
        expected[site], expected[other] = pair[::-1]
    if manifest["base"] == "frozen":
        require(expected[: 2 * slab.area] == slab.species[: 2 * slab.area], "write to frozen site")
    cadence = manifest["detached_removal_every"]
    if cadence and row["step"] % cadence == 0:
        solid = strict.connected(slab, expected, 0, False)
        if solid:
            for i, sp in enumerate(expected):
                if sp and i not in solid:
                    removed[i // slab.area][int(sp == CR)] += 1
                    expected[i] = VAC
    require(state == expected, "wrong XYZ event or cleanup")
    require(
        dissolved == [layer[7] for layer in row["layers"]]
        and removed == [layer[8:10] for layer in row["layers"]],
        "wrong per-layer loss",
    )


def check_elapsed(dt: float, prior: Record, row: Record) -> None:
    elapsed = row["time_s"] - prior["time_s"]
    # The log prints dt with %.6e. A subtraction of successive full
    # precision state clocks can also lose up to one ulp of the later clock.
    half_unit = 0.5 * 10 ** (int(f"{dt:.6e}".split("e")[1]) - 6) if dt else 0
    tolerance = half_unit + math.ulp(row["time_s"])
    require(
        0 <= dt <= elapsed + tolerance
        and (row["step"] != prior["step"] + 1 or abs(dt - elapsed) <= tolerance),
        "impossible log dt",
    )


def check_streams(
    rep: Path,
    slab: Slab,
    manifest: Record,
    summary: Record,
    rows: list[Record],
    native: list[Record],
) -> None:
    names = list(rows[0]["channels"])
    with (rep / "event_counts.csv").open() as fp:
        reader = csv.reader(fp, strict=True)
        require(
            next(reader) == ["sample", "target_s", "step", "event_time_s", *names],
            "bad counter header",
        )
        for line, row in zip(reader, [*native, rows[-1]], strict=True):
            require(
                line[:1] == [row["kind"]]
                and len(line) == len(names) + 4
                and real(line[1]) == row["time_s"] == real(line[3])
                and uint(line[2]) == row["step"]
                and list(map(uint, line[4:])) == list(row["channels"].values()),
                "wrong counter row",
            )
    channels = process_channels(manifest["model"], names)
    if manifest["write_log"]:
        prior = rows[0]
        with (rep / "pykmc.out").open() as fp:
            det = DET if "n_detached_removed" in summary else []
            require(fp.readline().split() == ["#", *LOG, *det], "bad log header")
            for log_line, row in zip(fp, native, strict=True):
                fields = log_line.split()
                require(log_line.endswith("\n"), "truncated log")
                require(
                    len(fields) == len(LOG) + len(det)
                    and uint(fields[0]) == row["step"]
                    and real(fields[1]) == float(f"{row['time_s']:.9e}")
                    and uint(fields[3]) == sum(layer[2] for layer in row["layers"])
                    and all(math.isfinite(real(v)) for v in fields)
                    and real(fields[2]) >= 0
                    and 0 < real(fields[5]) <= real(fields[4])
                    and 0 <= uint(fields[7]) < summary["n_procs"]
                    and 0 <= uint(fields[8]) < summary["n_sites"],
                    "bad log row",
                )
                check_elapsed(real(fields[2]), prior, row)
                channel = channels[uint(fields[7])]
                require(
                    uint(fields[7]) == row["proc"]
                    and uint(fields[8]) == row["site"]
                    and row["channels"][channel] > prior["channels"][channel],
                    "process/channel mismatch",
                )
                prior = row
                if det:
                    require(
                        list(map(uint, fields[9:]))
                        == [
                            sum(layer[8] for layer in row["layers"]),
                            0,
                            sum(layer[9] for layer in row["layers"]),
                        ],
                        "bad cleanup log",
                    )
    if manifest["write_xyz"]:
        require(manifest["sample_every"] == 1, "XYZ pilot requires stride 1")
        directions = process_directions(manifest["model"])
        samples = [rows[0], *native]
        offline = strict.frames(
            rep / "trajkmc.xyz",
            slab,
            [r["step"] for r in samples],
            manifest["temperature_K"],
            cleanup=manifest["detached_removal_every"],
            summary=summary,
        )
        attacks = {r["step"]: r for r in rows if r["kind"] == "before_bottom"}
        previous = None
        prior = rows[0]
        for (_, t, state), row in zip(offline, samples, strict=True):
            require(
                t == float(f"{row['time_s']:.9e}")
                and strict.topology(slab, state) == [layer[:6] for layer in row["layers"]],
                "XYZ disagrees with observer",
            )
            if row["step"] in attacks:
                attack = attacks[row["step"]]
                site = attack["site"]
                bath = strict.connected(slab, state, slab.layers - 1, True)
                attached = strict.connected(slab, state, 0, False)
                require(
                    state[site] == CR
                    and attack["attached_before"] == (site in attached)
                    and attack["wet_before"]
                    == any(j in bath for j in strict.neighbors(slab, site)),
                    "bad pre-dissolution connectivity",
                )
            if previous is not None:
                proc = row["proc"]
                check_action(
                    slab, previous, state, prior, row, channels[proc], directions[proc], manifest
                )
            prior, previous = row, state


def outcome(rows: list[Record], slab: Slab) -> Record:
    target = next(r for r in rows if r["target_s"] == 2)
    through = [r for r in rows if r["time_s"] <= 2 and (r["target_s"] or 0) <= 2]
    native = [r for r in through if r["kind"] in ("zero", "native")]
    thr = (46 * slab.alloy + 99) // 100
    hit = None
    for prev, row in zip(native, native[1:]):
        if row["depth"] >= thr:
            hit = dict(
                strict.structure(row["layers"], slab.alloy),
                step=row["step"],
                depth=row["depth"],
                prev_depth=prev["depth"],
            )
            break
    legacy = strict.verdict(hit, thr, slab.area, slab.alloy)
    legacy["first_hit"] = hit
    legacy["samples_after_zero"] = len(native) - 1
    if len(native) == 1:
        legacy["strict"] = None

    def first(key: str) -> Record | None:
        return next(
            (
                {"step": r["step"], "time_s": r["time_s"], "kind": r["kind"]}
                for r in through
                if r[key]
            ),
            None,
        )

    bottom = next((r for r in through if r["kind"] == "bottom"), None)
    wet = next(
        (r for r in through if r["kind"] == "bottom" and r["attached_before"] and r["wet_before"]),
        None,
    )
    cr0 = slab.composition()["Cr"]
    eventual = rows[-1]["dissolved_cr"]
    step90 = next(
        (
            r["step"]
            for r in rows
            if r["kind"] == "native" and eventual and 10 * r["dissolved_cr"] >= 9 * eventual
        ),
        None,
    )
    first_hit = next((r for r in through if r["kind"] in ("hit", "cleanup_hit")), None)
    qualified = next(
        (
            r
            for r in through
            if r["depth"] >= thr
            and strict.verdict(
                dict(strict.structure(r["layers"], slab.alloy), depth=r["depth"], prev_depth=0),
                thr,
                slab.area,
                slab.alloy,
            )["strict"]
            == "PARTING_STRICT"
        ),
        None,
    )
    return dict(
        initial_alloy=slab.composition(),
        dissolved_cr=target["dissolved_cr"],
        chemical_loss=target["dissolved_cr"] / cr0 if cr0 else None,
        bottom_dissolved_cr=target["layers"][2][7],
        first_bottom=None
        if not bottom
        else {k: bottom[k] for k in ("step", "time_s", "wet_before", "attached_before")},
        first_wet_attached_bottom_s=wet["time_s"] if wet else None,
        first_hit_s=first_hit["time_s"] if first_hit else None,
        first_qualified_observed_s=qualified["time_s"] if qualified else None,
        stop_metrics={"first_native_step_at_90pct_eventual_dissolution": step90},
        first_access_observed=first("bottom_access"),
        first_breakup_observed=first("breakup"),
        legacy=legacy,
        retained=strict.structure(target["layers"], slab.alloy),
        channels=target["channels"],
    )


def check_summaries(s: Record, a: Record, m: Record, slab: Slab, ini: Ini) -> None:
    """Schema 2 is a singleton replica, so means and nested totals are exact."""
    check_summary(s, slab, ini)
    model = m["model"]
    names = CHANNELS + (SWAPS if MODELS[model] == 326 else [])
    channels = s["observe"]["channel_counts"]
    require(
        list(channels) == names
        and all(map(count, channels.values()))
        and sum(channels.values()) == s["n_steps"]
        and channels["dissolution_cr"] == s["n_dissolution"],
        "wrong summary channels",
    )
    require(number(s["mean_msd_A2"]), "bad MSD")
    shared = dict(
        parting_schema=2,
        base_seed=m["base_seed"],
        n_procs=MODELS[model],
        build_hash=m["commit"],
        rebuild_mode="incremental_replay_order",
        temperature_K=float(f"{m['temperature_K']:.3f}"),
    )
    replica = dict(
        rank=0,
        run_rc=0,
        n_steps=s["n_steps"],
        total_time_s=float(s["total_time_s"]),
        mean_msd_A2=float(s["mean_msd_A2"]),
        n_dissolution=s["n_dissolution"],
    )
    expected = dict(
        **shared,
        **replica,
        n_sites=len(slab.positions),
        n_vac=s["n_vac"],
        observe=dict(
            event_counts=1,
            fixed_clock_count=0,
            fixed_clock_hz=0.0,
            fixed_clock_written=0,
            n_channels=len(names),
            channel_counts=channels,
            total_events=s["n_steps"],
        ),
    )
    aggregate = dict(
        **shared,
        n_replicas=1,
        n_success=1,
        n_failed=0,
        total_dissolution=s["n_dissolution"],
        replicas=[replica],
    )
    for k in ("n_steps", "total_time_s", "mean_msd_A2"):
        aggregate[k + "_mean"] = float(s[k])
        aggregate[k + "_std"] = 0.0
    if m["stop_rule"] != "max_time":
        expected["stop_rule"] = m["stop_rule"]
    if m["detached_removal_every"]:
        replica["n_detached_removed"] = aggregate["total_detached_removed"] = s[
            "n_detached_removed"
        ]
        expected["n_detached_removed"] = s["n_detached_removed"]
        for name in ("Ni", "Cr", "Fe"):
            key = "n_detached_removed_" + name
            expected[key] = s[key]
    require(matches(s, expected), "wrong replica summary schema or values")
    require(matches(a, aggregate), "wrong aggregate summary schema or values")


def validate(root: Path, plan: Record, r: Record, slab: Slab, ini: Ini) -> Record:
    run = root / r["tag"]
    rep = run / "replica_0000"
    require(
        rep.is_dir() and not rep.is_symlink() and list(run.glob("replica_*")) == [rep],
        "expected one replica",
    )
    m = read(rep / "manifest.json")
    model = r["model"]
    settings, phys = ini["run"], ini["physics"]
    cleanup = phys.get("detached_removal_every", 0)
    budget = phys["max_dissolution_events"]
    capacity = len(slab.positions)
    if not cleanup:
        capacity = min(capacity, slab.species.count(VAC) + max(4, budget))
    prefactor = phys.get("dissolution_prefactor_Hz", 0.0)
    expected = dict(
        schema=2,
        model=model,
        commit=plan["commit"],
        rank=0,
        run_rc=0,
        parting=1,
        incremental=1,
        replay=1,
        oracle=0,
        base=r["base"],
        rng="xoshiro256++",
        base_seed=r["base_seed"],
        slab_seed=r["seed"],
        targets_s=list(map(float, plan["targets_s"])),
        alloy=slab.composition(),
        shape=[slab.header["nx"], slab.header["ny"], slab.layers],
        n_alloy=slab.alloy,
        binary_sha256=plan["builds"][model]["binary_sha256"],
        input_sha256=r["input_sha256"],
        slab_sha256=r["slab_sha256"],
        write_log=settings.get("write_log", 1),
        write_xyz=settings.get("write_xyz", 1),
        sample_every=settings["sample_every"],
        max_steps=settings["max_steps"],
        max_time_s=settings["max_time_s"],
        temperature_K=phys["temperature_K"],
        phi_eV=phys["overpotential_phi_eV"],
        detached_removal_every=cleanup,
        max_dissolution_events=budget,
        vacancy_capacity=capacity,
        dissolution_prefactor_Hz=prefactor,
        # All four pinned generated tables use 10 kHz for every Cr loss.
        effective_prefactor_Hz=prefactor or 1.0e4,
        stop_rule=settings.get("stop_rule", "max_time"),
    )
    require(set(m) == set(expected) | {"files"}, "wrong manifest schema")
    for key, v in expected.items():
        require(matches(m[key], v), f"wrong {key}")
    files = {"parting.jsonl", "event_counts.csv", "summary.json"}
    if m["write_log"]:
        files.add("pykmc.out")
    if m["write_xyz"]:
        files.add("trajkmc.xyz")
    require(
        set(m["files"]) == files and {p.name for p in rep.iterdir()} == files | {"manifest.json"},
        "missing/extra files",
    )
    for name in files:
        f = rep / name
        require(
            f.is_file()
            and not f.is_symlink()
            and f.stat().st_nlink == 1
            and matches(m["files"][name], dict(bytes=f.stat().st_size, sha256=sha(f))),
            f"stale or linked {name}",
        )
    s = read(rep / "summary.json")
    a = read(run / "aggregate_summary.json")
    check_summaries(s, a, m, slab, ini)
    rows, native = observations(rep, slab, m, s)
    stop = rows[-1]
    require(
        m["max_time_s"] <= stop["time_s"]
        and (m["stop_rule"] == "max_time" or s["n_steps"] % m["sample_every"] == 0),
        "incomplete run",
    )
    for row in rows:
        if row["step"] < stop["step"] and (
            m["stop_rule"] == "max_time" or row["step"] % m["sample_every"] == 0
        ):
            require(row["time_s"] < m["max_time_s"], "continued beyond stopping rule")
    check_streams(rep, slab, m, s, rows, native)
    return outcome(rows, slab)


def receipt(run: Path, plan_hash: str) -> Record:
    return dict(
        plan_sha256=plan_hash,
        tag=run.name,
        exit_code=0,
        manifest_sha256=sha(run / "replica_0000/manifest.json"),
        aggregate_sha256=sha(run / "aggregate_summary.json"),
    )


def execute(plan_path: Path, tag: str | None = None) -> dict[str, Record]:
    plan = read(plan_path)
    plan_hash = sha(plan_path)
    root = plan_path.resolve().parent
    runs = plan_runs(plan)
    if not tag:
        observed = {p.parent.name for p in root.glob("*/receipt.json")}
        require(observed == set(runs), "missing or unexpected run receipts")
    results = {}
    for key in [tag] if tag else runs:
        r = runs[key]
        run = root / key
        binary, slab, ini = preflight(root, plan, r)
        done = run / "receipt.json"
        if tag:
            require(
                {p.name for p in run.iterdir()} == {"input.ini", "slab.kmcinit", "builder.json"},
                "run directory is not fresh",
            )
            # Exclusive creation also keeps a failed subprocess from being retried in place.
            with (run / "started.json").open("x") as fp:
                json.dump(dict(plan_sha256=plan_hash, tag=key), fp)
            launch(binary, run)
        allowed = {
            "input.ini",
            "slab.kmcinit",
            "builder.json",
            "started.json",
            "replica_0000",
            "aggregate_summary.json",
        }
        if not tag:
            allowed.add("receipt.json")
        require({p.name for p in run.iterdir()} == allowed, "unexpected or missing run files")
        started = run / "started.json"
        require(
            read(started) == dict(plan_sha256=plan_hash, tag=key)
            and started.stat().st_mtime_ns >= plan_path.stat().st_mtime_ns,
            "stale start marker",
        )
        for path in [run / "aggregate_summary.json", *(run / "replica_0000").iterdir()]:
            require(path.stat().st_mtime_ns >= started.stat().st_mtime_ns, "stale output")
        expected = receipt(run, plan_hash)
        if not tag:
            require(matches(read(done), expected), "bad receipt")
        result = validate(root, plan, r, slab, ini)
        if tag:
            tmp = run / "receipt.tmp"
            with tmp.open("x") as fp:
                json.dump(expected, fp)
            tmp.rename(done)
        results[key] = {**r, **result}
    return results


def aggregate(results: dict[str, Record]) -> list[Record]:
    """Keep endpoints separate. A missing native observation has its own denominator."""
    groups: dict[tuple[str, int, str], list[Record]] = {}
    for run in results.values():
        key = run["model"], run["cr_pct"], run["base"]
        groups.setdefault(key, []).append(run)
    return [
        dict(
            model=model,
            cr_pct=pct,
            base=base,
            seeds=sorted(r["seed"] for r in group),
            n=len(group),
            bottom=sum(r["bottom_dissolved_cr"] > 0 for r in group),
            wet_attached_bottom=sum(r["first_wet_attached_bottom_s"] is not None for r in group),
            mean_chemical_loss=sum(r["chemical_loss"] for r in group) / len(group),
            n_legacy=sum(r["legacy"]["strict"] is not None for r in group),
            strict_resolved=sum(
                r["legacy"]["strict"] == "PARTING_STRICT" and r["legacy"]["resolved"] for r in group
            ),
            mean_attached_ni=sum(r["retained"]["attached_ni"] for r in group) / len(group),
        )
        for (model, pct, base), group in sorted(groups.items())
    ]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument(
        "--run", metavar="TAG", help="launch just this run in its fresh input directory"
    )
    args = parser.parse_args()
    accepted = execute(args.plan, args.run)
    output: Record = {"runs": accepted}
    if not args.run:
        output["groups"] = aggregate(accepted)
    print(json.dumps(output, indent=2, allow_nan=False))
