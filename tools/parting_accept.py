"""Run one predeclared NiCr pilot or validate the complete batch. See docs/PARTING.md."""

from __future__ import annotations

import argparse
import configparser
import csv
import hashlib
import itertools
import json
import math
import re
import subprocess
import sys
from pathlib import Path

if __package__:
    from . import strict_parting as strict
    from .slab_substrate_patch import CR, NI, Slab, require
else:
    import strict_parting as strict
    from slab_substrate_patch import CR, NI, Slab, require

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
    "recross",
    "before_crossing",
    "before_bottom",
    "bottom",
    "stop",
}


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for data in iter(lambda: fp.read(1 << 20), b""):
            h.update(data)
    return h.hexdigest()


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate key {key}")
        result[key] = value
    return result


def decode(text):
    result = json.loads(text, object_pairs_hook=unique)
    json.dumps(result, allow_nan=False)
    return result


def read(path):
    require(path.is_file() and not path.is_symlink(), f"missing or linked file {path}")
    return decode(path.read_text())


def number(value):
    return type(value) in (int, float) and math.isfinite(value) and value >= 0


def count(value):
    return type(value) is int and value >= 0


def balance(initial, remaining, dissolved, removed, escaped, returned):
    require(
        all(map(count, (initial, remaining, dissolved, removed, escaped, returned))),
        "invalid ledger",
    )
    require(initial + returned == remaining + dissolved + removed + escaped, "species imbalance")


def plan_runs(plan):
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
    runs, pairs = {}, {}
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
        pair = (r["slab_sha256"], r["base_seed"])
        require(pairs.setdefault((r["cr_pct"], r["seed"]), pair) == pair, "unmatched slab/kinetics")
        runs[tag] = r
    require(not expected, f"missing declared runs {expected}")
    return runs


def preflight(root, plan, r):
    run = root / r["tag"]
    require(run.is_dir() and not run.is_symlink(), "bad run directory")
    model = r["model"]
    build = plan["builds"][model]
    binary = (root / build["binary"]).resolve()
    inputs = {
        "binary_sha256": binary,
        "slab_sha256": run / "slab.kmcinit",
        "input_sha256": run / "input.ini",
    }
    for k, path in inputs.items():
        require(
            not path.is_symlink() and sha(path) == (build if k == "binary_sha256" else r)[k],
            f"wrong {k} pin",
        )
    bm = unique(
        line.split(": ", 1)
        for line in (binary.parent / "BUILD-MANIFEST.txt").read_text().splitlines()
        if ": " in line
    )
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
    ini = configparser.ConfigParser(inline_comment_prefixes=("#", ";"), interpolation=None)
    ini.optionxform = str
    with (run / "input.ini").open() as fp:
        ini.read_file(fp)
    require(
        ini["paths"]["output_root"] == "." and ini["paths"]["initconfig_path"] == "slab.kmcinit",
        "wrong paths",
    )
    require(
        ini["observe"]["parting"] == "1"
        and slab.header["seed"] == r["seed"]
        and ini.getint("run", "base_seed") == r["base_seed"],
        "wrong observer/seeds",
    )
    targets = [float(t) for t in ini.get("observe", "targets_s", fallback="2").split(",")]
    require(
        targets == plan["targets_s"] and ini.getint("run", "sample_every") > 0,
        "wrong targets/stride",
    )
    require(
        ini.getint("physics", "frozen_base", fallback=0) == int(r["base"] == "frozen"), "wrong base"
    )
    require(
        ini.getint("physics", "max_dissolution_events") > slab.composition()["Cr"],
        "insufficient dissolution budget",
    )
    require(slab.composition()["Cr"] > 0, "undefined chemical loss")
    require(
        ini.getint("run", "max_steps") > 0 and ini.getfloat("run", "max_time_s") >= 0,
        "bad stopping limits",
    )
    return binary, slab, ini


def check_layers(row, slab, initial, frozen):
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


def observations(rep, slab, manifest, summary):
    names = CHANNELS + (SWAPS if summary["n_procs"] == 326 else [])
    initial = [layer + [0] * 6 for layer in strict.topology(slab, slab.species)]
    rows = []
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
        [row["step"] for row in native] == list(range(stride, stop["step"] + 1, stride)),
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
            and a["site"] // slab.area == 2
            and not qualified
            and a["layers"][2][7] == i
            and b["layers"][2][7] == i + 1
            and all(a[k] == b[k] and a[k] in (0, 1) for k in ("wet_before", "attached_before")),
            "bad bottom event",
        )
        qualified = bool(b["attached_before"] and b["wet_before"])
    require(qualified or len(bottom) == stop["layers"][2][7], "missing unqualified attack")
    if "n_detached_removed" not in summary:
        pre = [r for r in rows if r["kind"] == "before_crossing"]
        post = [r for r in rows if r["kind"] in ("hit", "recross")]
        for a, b in zip(pre, post, strict=True):
            require(
                a["step"] + 1 == b["step"]
                and a["next_s"] == b["time_s"]
                and (a["proc"], a["site"]) == (b["proc"], b["site"]),
                "bad crossing pair",
            )
    above = False
    for row in rows:
        if row["kind"] in ("hit", "recross"):
            require(above != (row["kind"] == "hit"), "duplicate threshold transition")
            above = not above
        require(above == (row["depth"] >= threshold), "missing threshold transition")
    return rows, native


def process_channels(model, names):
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


def check_streams(rep, slab, manifest, summary, rows, native):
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
                and float(line[1]) == row["time_s"] == float(line[3])
                and int(line[2]) == row["step"]
                and list(map(int, line[4:])) == list(row["channels"].values()),
                "wrong counter row",
            )
    if manifest["write_log"]:
        channels = process_channels(manifest["model"], names)
        prior = rows[0]
        with (rep / "pykmc.out").open() as fp:
            det = DET if "n_detached_removed" in summary else []
            require(fp.readline().split() == ["#", *LOG, *det], "bad log header")
            for line, row in zip(fp, native, strict=True):
                fields = line.split()
                require(
                    len(fields) == len(LOG) + len(det)
                    and int(fields[0]) == row["step"]
                    and float(fields[1]) == float(f"{row['time_s']:.9e}")
                    and int(fields[3]) == sum(layer[2] for layer in row["layers"])
                    and all(math.isfinite(float(v)) for v in fields)
                    and float(fields[2]) >= 0
                    and 0 < float(fields[5]) <= float(fields[4])
                    and 0 <= int(fields[7]) < summary["n_procs"]
                    and 0 <= int(fields[8]) < summary["n_sites"],
                    "bad log row",
                )
                channel = channels[int(fields[7])]
                require(
                    int(fields[7]) == row["proc"]
                    and int(fields[8]) == row["site"]
                    and row["channels"][channel] > prior["channels"][channel],
                    "process/channel mismatch",
                )
                prior = row
                if det:
                    require(
                        list(map(int, fields[9:]))
                        == [
                            sum(layer[8] for layer in row["layers"]),
                            0,
                            sum(layer[9] for layer in row["layers"]),
                        ],
                        "bad cleanup log",
                    )
    if manifest["write_xyz"]:
        samples = [rows[0], *native]
        offline = strict.frames(
            rep / "trajkmc.xyz", slab, [r["step"] for r in samples], manifest["temperature_K"]
        )
        attacks = {r["step"]: r for r in rows if r["kind"] == "before_bottom"}
        previous = None
        dissolved = [0] * slab.layers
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
            if (
                previous is not None
                and manifest["sample_every"] == 1
                and "n_detached_removed" not in summary
            ):
                change = previous.count(CR) - state.count(CR)
                require(
                    change in (0, 1) and previous.count(NI) == state.count(NI),
                    "bad XYZ mass change",
                )
                if change:
                    site = next(
                        i for i, (a, b) in enumerate(zip(previous, state, strict=True)) if a != b
                    )
                    dissolved[site // slab.area] += 1
                require(dissolved == [layer[7] for layer in row["layers"]], "bad dissolution layer")
            previous = state


def outcome(rows, slab):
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

    def first(key):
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
    first_hit = next((r for r in through if r["kind"] == "hit"), None)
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


def validate(root, plan, r, slab, ini):
    run = root / r["tag"]
    rep = run / "replica_0000"
    require(
        rep.is_dir() and not rep.is_symlink() and list(run.glob("replica_*")) == [rep],
        "expected one replica",
    )
    m = read(rep / "manifest.json")
    model = r["model"]
    expected = dict(
        schema=1,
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
        targets_s=plan["targets_s"],
        alloy=slab.composition(),
        shape=[slab.header["nx"], slab.header["ny"], slab.layers],
        n_alloy=slab.alloy,
        binary_sha256=plan["builds"][model]["binary_sha256"],
        input_sha256=r["input_sha256"],
        slab_sha256=r["slab_sha256"],
        write_log=ini.getint("run", "write_log", fallback=1),
        write_xyz=ini.getint("run", "write_xyz", fallback=1),
        sample_every=ini.getint("run", "sample_every"),
        max_steps=ini.getint("run", "max_steps"),
        max_time_s=ini.getfloat("run", "max_time_s"),
        temperature_K=ini.getfloat("physics", "temperature_K"),
        phi_eV=ini.getfloat("physics", "overpotential_phi_eV"),
    )
    for key, v in expected.items():
        require(
            m[key] == v and (type(v) is not int or type(m[key]) is int),
            f"wrong {key}",
        )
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
            and m["files"][name] == dict(bytes=f.stat().st_size, sha256=sha(f)),
            f"stale or linked {name}",
        )
    s = read(rep / "summary.json")
    a = read(run / "aggregate_summary.json")
    for obj in (s, a):
        require(
            obj["base_seed"] == m["base_seed"]
            and obj["n_procs"] == MODELS[model]
            and obj["build_hash"] == plan["commit"]
            and obj["rebuild_mode"] == "incremental_replay_order"
            and obj["temperature_K"] == m["temperature_K"],
            "bad summary pin",
        )
    require(
        s["rank"] == s["run_rc"] == a["n_failed"] == 0
        and a["n_replicas"] == a["n_success"] == len(a["replicas"]) == 1
        and s["n_sites"] == len(slab.positions)
        and s["n_dissolution"] == a["total_dissolution"]
        and all(
            s[k] == a["replicas"][0][k]
            for k in ("rank", "run_rc", "n_steps", "total_time_s", "n_dissolution")
        ),
        "inconsistent summary",
    )
    rows, native = observations(rep, slab, m, s)
    stop = rows[-1]
    require(
        0 < s["n_steps"] <= m["max_steps"]
        and (s["n_steps"] == m["max_steps"] or 0 < m["max_time_s"] <= stop["time_s"])
        and (not m["max_time_s"] or m["max_time_s"] <= stop["time_s"]),
        "incomplete run",
    )
    check_streams(rep, slab, m, s, rows, native)
    return outcome(rows, slab)


def receipt(run, plan_hash):
    return dict(
        plan_sha256=plan_hash,
        tag=run.name,
        exit_code=0,
        manifest_sha256=sha(run / "replica_0000/manifest.json"),
        aggregate_sha256=sha(run / "aggregate_summary.json"),
    )


def execute(plan_path, tag=None):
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
                {p.name for p in run.iterdir()} == {"input.ini", "slab.kmcinit"},
                "run directory is not fresh",
            )
            # Exclusive creation also keeps a failed subprocess from being retried in place.
            with (run / "started.json").open("x") as fp:
                json.dump(dict(plan_sha256=plan_hash, tag=key), fp)
            subprocess.run([binary, "input.ini"], cwd=run, check=True, stdout=sys.stderr)
        allowed = {
            "input.ini",
            "slab.kmcinit",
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
            require(read(done) == expected, "bad receipt")
        result = validate(root, plan, r, slab, ini)
        if tag:
            tmp = run / "receipt.tmp"
            with tmp.open("x") as fp:
                json.dump(expected, fp)
            tmp.rename(done)
        results[key] = {**r, **result}
    return results


def aggregate(results):
    """Keep endpoints separate. A missing native observation has its own denominator."""
    groups = {}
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
    output = {"runs": accepted}
    if not args.run:
        output["groups"] = aggregate(accepted)
    print(json.dumps(output, indent=2, allow_nan=False))
