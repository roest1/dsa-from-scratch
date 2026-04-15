"""Unit tests for the `astar` module.

Everything here uses Python's stdlib `unittest` -- no pytest, no external
deps. Run from the entry root with `make test` or
`python3 -m unittest discover -s tests -v`.

The tests are organized around *invariants* rather than implementation
details, so they also serve as documentation of what A* is supposed to
guarantee:

  * optimality under admissibility
  * Dijkstra equivalence when h = 0
  * heuristic dominance: a more informed admissible heuristic never expands
    more nodes than h=0 on an obstacle-free grid (strict inequality for
    non-trivial queries)
  * 4-neighbour vs 8-neighbour semantics
  * basic structural sanity (generated >= expanded, path consistency)
  * stress: large random grid, two heuristics agree on optimal cost
"""

from __future__ import annotations

import math
import os
import random
import sys
import unittest

# Put `<entry>/src` on sys.path so `import astar` works without a package
# install. This is the least-magic way to keep the three sibling dirs
# (src/, tests/, bench/) flat and importable.
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

import astar  # noqa: E402
from astar import (  # noqa: E402
    GridWorld,
    SearchResult,
    h_euclidean,
    h_manhattan,
    h_octile,
    h_zero,
    search,
    uniform_cost_search,
)


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def make_random_grid(
    width: int, height: int, density: float, seed: int, start, goal
) -> GridWorld:
    """Build a width x height grid with `density` fraction of cells blocked.

    Start and goal are always forced passable regardless of the RNG draw.
    """
    rng = random.Random(seed)
    rows = []
    for y in range(height):
        row_chars = []
        for x in range(width):
            if (x, y) == start or (x, y) == goal:
                row_chars.append(".")
            elif rng.random() < density:
                row_chars.append("#")
            else:
                row_chars.append(".")
        rows.append("".join(row_chars))
    return GridWorld(rows)


def path_cost(grid: GridWorld, path) -> float:
    """Recompute the cost of a path by walking it through the grid.

    This exists so we can confirm that `result.cost` really is the sum of
    edge costs along `result.path`, not just a number returned by the
    search loop.
    """
    if path is None:
        return math.inf
    total = 0.0
    for a, b in zip(path, path[1:]):
        for nx, ny, step in grid.neighbors(*a):
            if (nx, ny) == b:
                total += step
                break
        else:
            raise AssertionError(f"path segment {a} -> {b} is not a legal edge")
    return total


# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

class TestGridWorldBasics(unittest.TestCase):
    def test_in_bounds_and_passable(self):
        g = GridWorld([
            "...",
            ".#.",
            "...",
        ])
        self.assertTrue(g.in_bounds(0, 0))
        self.assertFalse(g.in_bounds(-1, 0))
        self.assertFalse(g.in_bounds(3, 2))
        self.assertTrue(g.passable(0, 0))
        self.assertFalse(g.passable(1, 1))
        self.assertFalse(g.passable(10, 10))  # out of bounds counts as blocked

    def test_neighbors_4(self):
        g = GridWorld(["..", ".."])
        nbs = {(nx, ny) for nx, ny, _ in g.neighbors(0, 0)}
        self.assertEqual(nbs, {(1, 0), (0, 1)})

    def test_neighbors_8_corner_squeeze_forbidden(self):
        # Diagonal from (0,0) to (1,1) is forbidden when both cardinals
        # (1,0) and (0,1) are blocked. That rule is what makes the octile
        # heuristic admissible.
        g = GridWorld([
            ".#",
            "#.",
        ], allow_diagonal=True)
        nbs = {(nx, ny) for nx, ny, _ in g.neighbors(0, 0)}
        self.assertNotIn((1, 1), nbs)

    def test_neighbors_8_diagonal_allowed_when_open(self):
        g = GridWorld(["..", ".."], allow_diagonal=True)
        nbs = {(nx, ny) for nx, ny, _ in g.neighbors(0, 0)}
        self.assertIn((1, 1), nbs)


class TestTrivialCases(unittest.TestCase):
    def test_start_equals_goal(self):
        g = GridWorld(["..", ".."])
        r = search(g, (0, 0), (0, 0), h_manhattan)
        self.assertEqual(r.path, [(0, 0)])
        self.assertEqual(r.cost, 0.0)
        self.assertEqual(r.nodes_expanded, 0)

    def test_one_by_one_grid(self):
        g = GridWorld(["."])
        r = search(g, (0, 0), (0, 0), h_manhattan)
        self.assertTrue(r.found)
        self.assertEqual(r.cost, 0.0)

    def test_two_by_two_grid(self):
        g = GridWorld(["..", ".."])
        r = search(g, (0, 0), (1, 1), h_manhattan)
        self.assertTrue(r.found)
        self.assertEqual(r.cost, 2.0)  # 4-neighbour: 2 steps
        self.assertEqual(path_cost(g, r.path), r.cost)


class TestUnreachable(unittest.TestCase):
    def test_goal_walled_off(self):
        # A 3x3 grid where the goal is inside a box of walls.
        g = GridWorld([
            ".....",
            ".###.",
            ".#G#.",
            ".###.",
            ".....",
        ])
        # The 'G' cell is passable (only '#' is an obstacle).
        r = search(g, (0, 0), (2, 2), h_manhattan)
        self.assertIsNone(r.path)
        self.assertTrue(math.isinf(r.cost))

    def test_start_blocked(self):
        g = GridWorld([".#", ".."])
        r = search(g, (1, 0), (1, 1), h_manhattan)
        self.assertIsNone(r.path)

    def test_goal_blocked(self):
        g = GridWorld(["..", "#."])
        r = search(g, (0, 0), (0, 1), h_manhattan)
        self.assertIsNone(r.path)


class TestHandVerifiedFivByFive(unittest.TestCase):
    """A hand-worked 5x5 example. The optimal 4-neighbour path around the
    obstacle strip has length 8 (Manhattan distance is 8 even through the
    gap, so Manhattan = optimal here -- this checks the basic routing)."""

    def test_optimal_around_wall(self):
        g = GridWorld([
            ".....",
            ".....",
            "####.",
            ".....",
            ".....",
        ])
        r = search(g, (0, 0), (4, 4), h_manhattan)
        self.assertTrue(r.found)
        self.assertEqual(r.cost, 8.0)
        self.assertEqual(path_cost(g, r.path), r.cost)
        self.assertEqual(r.path[0], (0, 0))
        self.assertEqual(r.path[-1], (4, 4))

    def test_forces_detour(self):
        # A wall forces a detour: start top-left, goal bottom-left,
        # with a wall that makes the shortest path go right-around.
        g = GridWorld([
            "....",
            "###.",
            "....",
            ".###",
            "....",
        ])
        r = search(g, (0, 0), (0, 4), h_manhattan)
        self.assertTrue(r.found)
        # Hand-walk: 0,0 -> 1,0 -> 2,0 -> 3,0 -> 3,1 -> 3,2 -> 2,2 -> 1,2 ->
        # 0,2 -> 0,3 -> 0,4? no, (0,3) is '#' wait let's re-check:
        # row 3 is ".###" so (0,3) is '.'.
        # Actually the wall is (1,3),(2,3),(3,3). So from (0,2) we can go
        # (0,3)->(0,4). 10 steps.
        self.assertEqual(r.cost, 10.0)


class TestDijkstraEquivalence(unittest.TestCase):
    def test_h_zero_matches_dijkstra(self):
        g = GridWorld([
            "......",
            ".##...",
            "....#.",
            ".#.##.",
            "......",
        ])
        r_astar = search(g, (0, 0), (5, 4), h_zero)
        r_dij = uniform_cost_search(g, (0, 0), (5, 4))
        self.assertEqual(r_astar.cost, r_dij.cost)
        self.assertEqual(path_cost(g, r_astar.path), r_astar.cost)
        self.assertEqual(path_cost(g, r_dij.path), r_dij.cost)

    def test_admissibility_preserves_optimal_cost(self):
        g = GridWorld([
            "......",
            ".##...",
            "....#.",
            ".#.##.",
            "......",
        ])
        zero = search(g, (0, 0), (5, 4), h_zero).cost
        manh = search(g, (0, 0), (5, 4), h_manhattan).cost
        self.assertEqual(zero, manh)


class TestHeuristicDominance(unittest.TestCase):
    def test_manhattan_expands_fewer_than_zero_on_open_grid(self):
        # Open 30x15 grid, interior goal. No obstacles, so Manhattan is
        # exactly the optimal-cost-to-go. A* with Manhattan will only touch
        # the bounding rectangle between start and goal (every node in that
        # rectangle has f == optimal). Dijkstra (h=0) expands a ball around
        # the start in g, so it reaches cells well past the goal in both
        # directions. Strict dominance follows.
        #
        # We put the goal *away* from any corner so there is a clear region
        # of cells with g <= optimal that lie *outside* the Manhattan
        # bounding rectangle -- that is the region A* avoids and Dijkstra
        # explores.
        g = GridWorld(["." * 30 for _ in range(15)])
        r_zero = search(g, (0, 0), (14, 7), h_zero)
        r_manh = search(g, (0, 0), (14, 7), h_manhattan)
        self.assertEqual(r_zero.cost, r_manh.cost)
        # Strict inequality: Manhattan is a *real* improvement, not a tie.
        self.assertLess(r_manh.nodes_expanded, r_zero.nodes_expanded)


class TestFourVsEightNeighbour(unittest.TestCase):
    def test_diagonals_make_it_cheaper_when_useful(self):
        rows = ["." * 10 for _ in range(10)]
        g4 = GridWorld(rows, allow_diagonal=False)
        g8 = GridWorld(rows, allow_diagonal=True)
        c4 = search(g4, (0, 0), (9, 9), h_manhattan).cost
        c8 = search(g8, (0, 0), (9, 9), h_octile).cost
        # 4-neighbour: 18 steps. 8-neighbour: 9 * sqrt(2) ~ 12.73.
        self.assertEqual(c4, 18.0)
        self.assertAlmostEqual(c8, 9.0 * math.sqrt(2.0), places=9)
        self.assertLess(c8, c4)

    def test_euclidean_admissible_and_matches_octile_cost(self):
        rows = ["." * 10 for _ in range(10)]
        g8 = GridWorld(rows, allow_diagonal=True)
        c_octile = search(g8, (0, 0), (9, 9), h_octile).cost
        c_euclid = search(g8, (0, 0), (9, 9), h_euclidean).cost
        # Both admissible heuristics -> both must return the optimal cost.
        self.assertAlmostEqual(c_octile, c_euclid, places=9)


class TestStructuralInvariants(unittest.TestCase):
    def test_generated_at_least_expanded(self):
        g = GridWorld(["......", "......", "......"])
        r = search(g, (0, 0), (5, 2), h_manhattan)
        self.assertGreaterEqual(r.nodes_generated, r.nodes_expanded)

    def test_result_cost_matches_recomputed_path_cost(self):
        g = GridWorld([
            "........",
            "..##....",
            "..##....",
            "........",
        ])
        for h in (h_zero, h_manhattan):
            r = search(g, (0, 0), (7, 3), h)
            self.assertTrue(r.found)
            self.assertAlmostEqual(path_cost(g, r.path), r.cost, places=9)


class TestStress(unittest.TestCase):
    def test_50x50_random_grid_manhattan_matches_dijkstra(self):
        start = (0, 0)
        goal = (49, 49)
        g = make_random_grid(50, 50, density=0.20, seed=12345,
                             start=start, goal=goal)
        r_zero = search(g, start, goal, h_zero)
        r_manh = search(g, start, goal, h_manhattan)
        # Either both find a path with identical cost, or both agree on
        # unreachability. A* with a non-admissible heuristic would be free
        # to differ; with an admissible one it *must* match.
        if r_zero.found:
            self.assertTrue(r_manh.found)
            self.assertAlmostEqual(r_zero.cost, r_manh.cost, places=9)
            # Informed search should not do *more* work than Dijkstra here.
            self.assertLessEqual(r_manh.nodes_expanded, r_zero.nodes_expanded)
        else:
            self.assertFalse(r_manh.found)

    def test_50x50_random_grid_dijkstra_against_independent_ucs(self):
        start = (0, 0)
        goal = (49, 49)
        g = make_random_grid(50, 50, density=0.20, seed=99999,
                             start=start, goal=goal)
        r_astar0 = search(g, start, goal, h_zero)
        r_ucs = uniform_cost_search(g, start, goal)
        self.assertEqual(r_astar0.found, r_ucs.found)
        if r_astar0.found:
            self.assertAlmostEqual(r_astar0.cost, r_ucs.cost, places=9)


if __name__ == "__main__":
    unittest.main()
