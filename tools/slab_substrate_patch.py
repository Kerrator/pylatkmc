"""Validate a builder FCC(100) NiCr slab and write a new Ni-backed copy."""

from __future__ import annotations

import argparse
import io
import json
import math
import struct
from dataclasses import dataclass
from pathlib import Path

if __package__:
    from .kmcfmt import INITCONFIG_MAGIC, read_header
else:
    from kmcfmt import INITCONFIG_MAGIC, read_header

VAC, NI, CR = 0, 1, 3


def require(ok, message):
    if not ok:
        raise ValueError(message)


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


@dataclass
class Slab:
    header: dict
    raw: bytes
    offset: int
    positions: list[tuple[float, float, float]]

    @property
    def species(self):
        return self.raw[self.offset : self.offset + len(self.positions)]

    @property
    def area(self):
        return self.header["nx"] * self.header["ny"]

    @property
    def alloy(self):
        return self.header["n_atom_layers"] - 2

    @property
    def layers(self):
        return self.header["n_layers"]

    @classmethod
    def read(cls, path: Path, *, backed=True):
        raw = path.read_bytes()
        stream = io.BytesIO(raw)
        h = read_header(stream, INITCONFIG_MAGIC)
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
        for site, pos in enumerate(positions):
            z, xy = divmod(site, nx * ny)
            x, y = divmod(xy, ny)
            shift = (z % 2) * nn / 2
            expected = (f32(x * nn + shift), f32(y * nn + shift), f32(z * dz))
            require(pos == expected and raw[layer + site] == z, f"bad FCC site/parity {site + 1}")
            sp = raw[offset + site]
            require(
                sp in (NI, CR) if z < full else sp == VAC, f"bad initial species/mask {site + 1}"
            )
            if backed and z < 2:
                require(sp == NI, "expected two pure Ni base layers")
        return cls(h, raw, offset, positions)

    def composition(self):
        alloy = self.species[2 * self.area : (self.alloy + 2) * self.area]
        return {"Ni": alloy.count(NI), "Cr": alloy.count(CR)}


def patch(source, dest):
    slab = Slab.read(source, backed=False)
    i, n = slab.offset, 2 * slab.area
    with dest.open("xb") as fp:
        fp.write(slab.raw[:i] + bytes([NI]) * n + slab.raw[i + n :])
    counts = slab.composition()
    return {
        "patched": slab.species[:n].count(CR),
        "alloy": counts,
        "Cr_at_pct": 100 * counts["Cr"] / sum(counts.values()),
        "seed": slab.header["seed"],
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    print(json.dumps(patch(args.source, args.dest)))
