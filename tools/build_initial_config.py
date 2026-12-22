"""build_initial_config.py — generate a .kmcinit for latkmc.

3D FCC(100) slab of nx × ny surface sites × nz layers (nz ≥ 3). Neighbours
are generated plane by plane with periodic x and y and open z.

Site layout:
  - Even layers (k=0, 2, ...): sites at (i, j, k*ls) * (nn_dist, nn_dist, 1)
  - Odd  layers (k=1, 3, ...): sites at ((i+0.5), (j+0.5), k*ls) * (nn_dist, nn_dist, 1)
  where ls = layer spacing = nn_dist / sqrt(2) = a/2 for FCC(100).

Site classification:
  - Top layer (k = nz-1) → SC_SURFACE
  - Second-from-top (k = nz-2) → SC_SUBSURFACE
  - Everything else → SC_BULK_LIKE

Direction-family labels for the periodic FCC displacements:
  - |dz| ≈ 0, |d_xy| ≈ nn_dist              → DF_110_INPLANE (1NN axial)
  - |dz| ≈ 0, |d_xy| ≈ sqrt(2)*nn_dist      → DF_100_INPLANE (2NN diag)
  - |dz| ≈ ls, any |d_xy|                   → DF_111_INTERLAYER (1NN across layers)
  - |dz| ≈ 2*ls, |d_xy| ≈ 0                 → DF_001_EXCHANGE (2NN axial z)
  - anything else                            → DF_UNRESOLVED
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path
from typing import TYPE_CHECKING

import numpy as np

if TYPE_CHECKING or __package__:
    from tools.kmcfmt import INITCONFIG_MAGIC, write_header
else:
    from kmcfmt import INITCONFIG_MAGIC, write_header

SPECIES_ID = {"Ni": 1, "Fe": 2, "Cr": 3}
A_LATTICE = {"Ni": 3.524, "Fe": 3.524, "Cr": 3.524}

SC_SURFACE = 0
SC_SUBSURFACE = 1
SC_BULK_LIKE = 2

DF_110_INPLANE = 0
DF_100_INPLANE = 1
DF_111_INTERLAYER = 2
DF_001_EXCHANGE = 3
DF_UNRESOLVED = 4


def build_fcc100_slab(
    nx: int,
    ny: int,
    nz: int,
    nn_dist: float,
    vacuum_layers: float = 0.0,
    n_adatom_layers: int = 0,
) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """Return (positions [N,3], layer_index [N], site_class [N], cell [3]).

    Requires nz >= 3 so there's a real top surface, subsurface, and at least
    one bulk-like layer.

    `n_adatom_layers`: number of additional FCC(100) layers to generate
    *above* the top atom-occupied layer. These layers contribute lattice
    SITES but the caller is expected to leave their initial_species as
    SP_VACANT. They give exchange-up events somewhere to land an
    adatom; without them the runtime's coord_table points stub-site for
    NC_NN1_UP_* and the forward exchange-up Action gets rejected by
    state_apply_actions validation. With n_adatom_layers >= 1 the top
    surface's NC_NN1_UP_* points to a real (initially vacant) lattice
    site.
    """
    if nz < 3:
        raise ValueError(f"nz must be >= 3 (got {nz}); latkmc is 3D-only")

    if vacuum_layers < 0:
        raise ValueError(f"vacuum_layers must be >= 0 (got {vacuum_layers})")
    if n_adatom_layers < 0:
        raise ValueError(f"n_adatom_layers must be >= 0 (got {n_adatom_layers})")

    ls = nn_dist / np.sqrt(2.0)  # layer spacing, a/2 for FCC(100)
    nz_total = nz + n_adatom_layers
    if nx < 1 or ny < 1 or nz_total > 128:
        raise ValueError("expected positive nx, ny and at most 128 layers (int8 layer index)")

    # Keep the original multiply then add in float64, rounding only on storage.
    planes = np.empty((nz_total, nx, ny, 3), dtype=np.float32)
    x = np.arange(nx, dtype=np.float64) * nn_dist
    y = np.arange(ny, dtype=np.float64) * nn_dist
    for k in range(nz_total):
        shift = 0.5 * nn_dist if k % 2 else 0.0
        planes[k, :, :, 0] = x[:, None] + shift
        planes[k, :, :, 1] = y + shift
        planes[k, :, :, 2] = k * ls
    positions = planes.reshape(-1, 3)
    layer_index = np.repeat(np.arange(nz_total, dtype=np.int8), nx * ny)

    # Site class is computed for the *atom-occupied* slab — the adatom
    # layers above are flagged SC_BULK_LIKE because the static-active
    # filter already picks them up via 1NN-degree (they have only 4
    # downward 1NN, well below bulk's 12, so they're "active" by
    # geometry).
    top = nz - 1  # top atom layer (NOT top of total grid)
    site_class = np.full(len(positions), SC_BULK_LIKE, dtype=np.uint8)
    site_class[layer_index == top] = SC_SURFACE
    site_class[layer_index == top - 1] = SC_SUBSURFACE

    cell = np.array(
        [nx * nn_dist, ny * nn_dist, (nz_total + vacuum_layers) * ls],
        dtype=np.float32,
    )
    return positions, layer_index, site_class, cell


def compute_neighbors_with_pbc(
    positions: np.ndarray, cell: np.ndarray, nn_dist: float, cutoff_factor: float
) -> list[list[tuple[int, np.ndarray]]]:
    """For each site, return a list of (neighbor_index, minimum_image_displacement).

    Displacement is the Cartesian vector FROM the site TO the neighbor, already
    minimum-imaged. cutoff = cutoff_factor * nn_dist (use 1.1 for 1NN, sqrt(2)*1.05
    for 2NN). Sites don't include themselves.
    """
    # The XYZ converter still needs a general Cartesian search with custom cutoffs.
    from scipy.spatial import cKDTree  # type: ignore[import-untyped]

    n = len(positions)
    cell_arr = np.asarray(cell, dtype=np.float64)
    # Replicate positions to 3x3 in xy for PBC search (periodicity is only in xy
    # for a slab; z is non-periodic for n_z > 1 but we still ask for neighbours
    # naturally because our cutoff is much smaller than cell_z).
    offsets = [
        (ox, oy, 0.0)
        for ox in (-cell_arr[0], 0.0, cell_arr[0])
        for oy in (-cell_arr[1], 0.0, cell_arr[1])
    ]
    images = np.vstack([positions + np.array(o, dtype=np.float64) for o in offsets])
    tree = cKDTree(images)
    cutoff = cutoff_factor * nn_dist

    out: list[list[tuple[int, np.ndarray]]] = [[] for _ in range(n)]
    eps2 = 1e-8
    for i in range(n):
        p = positions[i].astype(np.float64)
        hits = tree.query_ball_point(p, cutoff)
        for h in hits:
            disp = images[h] - p
            if disp.dot(disp) < eps2:  # self at any image index
                continue
            j = h % n
            out[i].append((j, disp))
    return out


def fcc100_csr(
    nx: int, ny: int, layers: int, *, second: bool
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Pack a regular FCC(100) shell using sorted, reusable single-plane rows."""
    area = nx * ny
    grid = np.arange(area, dtype=np.int32).reshape(nx, ny)

    def plane(shifts: list[tuple[int, int]]) -> np.ndarray:
        # Periodic images can coincide for widths 1 or 2. Deduplicate the
        # shifts once for the whole plane, just as the search did per site.
        unique: list[tuple[int, int]] = []
        for dx, dy in shifts:
            wrapped = dx % nx, dy % ny
            if wrapped not in unique:
                unique.append(wrapped)
        rows = np.empty((area, len(unique)), dtype=np.int32)
        for col, (dx, dy) in enumerate(unique):
            rows[:, col] = np.roll(grid, (-dx, -dy), axis=(0, 1)).ravel()
        rows.sort(axis=1)
        return rows

    if second:
        # With a one-site period every diagonal already occurs in the first shell.
        diagonal = [(1, 1), (1, -1), (-1, 1), (-1, -1)]
        same = plane(diagonal if nx > 1 and ny > 1 else [])
        even = odd = grid.reshape(area, 1)
        gap = 2
        same_code, other_code = DF_100_INPLANE, DF_001_EXCHANGE
    else:
        same = plane([(0, 1), (0, -1), (1, 0), (-1, 0)])
        # Adjacent layers are half a pitch ahead of even planes and behind odd ones.
        even = plane([(0, 0), (-1, 0), (0, -1), (-1, -1)])
        odd = plane([(0, 0), (1, 0), (0, 1), (1, 1)])
        gap = 1
        same_code, other_code = DF_110_INPLANE, DF_111_INTERLAYER

    width = even.shape[1]
    count = area * (layers * same.shape[1] + 2 * (layers - gap) * width)
    if count > np.iinfo(np.int32).max:
        raise ValueError("too many neighbours for int32 CSR offsets")
    offsets = np.empty(area * layers + 1, dtype=np.int32)
    indices = np.empty(count, dtype=np.int32)
    directions = np.empty(count, dtype=np.uint8)
    offsets[0] = 0
    row_numbers = np.arange(1, area + 1, dtype=np.int32)
    start = 0
    for z in range(layers):
        other = odd if z % 2 else even
        # Site IDs increase with z. Concatenating the sorted lower, same
        # and upper blocks preserves the global order even at periodic seams.
        lo = width if z >= gap else 0
        hi = lo + same.shape[1]
        degree = hi + (width if z + gap < layers else 0)
        end = start + area * degree
        offsets[z * area + 1 : (z + 1) * area + 1] = start + row_numbers * degree
        rows = indices[start:end].reshape(area, degree)
        codes = directions[start:end].reshape(area, degree)
        if lo:
            rows[:, :lo] = other + (z - gap) * area
        rows[:, lo:hi] = same + z * area
        if hi < degree:
            rows[:, hi:] = other + (z + gap) * area
        codes.fill(other_code)
        codes[:, lo:hi] = same_code
        start = end
    return offsets, indices, directions


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--lattice", choices=["fcc"], default="fcc")
    ap.add_argument("--orientation", choices=["100"], default="100")
    ap.add_argument("--nx", type=int, required=True)
    ap.add_argument("--ny", type=int, required=True)
    ap.add_argument("--nz", type=int, default=3, help="Number of FCC(100) layers (>= 3)")
    ap.add_argument(
        "--element",
        default="Ni",
        choices=list(SPECIES_ID),
        help="Primary element; used for lattice constant. Ignored when --composition is set.",
    )
    ap.add_argument(
        "--composition",
        default=None,
        help="Random alloy composition, e.g. 'Ni0.95_Cr0.05' or "
        "'Ni90_Fe5_Cr5'. Fractions are normalized automatically.",
    )
    ap.add_argument("--n-vacancies", type=int, default=1)
    ap.add_argument(
        "--vacancy-layer",
        type=int,
        default=None,
        help="Restrict initial vacancies to this layer (default: any layer)",
    )
    ap.add_argument(
        "--vacuum-layers",
        type=float,
        default=0.0,
        help="Extra empty FCC(100) layer spacings added above the slab "
        "(empty cell space, no lattice sites)",
    )
    ap.add_argument(
        "--n-adatom-layers",
        type=int,
        default=0,
        help="Number of FCC(100) layers ADDED ABOVE the top atom layer "
        "as VACANT lattice sites — gives exchange-up events landing "
        "positions for adatoms. Default 0 (no adatom region). "
        "Recommended: 3 for full adatom-cycle support.",
    )
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("-o", "--output", type=Path, required=True)
    args = ap.parse_args()

    a = A_LATTICE[args.element]
    nn_dist = a / np.sqrt(2.0)

    positions, layer_index, site_class, cell = build_fcc100_slab(
        args.nx,
        args.ny,
        args.nz,
        nn_dist,
        vacuum_layers=args.vacuum_layers,
        n_adatom_layers=args.n_adatom_layers,
    )
    n_sites = positions.shape[0]
    nz_total = args.nz + args.n_adatom_layers

    nn1_offsets, nn1_indices, nn1_dir = fcc100_csr(args.nx, args.ny, nz_total, second=False)
    nn2_offsets, nn2_indices, nn2_dir = fcc100_csr(args.nx, args.ny, nz_total, second=True)

    # Species: either homogeneous (primary element) OR random alloy from --composition.
    rng = np.random.default_rng(args.seed)
    composition_report = f"100% {args.element}"
    if args.composition:
        # Parse 'Ni0.95_Cr0.05' / 'Ni90_Fe5_Cr5' etc. into (name, fraction) pairs.
        parts = args.composition.split("_")
        parsed: list[tuple[str, float]] = []
        pattern = __import__("re").compile(r"^([A-Za-z]+)(\d+\.?\d*|\.\d+)?$")
        for p in parts:
            m = pattern.match(p)
            if m is None:
                sys.exit(f"error: cannot parse composition token '{p}'")
            name = m.group(1)
            frac_str = m.group(2)
            if name not in SPECIES_ID:
                sys.exit(f"error: unknown species '{name}' (known: {list(SPECIES_ID)})")
            if frac_str is None:
                sys.exit(f"error: '{p}' has no fraction — use e.g. 'Ni0.95_Cr0.05' or 'Ni95_Cr5'")
            parsed.append((name, float(frac_str)))
        tot = sum(f for _, f in parsed)
        if tot <= 0.0:
            sys.exit(f"error: composition fractions sum to {tot}")
        fracs = np.array([f / tot for _, f in parsed], dtype=np.float64)
        ids = np.array([SPECIES_ID[n] for n, _ in parsed], dtype=np.uint8)
        species = rng.choice(ids, size=n_sites, p=fracs).astype(np.uint8)
        composition_report = ", ".join(f"{n} {100 * f / tot:.1f}%" for n, f in parsed)
    else:
        species = np.full(n_sites, SPECIES_ID[args.element], dtype=np.uint8)

    # Adatom layers (k >= args.nz) are sites WITHOUT atoms — clear them
    # to SP_VACANT regardless of any composition assignment above.
    if args.n_adatom_layers > 0:
        adatom_mask = layer_index >= args.nz
        species[adatom_mask] = 0  # SP_VACANT
        n_adatom_sites = int(adatom_mask.sum())

    # Punch vacancies — restrict candidates to the atom-occupied layers
    # (k < args.nz) so we don't accidentally place "vacancies" where no
    # atom ever lived.
    if args.vacancy_layer is not None:
        candidates = np.flatnonzero(layer_index == args.vacancy_layer)
    else:
        candidates = np.flatnonzero(layer_index < args.nz)
    if args.n_vacancies > candidates.size:
        sys.exit(f"error: n_vacancies={args.n_vacancies} exceeds candidate sites {candidates.size}")
    if args.n_vacancies > 0:
        chosen = rng.choice(candidates, size=args.n_vacancies, replace=False)
        species[chosen] = 0  # SP_VACANT

    # Sanity check on neighbour counts: for bulk FCC, each atom should have
    # 12 1NN + 6 2NN. For surface sites, fewer.
    bulk_1nn_count = int(
        np.median(np.diff(nn1_offsets)[layer_index == layer_index[len(positions) // 2]])
    )

    header = {
        "version": 1,
        "n_sites": int(n_sites),
        "n_layers": int(nz_total),  # total layer count (atoms + adatom region)
        "n_atom_layers": int(args.nz),  # of which `n_atom_layers` are initially Ni
        "n_adatom_layers": int(args.n_adatom_layers),
        "cell": [float(cell[0]), float(cell[1]), float(cell[2])],
        "nn_dist": float(nn_dist),
        "n_elements": len(SPECIES_ID) + 1,
        "element_names": ["X", "Ni", "Fe", "Cr"],
        "lattice": args.lattice,
        "orientation": args.orientation,
        "nx": args.nx,
        "ny": args.ny,
        "nz": args.nz,
        "primary_element": args.element,
        "n_vacancies": int(args.n_vacancies),
        "vacuum_layers": float(args.vacuum_layers),
        "vacuum_A": float(args.vacuum_layers * nn_dist / np.sqrt(2.0)),
        "seed": int(args.seed),
        "nn1_count": int(nn1_indices.size),
        "nn2_count": int(nn2_indices.size),
    }

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with open(args.output, "wb") as fp:
        write_header(fp, INITCONFIG_MAGIC, header)
        fp.write(struct.pack("<I", 1))  # payload version

        # All arrays are contiguous and already have their on-disk dtype.
        # Pass buffers directly to avoid a second full copy of either shell.
        for array in (
            positions,
            nn1_offsets,
            nn1_indices,
            nn2_offsets,
            nn2_indices,
            layer_index,
            site_class,
            species,
            nn1_dir,
            nn2_dir,
        ):
            fp.write(array.data)

    sz = args.output.stat().st_size
    nn1_avg = nn1_indices.size / n_sites
    nn2_avg = nn2_indices.size / n_sites
    print(f"wrote {args.output} ({sz} bytes)")
    print(f"  N={n_sites}  layers={args.nz}  cell={cell.tolist()}")
    print(f"  vacuum_layers={args.vacuum_layers:g}")
    print(
        f"  nn1_edges={nn1_indices.size} (avg {nn1_avg:.1f}/site); "
        f"nn2_edges={nn2_indices.size} (avg {nn2_avg:.1f}/site)"
    )
    print(f"  mid-slab 1NN count = {bulk_1nn_count}")
    print(
        f"  site_class hist: surface={int((site_class == 0).sum())}, "
        f"subsurface={int((site_class == 1).sum())}, "
        f"bulk_like={int((site_class == 2).sum())}"
    )
    atoms = species[species != 0]
    made = ", ".join(
        f"{name} {100 * np.count_nonzero(atoms == code) / atoms.size:.2f}%"
        for name, code in SPECIES_ID.items()
        if code in atoms
    )
    print(f"  composition: {made} in {args.nz} planes (asked for {composition_report})")
    print(
        "  species hist: "
        + ", ".join(
            f"{name}={int((species == code).sum())}"
            for name, code in SPECIES_ID.items()
            if (species == code).sum() > 0
        )
        + f", vacant={int((species == 0).sum())}"
    )
    print(f"  n_vacancies={args.n_vacancies}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
