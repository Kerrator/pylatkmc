"""Validate a builder FCC(100) slab of Ni, Fe and Cr and write a new Ni-backed copy.

``Slab.read`` accepts only Ni and Cr unless told otherwise, because the parting tools that
share it are NiCr-only.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import math
import struct
from dataclasses import dataclass
from functools import cached_property
from pathlib import Path
from typing import TYPE_CHECKING, Any

if TYPE_CHECKING or __package__:
    from .kmcfmt import INITCONFIG_MAGIC, read_header, write_header
else:
    from kmcfmt import INITCONFIG_MAGIC, read_header, write_header

VAC, NI, FE, CR = 0, 1, 2, 3


def require(ok: object, message: str) -> None:
    if not ok:
        raise ValueError(message)


def f32(x: float) -> float:
    return float(struct.unpack("<f", struct.pack("<f", x))[0])


def canonical_header(stream: io.BytesIO) -> dict[str, Any]:
    """Exact builder encoding also excludes duplicate keys and excess padding."""
    h = read_header(stream, INITCONFIG_MAGIC)
    encoded = io.BytesIO()
    write_header(encoded, INITCONFIG_MAGIC, h)
    require(stream.getvalue()[: stream.tell()] == encoded.getvalue(), "noncanonical slab header")
    integers = {
        "version",
        "n_sites",
        "n_layers",
        "n_atom_layers",
        "n_adatom_layers",
        "nx",
        "ny",
        "nz",
        "n_elements",
        "n_vacancies",
        "seed",
        "nn1_count",
        "nn2_count",
    }
    decimals = {"nn_dist", "vacuum_layers", "vacuum_A"}
    require(
        set(h)
        == integers
        | decimals
        | {"cell", "element_names", "lattice", "orientation", "primary_element"}
        and all(type(h[k]) is int and h[k] >= 0 for k in integers)
        and all(type(h[k]) is float and math.isfinite(h[k]) for k in decimals)
        and isinstance(h["cell"], list)
        and len(h["cell"]) == 3
        and all(type(v) is float and math.isfinite(v) for v in h["cell"])
        and h["n_elements"] == 4
        and h["n_vacancies"] == 0
        and h["primary_element"] == "Ni"
        and h["nz"] == h["n_atom_layers"]
        and h["vacuum_A"] == 0
        and h["nn_dist"] == 3.524 / math.sqrt(2),
        "invalid builder header fields",
    )
    return h


@dataclass
class Slab:
    header: dict[str, Any]
    raw: bytes
    offset: int
    positions: list[tuple[float, float, float]]

    @property
    def species(self) -> bytes:
        return self.raw[self.offset : self.offset + len(self.positions)]

    @property
    def area(self) -> int:
        return int(self.header["nx"] * self.header["ny"])

    @property
    def alloy(self) -> int:
        return int(self.header["n_atom_layers"] - 2)

    @property
    def layers(self) -> int:
        return int(self.header["n_layers"])

    @classmethod
    def read(cls, path: Path, *, backed: bool = True, alloy: tuple[int, ...] = (NI, CR)) -> Slab:
        raw = path.read_bytes()
        stream = io.BytesIO(raw)
        h = canonical_header(stream)
        require(h["version"] == 1 and stream.read(4) == b"\1\0\0\0", "bad slab version")
        require(h["lattice"] == "fcc" and h["orientation"] == "100", "expected FCC(100)")
        require(h["element_names"] == ["X", "Ni", "Fe", "Cr"], "bad species map")
        nx, ny, nz = h["nx"], h["ny"], h["n_layers"]
        n, full = h["n_sites"], h["n_atom_layers"]
        require(
            nx >= 3 and ny >= 3 and 2 < full < nz <= 128 and n == nx * ny * nz,
            "bad slab dimensions",
        )
        require(h["n_adatom_layers"] == nz - full and h["vacuum_layers"] == 0, "bad headroom")
        nn = h["nn_dist"]
        dz = nn / math.sqrt(2)
        require(nn > 0 and h["cell"] == list(map(f32, (nx * nn, ny * nn, nz * dz))), "bad cell")
        edges = h["nn1_count"] + h["nn2_count"]
        start = stream.tell()
        layer = start + 12 * n + 4 * (2 * (n + 1) + edges)
        offset = layer + 2 * n
        require(edges > 0 and len(raw) == offset + n + edges, "bad slab length")
        positions = list(struct.iter_unpack("<fff", raw[start : start + 12 * n]))
        for site in range(n):
            z, xy = divmod(site, nx * ny)
            x, y = divmod(xy, ny)
            shift = (z % 2) * nn / 2
            expected = (f32(x * nn + shift), f32(y * nn + shift), f32(z * dz))
            require(
                raw[start + 12 * site : start + 12 * (site + 1)] == struct.pack("<fff", *expected)
                and raw[layer + site] == z,
                f"bad FCC site/parity {site + 1}",
            )
            expected_class = 0 if z == full - 1 else 1 if z == full - 2 else 2
            require(raw[layer + n + site] == expected_class, "wrong site class")
            sp = raw[offset + site]
            require(sp in alloy if z < full else sp == VAC, f"bad initial species/mask {site + 1}")
            if backed and z < 2:
                require(sp == NI, "expected two pure Ni base layers")
        slab = cls(h, raw, offset, positions)
        slab.check_graph(start + 12 * n)
        return slab

    def shell(self, site: int, second: bool) -> tuple[int, ...]:
        """Regenerate periodic FCC(100) shells independently of the input CSR."""
        nx, ny = int(self.header["nx"]), int(self.header["ny"])
        z, xy = divmod(site, self.area)
        x, y = divmod(xy, ny)
        plane = (
            ((1, 1), (1, -1), (-1, 1), (-1, -1)) if second else ((0, 1), (0, -1), (1, 0), (-1, 0))
        )
        sites = [z * self.area + (x + dx) % nx * ny + (y + dy) % ny for dx, dy in plane]
        gap = 2 if second else 1
        shifts = (0,) if second else (0, 2 * (z % 2) - 1)
        for other in (z - gap, z + gap):
            if 0 <= other < self.layers:
                sites.extend(
                    other * self.area + (x + dx) % nx * ny + (y + dy) % ny
                    for dx in shifts
                    for dy in shifts
                )
        return tuple(sorted(sites))

    @cached_property
    def adjacency(self) -> list[tuple[int, ...]]:
        return [self.shell(i, False) for i in range(len(self.positions))]

    def check_graph(self, start: int) -> None:
        n = len(self.positions)
        direction = self.offset + n
        for second, key in ((False, "nn1_count"), (True, "nn2_count")):
            m = self.header[key]
            offsets = struct.unpack_from(f"<{n + 1}i", self.raw, start)
            start += 4 * (n + 1)
            indices = struct.unpack_from(f"<{m}i", self.raw, start)
            start += 4 * m
            require(
                offsets[0] == 0
                and offsets[n] == m
                and all(a <= b for a, b in zip(offsets, offsets[1:]))
                and all(0 <= i < n for i in indices),
                "bad CSR range",
            )
            for i in range(n):
                a, b = offsets[i : i + 2]
                expected = self.shell(i, True) if second else self.adjacency[i]
                require(indices[a:b] == expected, f"noncanonical {key} graph at {i}")
                z = i // self.area
                codes = bytes(int(second) + 2 * (j // self.area != z) for j in expected)
                require(self.raw[direction + a : direction + b] == codes, "wrong direction family")
            direction += m

    def composition(self) -> dict[str, int]:
        alloy = self.species[2 * self.area : (self.alloy + 2) * self.area]
        counts = {"Ni": alloy.count(NI), "Cr": alloy.count(CR)}
        if FE in alloy:
            counts["Fe"] = alloy.count(FE)
        return counts


def builder_record(slab: Slab, cr_pct: int, *, raw: bool = False) -> dict[str, Any]:
    """Replay build_initial_config's Ni-then-Cr draw, including the overwritten base."""
    import numpy as np

    h = slab.header
    require(type(cr_pct) is int and 0 < cr_pct < 100, "invalid nominal Cr percentage")
    shape = {k: h[k] for k in ("nx", "ny", "nz", "n_adatom_layers")}
    require(
        all(type(v) is int for v in shape.values())
        and h["nz"] == h["n_atom_layers"]
        and h["primary_element"] == "Ni"
        and h["n_vacancies"] == 0
        and type(h["seed"]) is int
        and h["seed"] >= 0,
        "invalid builder inputs",
    )
    rng = np.random.default_rng(h["seed"])
    draw = rng.choice(
        np.array([NI, CR], dtype=np.uint8),
        size=len(slab.species),
        p=[(100 - cr_pct) / 100, cr_pct / 100],
    )
    draw[h["nz"] * slab.area :] = VAC
    i, n = slab.offset, 2 * slab.area
    original = slab.raw[:i] + draw.tobytes() + slab.raw[i + len(draw) :]
    patched = original[:i] + bytes([NI]) * n + original[i + n :]
    require(slab.raw == (original if raw else patched), "slab differs from seeded builder draw")
    return dict(
        schema=1,
        composition=f"Ni{100 - cr_pct}_Cr{cr_pct}",
        seed=h["seed"],
        shape=shape,
        raw_sha256=hashlib.sha256(original).hexdigest(),
        slab_sha256=hashlib.sha256(patched).hexdigest(),
    )


def patch(
    source: Path, dest: Path, *, cr_pct: int | None = None, record: Path | None = None
) -> dict[str, Any]:
    slab = Slab.read(source, backed=False, alloy=(NI, FE, CR))
    if record is None and cr_pct is not None:
        raise ValueError("supply --cr-pct and --record together")
    if record is not None:
        if cr_pct is None:
            raise ValueError("missing nominal percentage")
        metadata = builder_record(slab, cr_pct, raw=True)
        require(not record.exists() and record != dest, "builder record already exists")
    i, n = slab.offset, 2 * slab.area
    with dest.open("xb") as fp:
        fp.write(slab.raw[:i] + bytes([NI]) * n + slab.raw[i + n :])
    if record is not None:
        with record.open("x") as fp:
            json.dump(metadata, fp, sort_keys=True)
    counts = slab.composition()
    percent = {name: 100 * count / sum(counts.values()) for name, count in counts.items()}
    return {
        "patched": n - slab.species[:n].count(NI),
        "alloy": counts,
        "at_pct": percent,
        "Cr_at_pct": percent["Cr"],
        "seed": slab.header["seed"],
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--cr-pct", type=int)
    parser.add_argument("--record", type=Path)
    args = parser.parse_args()
    print(json.dumps(patch(args.source, args.dest, cr_pct=args.cr_pct, record=args.record)))
