"""Lower bounds on species movement between packed NiCr checkpoints."""

from __future__ import annotations

import sys
from typing import TYPE_CHECKING

if TYPE_CHECKING or __package__:
    from .slab_substrate_patch import require
else:
    from slab_substrate_patch import require


def _assignment_cost(costs: list[list[int]]) -> int:
    """Minimum cost perfect matching by the Hungarian algorithm, in integer moves."""
    n = len(costs)
    # Rows are destinations and columns are departure sites. Column zero
    # temporarily holds the unmatched row at the root of each search.
    matched = [0] * (n + 1)
    row_price = [0] * (n + 1)
    col_price = [0] * (n + 1)
    for root in range(1, n + 1):
        matched[0] = root
        parent = [0] * (n + 1)
        slack = [sys.maxsize] * (n + 1)
        seen = [False] * (n + 1)
        col = 0
        while matched[col]:
            seen[col] = True
            row = matched[col]
            # Reach the cheapest new column from any row in the tree.
            best = sys.maxsize
            next_col = 0
            for j, cost in enumerate(costs[row - 1], 1):
                if seen[j]:
                    continue
                reduced = cost - row_price[row] - col_price[j]
                if reduced < slack[j]:
                    slack[j] = reduced
                    parent[j] = col
                if slack[j] < best or (slack[j] == best and not matched[j]):
                    best, next_col = slack[j], j
            for j in range(n + 1):
                if seen[j]:
                    row_price[matched[j]] += best
                    col_price[j] -= best
                else:
                    slack[j] -= best
            col = next_col
        # Augment along the path to the free column.
        while col:
            prev = parent[col]
            matched[col] = matched[prev]
            col = prev
    return sum(costs[matched[j] - 1][j - 1] for j in range(1, n + 1))


def exchange_cost(
    nx: int, ny: int, departures: list[int], arrivals: list[int], losses: list[int]
) -> int:
    """Match departing atoms to arrival sites and dissolved or removed atoms.

    With no hops, an exchange changes each doubled FCC(100) horizontal
    coordinate and the plane by one. For an atom lost in a known plane only
    its vertical displacement is observable. Both distances obey the triangle
    bound, so joining paths at unchanged sites cannot increase this minimum.
    """
    require(len(departures) == len(arrivals) + sum(losses), "inconsistent species losses")
    area = nx * ny
    if not arrivals:
        # On the line an optimal matching never needs to cross. This also
        # avoids a dense matrix for a large dissolution-only interval.
        sources = sorted(i // area for i in departures)
        sinks = (z for z, count in enumerate(losses) for _ in range(count))
        return sum(abs(a - b) for a, b in zip(sources, sinks, strict=True))

    def grid(site: int) -> tuple[int, int, int]:
        z, xy = divmod(site, area)
        x, y = divmod(xy, ny)
        return 2 * x + z % 2, 2 * y + z % 2, z

    sites = [grid(site) for site in departures]
    costs = []
    for site in arrivals:
        x, y, z = grid(site)
        row = []
        for sx, sy, sz in sites:
            dx, dy = abs(x - sx), abs(y - sy)
            row.append(max(min(dx, 2 * nx - dx), min(dy, 2 * ny - dy), abs(z - sz)))
        costs.append(row)
    for z, count in enumerate(losses):
        if count:
            costs.extend([[abs(sz - z) for _, _, sz in sites]] * count)
    return _assignment_cost(costs)


def check_transport(
    nx: int,
    ny: int,
    departures: list[int],
    arrivals: list[int],
    losses: list[int],
    net: list[int],
    hops: int,
    exchanges: int,
) -> None:
    """Charge each move to its arrival plane, counting overlapping evidence once."""
    by_plane = [0] * len(net)
    for site in arrivals:
        by_plane[site // (nx * ny)] += 1
    flow = required = 0
    for observed, change in zip(by_plane, net, strict=True):
        # Positive flow is upward across a cut. Inward traffic reaches
        # this plane from below (previous cut) and above (current cut).
        below = flow
        flow -= change
        inward = max(0, below) + max(0, -flow)
        required += max(observed, inward)
    require(
        required <= hops + exchanges,
        f"snapshot exceeds species moves ({required} > {hops + exchanges})",
    )
    if not hops:
        minimum = exchange_cost(nx, ny, departures, arrivals, losses)
        require(minimum <= exchanges, f"impossible exchange geometry ({minimum} > {exchanges})")
