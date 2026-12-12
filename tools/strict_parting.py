"""Score complete native NiCr XYZ streams on the slab's exact site grid."""

from __future__ import annotations

import argparse
import json
import math
import re
from collections.abc import Iterator, Sequence
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING or __package__:
    from .parting_protocol import Record, check_summary, parse_ini, read, real
    from .slab_substrate_patch import CR, NI, VAC, Slab, require
else:
    from parting_protocol import check_summary, parse_ini, read, real
    from slab_substrate_patch import CR, NI, VAC, Slab, require

SPECIES = {"Ni": NI, "Cr": CR, "X": VAC, "Vacant": VAC}
HEADER = re.compile(
    r'Lattice="([^"]+)" Properties=species:S:1:pos:R:3:id:I:1 '
    r"time=(\S+) step=(\d+) Temperature=(\S+)\n"
)


def frames(
    path: Path,
    slab: Slab,
    steps: Sequence[int],
    temperature: float,
    *,
    cleanup: int = 0,
    summary: Record | None = None,
) -> Iterator[tuple[int, float, bytearray]]:
    """IDs are one-based sites. Only graph edges cross the periodic seams."""
    n = len(slab.positions)
    x, y, z = slab.header["cell"]
    cell = f"{x:.6f} 0.0 0.0 0.0 {y:.6f} 0.0 0.0 0.0 {z:.6f}"
    coords = [[f"{v:.6f}" for v in xyz] for xyz in slab.positions]
    previous = -1.0
    last_step = 0
    inventory_before = [slab.species.count(s) for s in (NI, CR)]
    minimum_removed = [0, 0]
    with path.open() as fp:
        for frame, step in enumerate(steps):
            line = fp.readline()
            require(re.fullmatch(r"\d+\n", line), f"missing/invalid frame {frame}")
            count = int(line)
            require(0 <= count <= n, "bad row count")
            match = HEADER.fullmatch(fp.readline())
            if match is None:
                raise ValueError("bad XYZ header")
            require(
                match[1] == cell and match[4] == f"{temperature:.3f}",
                "bad XYZ header or cell",
            )
            t = real(match[2])
            require(
                int(match[3]) == step and math.isfinite(t) and t >= previous, "step/time mismatch"
            )
            require(frame or (step == 0 and t == 0), "missing zero")
            previous = t
            state = bytearray(n)
            seen = bytearray(n)
            for _ in range(count):
                row = fp.readline()
                fields = row.split()
                require(
                    row.endswith("\n") and len(fields) == 5 and fields[4].isdecimal(),
                    "invalid XYZ row",
                )
                site = int(fields[4]) - 1
                require(0 <= site < n and not seen[site], "invalid or duplicate site ID")
                require(fields[1:4] == coords[site], f"off-grid coordinates or wrong ID {site + 1}")
                require(fields[0] in SPECIES, "unknown species")
                sp = SPECIES[fields[0]]
                require(sp != VAC or count == n, "explicit vacancies require full site coverage")
                seen[site] = 1
                state[site] = sp
            require(frame or state == slab.species, "step zero differs from slab")
            current = [state.count(s) for s in (NI, CR)]
            if frame:
                gap = step - last_step
                require(gap > 0, "nonincreasing frame steps")
                ni, cr = (a - b for a, b in zip(inventory_before, current, strict=True))
                require(ni >= 0 and cr >= 0, "atom reappeared without a return channel")
                # At most one Cr dissolution per step. Only a scheduled
                # detached-removal pass can remove Ni or additional Cr.
                due = cleanup and step // cleanup > last_step // cleanup
                require(due or (not ni and cr <= gap), "impossible frame inventory loss")
                minimum_removed[0] += ni
                minimum_removed[1] += max(0, cr - gap)
                if summary is not None:
                    for name, lower in zip(("Ni", "Cr"), minimum_removed, strict=True):
                        require(
                            lower <= summary.get(f"n_detached_removed_{name}", 0),
                            "frame exceeds removal budget",
                        )
            inventory_before, last_step = current, step
            yield step, t, state
        require(not fp.read(1), "unexpected or duplicate frame")


def neighbors(slab: Slab, site: int) -> Iterator[int]:
    nx, ny = slab.header["nx"], slab.header["ny"]
    z, xy = divmod(site, slab.area)
    x, y = divmod(xy, ny)
    for dx, dy in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        yield z * slab.area + (x + dx) % nx * ny + (y + dy) % ny
    for other in (z - 1, z + 1):
        if 0 <= other < slab.layers:
            for dx in (0, 2 * (z % 2) - 1):
                for dy in (0, 2 * (z % 2) - 1):
                    yield other * slab.area + (x + dx) % nx * ny + (y + dy) % ny


def connected(slab: Slab, state: bytes | bytearray, plane: int, void: bool) -> set[int]:
    def allowed(s: int) -> bool:
        return (state[s] == VAC) == void

    queue = [i for i in range(plane * slab.area, (plane + 1) * slab.area) if allowed(i)]
    seen = set(queue)
    for s in queue:
        for j in neighbors(slab, s):
            if j not in seen and allowed(j):
                seen.add(j)
                queue.append(j)
    return seen


def inventory(slab: Slab, state: bytes | bytearray) -> list[int]:
    return [state[i : i + slab.area].count(CR) for i in range(0, len(state), slab.area)]


def depth(slab: Slab, initial: list[int], current: list[int]) -> int:
    result = 0
    for z in range(slab.alloy + 1, 1, -1):
        if not initial[z] or 4 * current[z] > 3 * initial[z]:
            break
        result += 1
    return result


def topology(slab: Slab, state: bytes | bytearray) -> list[list[int]]:
    """Independent integer all-site enumeration, including vacancies omitted by XYZ."""
    wet = connected(slab, state, slab.layers - 1, True)
    solid = connected(slab, state, 0, False)
    rows = [[0] * 6 for _ in range(slab.layers)]
    for i, sp in enumerate(state):
        row = rows[i // slab.area]
        row[{NI: 0, CR: 1, VAC: 2}[sp]] += 1
        row[3] += i in wet
        row[4] += i in solid and sp == NI
        row[5] += i in solid and sp == CR
    return rows


def structure(rows: list[list[int]], alloy: int) -> Record:
    wet_min = next((i for i, r in enumerate(rows) if r[3]), len(rows))
    top = max((i for i, r in enumerate(rows) if r[4] + r[5]), default=0)
    return dict(
        pore_depth=max(0, alloy + 2 - wet_min),
        floating_ni=sum(r[0] - r[4] for r in rows[2:]),
        ni_above=sum(r[0] for r in rows[2:]),
        ceiling=sum(rows[-1][:2]),
        top_solid_z=top,
        cr_left=sum(r[1] for r in rows),
        base_ni=sum(r[0] for r in rows[:2]),
        attached_ni=sum(r[4] for r in rows[2:]),
        attached_cr=sum(r[5] for r in rows[2:]),
        open_attached_planes=sum(bool(r[3] and r[4] + r[5]) for r in rows[2 : alloy + 2]),
        bottom_access=wet_min <= 2,
        base_breach=wet_min < 2,
    )


def verdict(hit: Record | None, threshold: int, area: int, alloy: int) -> Record:
    if hit is None:
        return dict(strict="NO_PARTING", reasons=[], resolved=None)
    reasons = []
    if hit["pore_depth"] < threshold:
        reasons.append("PORE")
    if 10 * hit["floating_ni"] > hit["ni_above"]:
        reasons.append("FRAME")
    if 10 * hit["ceiling"] > area:
        reasons.append("LID")
    return dict(
        strict="PARTING_ARTEFACT" if reasons else "PARTING_STRICT",
        reasons=reasons,
        resolved=not (hit["prev_depth"] < 3 and hit["depth"] >= alloy),
    )


def last_change_fraction(series: list[tuple[int, int]]) -> float | None:
    """Fraction of run steps elapsed at the last successive depth change."""
    last = 0
    for (_, a), (step, b) in zip(series, series[1:]):
        if a != b:
            last = step
    return last / series[-1][0] if series[-1][0] else None


def score(
    path: Path,
    slab: Slab,
    steps: Sequence[int],
    temperature: float,
    rule: str = "legacy",
    *,
    cleanup: int = 0,
    summary: Record | None = None,
) -> Record:
    require(steps and steps[0] == 0 and steps[-1] > 0, "need step zero and a final frame")
    initial = inventory(slab, slab.species)
    threshold = (46 * slab.alloy + 99) // 100
    hit = first_full = None
    series: list[tuple[int, int]] = []
    for frame, (step, t, state) in enumerate(
        frames(path, slab, steps, temperature, cleanup=cleanup, summary=summary)
    ):
        d = depth(slab, initial, inventory(slab, state))
        if hit is None and d >= threshold:
            hit = dict(
                frame=frame,
                step=step,
                time_s=t,
                depth=d,
                prev_depth=series[-1][1],
                **structure(topology(slab, state), slab.alloy),
            )
        if first_full is None and d == slab.alloy:
            first_full = [frame, step]
        series.append((step, d))
    final = dict(
        frame=frame, step=step, time_s=t, depth=d, **structure(topology(slab, state), slab.alloy)
    )
    result = verdict(hit, threshold, slab.area, slab.alloy)
    morph = []
    if 10 * final["floating_ni"] > final["ni_above"]:
        morph.append("FRAGMENTED")
    if 10 * final["ceiling"] > slab.area:
        morph.append("LIDDED")
    if final["pore_depth"] < threshold <= d:
        morph.append("DENSIFIED")
    return dict(
        rule=rule,
        threshold_layers=threshold,
        threshold_frame=hit,
        final=final,
        first_full_depth_frame=first_full,
        last_front_change_frac_of_run=last_change_fraction(series),
        final_morphology=morph or (["POROUS"] if d >= threshold else ["CAPPED"]),
        passes=result["strict"] == "PARTING_STRICT" and (rule == "legacy" or result["resolved"]),
        **result,
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--slab", type=Path)
    parser.add_argument("--n-alloy", type=int)
    parser.add_argument("--rule", choices=["legacy", "legacy-resolved"], default="legacy")
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    ini = parse_ini(args.run / "input.ini", launching=False)
    rep = args.run / "replica_0000"
    slab = Slab.read(args.slab or args.run / ini["paths"]["initconfig_path"])
    require(args.n_alloy in (None, slab.alloy), "alloy mask mismatch")
    stride = ini["run"].get("sample_every", 1000)
    summary = read(rep / "summary.json")
    check_summary(summary, slab, ini)
    stop = summary["n_steps"]
    require(stride > 0 and stop % stride == 0, "incomplete coverage")
    result = score(
        rep / "trajkmc.xyz",
        slab,
        range(0, stop + 1, stride),
        ini["physics"].get("temperature_K", 500),
        args.rule,
        cleanup=ini["physics"].get("detached_removal_every", 0),
        summary=summary,
    )
    final = result["final"]
    require(final["time_s"] == summary["total_time_s"], "wrong terminal clock")
    for name, initial, remaining, dissolved in (
        ("Cr", slab.species.count(CR), final["cr_left"], summary["n_dissolution"]),
        ("Ni", slab.species.count(NI), final["ni_above"] + final["base_ni"], 0),
    ):
        lost = (
            dissolved
            + summary.get(f"n_detached_removed_{name}", 0)
            + summary.get(f"n_escaped_top_{name}", 0)
        )
        require(
            initial + summary.get(f"n_returned_{name}", 0) == remaining + lost,
            f"{name} balance failed",
        )
    output = json.dumps(result, indent=2, allow_nan=False)
    if args.json:
        with args.json.open("x") as f:
            print(output, file=f)
    print(output)


if __name__ == "__main__":
    main()
