"""Benchmark harness for the A* entry.

Generates reproducible random grids at several sizes, runs A* with four
heuristics (zero / Manhattan / octile / Euclidean) on each, and prints a
clean text table of node expansions, nodes generated, path length, wall
time, and node-expansion speedup vs Dijkstra (h = 0).

The point, in the spirit of the chapter README: turn the theory claim
"informed search is a real win" into an actual measurement, on an actual
grid, with actual numbers the reader can reproduce by running
`make bench` in this directory.

Everything is stdlib. Runs in a few seconds on a normal laptop.
"""

from __future__ import annotations

import os
import random
import statistics
import sys
import time
from typing import Callable, List, Tuple

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

import astar  # noqa: E402
from astar import (  # noqa: E402
    GridWorld,
    h_euclidean,
    h_manhattan,
    h_octile,
    h_zero,
    search,
)


# ---------------------------------------------------------------------------
# Grid generation
# ---------------------------------------------------------------------------

def generate_grid(
    size: int, density: float, seed: int, allow_diagonal: bool
) -> Tuple[GridWorld, Tuple[int, int], Tuple[int, int]]:
    """Return `(grid, start, goal)` with start/goal always passable.

    Grids are square (`size x size`) for reporting simplicity. The seeded
    stdlib `random.Random` keeps the sequence reproducible across runs so
    numbers in the README table can be regenerated verbatim.
    """
    rng = random.Random(seed)
    start = (0, 0)
    goal = (size - 1, size - 1)
    rows: List[str] = []
    for y in range(size):
        row_chars: List[str] = []
        for x in range(size):
            if (x, y) == start or (x, y) == goal:
                row_chars.append(".")
            elif rng.random() < density:
                row_chars.append("#")
            else:
                row_chars.append(".")
        rows.append("".join(row_chars))
    return GridWorld(rows, allow_diagonal=allow_diagonal), start, goal


# ---------------------------------------------------------------------------
# One measurement
# ---------------------------------------------------------------------------

def time_search(
    grid: GridWorld,
    start: Tuple[int, int],
    goal: Tuple[int, int],
    heuristic: Callable,
    repeats: int,
) -> Tuple[float, astar.SearchResult]:
    """Run `search` `repeats` times, return `(median_wall_ms, last_result)`.

    Median smooths over the Python GC / OS scheduling noise floor. We do not
    use `min` because on a PRNG-driven grid with a runtime in the tens of
    milliseconds range, median is more honest about the distribution.
    """
    times: List[float] = []
    last: astar.SearchResult = None  # type: ignore[assignment]
    for _ in range(repeats):
        t0 = time.perf_counter()
        last = search(grid, start, goal, heuristic)
        t1 = time.perf_counter()
        times.append((t1 - t0) * 1000.0)
    return statistics.median(times), last


# ---------------------------------------------------------------------------
# Reporting
# ---------------------------------------------------------------------------

HEURISTICS_4 = [
    ("zero  (Dijkstra)", h_zero, True),
    ("Manhattan       ", h_manhattan, True),
    ("octile          ", h_octile, True),    # also admissible for 4-nbr
    ("Euclidean       ", h_euclidean, True), # also admissible for 4-nbr
]

# On 8-neighbour grids, Manhattan is *not* admissible -- it overestimates,
# because the true cost of a diagonal is sqrt(2) < 2. A* with Manhattan will
# still terminate quickly (in fact *much* faster), but it may return a
# suboptimal path. We flag it explicitly in the output rather than silently
# report a misleading "speedup".
HEURISTICS_8 = [
    ("zero  (Dijkstra)", h_zero, True),
    ("Manhattan  (!ad)", h_manhattan, False),
    ("octile          ", h_octile, True),
    ("Euclidean       ", h_euclidean, True),
]


def print_table(rows: List[dict]) -> None:
    # Column headers
    print(
        f"  {'heuristic':<17} {'expanded':>10} {'generated':>11} "
        f"{'path_len':>10} {'cost':>12} {'time_ms':>10} {'speedup':>9}  opt"
    )
    print("  " + "-" * 89)
    for r in rows:
        opt_mark = "yes" if r["optimal"] else " no"
        print(
            f"  {r['name']:<17} {r['expanded']:>10d} {r['generated']:>11d} "
            f"{r['path_len']:>10d} {r['cost']:>12.3f} "
            f"{r['time_ms']:>10.3f} {r['speedup']:>9.2f}x  {opt_mark}"
        )


def find_reachable_seed(
    size: int, density: float, start_seed: int, allow_diagonal: bool
) -> Tuple[int, GridWorld, Tuple[int, int], Tuple[int, int]]:
    """Pick the first seed >= start_seed whose random grid has a path from
    corner to corner. We do this *before* the timed runs so every heuristic
    is measured on the *same* grid and the speedup columns are valid."""
    seed = start_seed
    while True:
        grid, start, goal = generate_grid(size, density, seed, allow_diagonal)
        r = search(grid, start, goal, h_zero)
        if r.found:
            return seed, grid, start, goal
        seed += 1


def run_config(
    size: int,
    density: float,
    seed: int,
    allow_diagonal: bool,
    repeats: int,
) -> None:
    seed, grid, start, goal = find_reachable_seed(size, density, seed, allow_diagonal)
    mode = "8-neighbour" if allow_diagonal else "4-neighbour"
    print(
        f"\n{size}x{size}  density={density:.2f}  seed={seed}  "
        f"{mode}  repeats={repeats}"
    )
    heuristics = HEURISTICS_8 if allow_diagonal else HEURISTICS_4
    rows: List[dict] = []

    # The "reference optimal cost" is whatever h_zero / Dijkstra reports.
    # Any admissible heuristic must match it to within floating-point slop.
    ref_cost: float = None  # type: ignore[assignment]
    for name, h, admissible in heuristics:
        t_ms, res = time_search(grid, start, goal, h, repeats)
        assert res.path is not None  # guaranteed by find_reachable_seed
        if ref_cost is None:
            ref_cost = res.cost
        optimal = abs(res.cost - ref_cost) < 1e-9
        row = {
            "name": name,
            "expanded": res.nodes_expanded,
            "generated": res.nodes_generated,
            "path_len": len(res.path),
            "cost": res.cost,
            "time_ms": t_ms,
            "optimal": optimal,
            "admissible": admissible,
        }
        rows.append(row)
    baseline_expanded = rows[0]["expanded"]
    for r in rows:
        r["speedup"] = (baseline_expanded / r["expanded"]) if r["expanded"] else 1.0
    print_table(rows)


def main() -> None:
    print("A* benchmark: reproducible random grids, stdlib heapq, median of N runs")
    print("heuristics: h_zero (Dijkstra), h_manhattan, h_octile, h_euclidean")
    print("note: on 8-neighbour grids, Manhattan is NOT admissible; its 'speedup'")
    print("      is real but its 'cost' column will exceed the true optimum.")

    # 4-neighbour configs
    for size in (100, 300, 500):
        run_config(
            size=size,
            density=0.20,
            seed=0xA57A2,
            allow_diagonal=False,
            repeats=5,
        )

    # 8-neighbour configs -- this is where octile / Euclidean shine, because
    # on a 4-neighbour grid Manhattan is already exact on the obstacle-free
    # subproblem and the other two can't beat it.
    for size in (100, 300, 500):
        run_config(
            size=size,
            density=0.20,
            seed=0xA57A2,
            allow_diagonal=True,
            repeats=5,
        )


if __name__ == "__main__":
    main()
