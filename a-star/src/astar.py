"""A* search over 2D grid worlds.

This module is the implementation side of the `a-star` chapter. The goal is to
be explicit about *every* piece of the algorithm that actually matters for its
correctness and its empirical behaviour:

  * `GridWorld`      - the graph: width, height, obstacle predicate, 4- or
                       8-neighbour move generation with the correct costs.
  * heuristic fns    - `h_zero`, `h_manhattan`, `h_octile`, `h_euclidean`.
  * `SearchResult`   - the dataclass every search returns.
  * `search`         - A* itself, with a stdlib `heapq` used in the lazy-pop
                       pattern discussed in the README (and cross-linked to the
                       heap/ chapter: no decrease-key, push duplicates, skip
                       stale pops).

Everything here is pure-Python stdlib. No numpy, no pytest, no third-party
imports, anywhere in the entry.
"""

from __future__ import annotations

import heapq
import itertools
import math
from dataclasses import dataclass, field
from typing import Callable, Dict, Iterable, Iterator, List, Optional, Sequence, Tuple

Position = Tuple[int, int]
Heuristic = Callable[[Position, Position], float]

# The diagonal cost for 8-neighbour grids. Using math.sqrt(2) rather than a
# float literal keeps the test `h_octile == true optimal` exact: the heuristic
# is *the same* sqrt(2) as the edge cost, so the algebra cancels to the last
# ULP and admissibility holds with equality along diagonals.
SQRT2 = math.sqrt(2.0)


# ---------------------------------------------------------------------------
# Grid world
# ---------------------------------------------------------------------------

class GridWorld:
    """A rectangular grid with obstacle cells.

    Constructed from either a list of equal-length strings (typical ASCII
    maps) or a 2D sequence of characters. Any cell whose character is '#' is
    an obstacle. Everything else is passable. Coordinates are (x, y) with
    x the column (0..width-1) and y the row (0..height-1); (0,0) is the
    top-left.

    `allow_diagonal=True` selects the 8-neighbour move set: cardinal moves
    cost 1 and diagonal moves cost sqrt(2). We *forbid* diagonal moves that
    would "squeeze" between two obstacles, which is the standard rule that
    keeps the octile heuristic admissible and keeps paths from visually
    clipping through walls.
    """

    CARDINAL_DIRS: Tuple[Tuple[int, int, float], ...] = (
        (1, 0, 1.0),
        (-1, 0, 1.0),
        (0, 1, 1.0),
        (0, -1, 1.0),
    )

    DIAGONAL_DIRS: Tuple[Tuple[int, int, float], ...] = (
        (1, 1, SQRT2),
        (1, -1, SQRT2),
        (-1, 1, SQRT2),
        (-1, -1, SQRT2),
    )

    def __init__(
        self,
        cells: Sequence[Sequence[str]],
        allow_diagonal: bool = False,
        obstacle: str = "#",
    ) -> None:
        if len(cells) == 0:
            raise ValueError("GridWorld needs at least one row")
        # Normalize to a tuple-of-strings so both `["##", ".."]` and
        # `[["#","#"],[".","."]]` work transparently.
        rows: List[str] = []
        for row in cells:
            if isinstance(row, str):
                rows.append(row)
            else:
                rows.append("".join(row))
        width = len(rows[0])
        for r in rows:
            if len(r) != width:
                raise ValueError("GridWorld rows must all be the same width")
        self._rows: Tuple[str, ...] = tuple(rows)
        self.width: int = width
        self.height: int = len(rows)
        self.allow_diagonal: bool = allow_diagonal
        self.obstacle: str = obstacle

    # --- predicates --------------------------------------------------------

    def in_bounds(self, x: int, y: int) -> bool:
        return 0 <= x < self.width and 0 <= y < self.height

    def passable(self, x: int, y: int) -> bool:
        if not self.in_bounds(x, y):
            return False
        return self._rows[y][x] != self.obstacle

    # --- neighbours --------------------------------------------------------

    def neighbors(self, x: int, y: int) -> Iterator[Tuple[int, int, float]]:
        """Yield `(nx, ny, step_cost)` for every legal move out of (x, y).

        We skip out-of-bounds neighbours and obstacle neighbours, and for the
        diagonal case we also forbid "corner squeezing" through two adjacent
        walls. That rule is what makes the octile heuristic admissible for
        the resulting metric.
        """
        for dx, dy, cost in self.CARDINAL_DIRS:
            nx, ny = x + dx, y + dy
            if self.passable(nx, ny):
                yield nx, ny, cost
        if self.allow_diagonal:
            for dx, dy, cost in self.DIAGONAL_DIRS:
                nx, ny = x + dx, y + dy
                if not self.passable(nx, ny):
                    continue
                # Forbid diagonal move if either of the two cardinal neighbours
                # that the diagonal "touches" is blocked -- no squeezing.
                if not self.passable(x + dx, y) or not self.passable(x, y + dy):
                    continue
                yield nx, ny, cost

    # --- niceties ----------------------------------------------------------

    def __repr__(self) -> str:
        return (
            f"GridWorld({self.width}x{self.height}, "
            f"{'8' if self.allow_diagonal else '4'}-neighbour)"
        )

    def render(self, path: Optional[Iterable[Position]] = None) -> str:
        """Return a string rendering with an optional overlaid path ('*')."""
        path_set = set(path) if path else set()
        out_rows: List[str] = []
        for y in range(self.height):
            row_chars: List[str] = []
            for x in range(self.width):
                if (x, y) in path_set:
                    row_chars.append("*")
                else:
                    row_chars.append(self._rows[y][x])
            out_rows.append("".join(row_chars))
        return "\n".join(out_rows)


# ---------------------------------------------------------------------------
# Heuristics
# ---------------------------------------------------------------------------

def h_zero(_a: Position, _b: Position) -> float:
    """The trivial heuristic. Reduces A* to uniform-cost search (Dijkstra).

    We use this as a validation anchor: any admissible heuristic must return
    the *same optimal cost* as `h_zero` on the same graph. Tests assert this.
    """
    return 0.0


def h_manhattan(a: Position, b: Position) -> float:
    return float(abs(a[0] - b[0]) + abs(a[1] - b[1]))


def h_octile(a: Position, b: Position) -> float:
    """Admissible heuristic for 8-neighbour grids with cardinal=1, diagonal=sqrt(2).

    Derivation: the cheapest path on an obstacle-free grid with these move
    costs uses `min(dx,dy)` diagonal steps (each costing sqrt(2)) and then
    `|dx-dy|` cardinal steps (each costing 1). Total:

        max(dx,dy) + (sqrt(2) - 1) * min(dx,dy)

    This is *exact* for the empty grid, so it is the tightest admissible
    heuristic that depends only on coordinates.
    """
    dx = abs(a[0] - b[0])
    dy = abs(a[1] - b[1])
    return max(dx, dy) + (SQRT2 - 1.0) * min(dx, dy)


def h_euclidean(a: Position, b: Position) -> float:
    dx = a[0] - b[0]
    dy = a[1] - b[1]
    return math.hypot(dx, dy)


# ---------------------------------------------------------------------------
# Result object
# ---------------------------------------------------------------------------

@dataclass
class SearchResult:
    path: Optional[List[Position]]
    cost: float
    nodes_expanded: int
    nodes_generated: int
    came_from: Dict[Position, Position] = field(default_factory=dict)

    @property
    def found(self) -> bool:
        return self.path is not None


# ---------------------------------------------------------------------------
# A* itself
# ---------------------------------------------------------------------------

def search(
    grid: GridWorld,
    start: Position,
    goal: Position,
    heuristic: Heuristic,
) -> SearchResult:
    """A* from `start` to `goal` on `grid` using the given admissible heuristic.

    This is the textbook A* with one pragmatic concession: `heapq` has no
    decrease-key operation (see the README's cross-link to the heap/ chapter),
    so when we find a cheaper path to an already-queued node we simply push
    a new `(f, counter, pos)` entry and rely on a `best_g` dict to skip any
    stale entry that reaches the top of the heap first. This is the standard
    "lazy-pop" scheme.

    Returns a `SearchResult` whose `path` is None iff no path exists. On
    failure `cost` is `math.inf`; on success `cost` is the optimal g-value
    under the given heuristic (which equals the true optimum when `heuristic`
    is admissible).
    """
    # Trivial case: start == goal. The empty-vs-single-element question is a
    # real judgement call; we return a single-element path, which is what
    # most graph textbooks and nearly all practical planners do. The tests
    # lock this in.
    if start == goal:
        return SearchResult(
            path=[start],
            cost=0.0,
            nodes_expanded=0,
            nodes_generated=1,
            came_from={},
        )

    # Reject an unreachable start or goal up front. This is not strictly
    # required -- the main loop would terminate correctly anyway -- but it
    # makes the failure mode explicit and saves an irrelevant heap dance.
    if not grid.passable(*start) or not grid.passable(*goal):
        return SearchResult(
            path=None, cost=math.inf, nodes_expanded=0, nodes_generated=0
        )

    # best_g[n] is the smallest g-value we have *ever* recorded for node n.
    # It is the source of truth for "has n been reached cheaply?" and it is
    # what the lazy-pop filter checks against.
    best_g: Dict[Position, float] = {start: 0.0}
    came_from: Dict[Position, Position] = {}

    # Counter breaks f-value ties deterministically (FIFO). Without it,
    # heapq would try to compare the Position tuples directly, which is
    # merely wrong-ish for correctness but very bad for reproducibility
    # of tests and benchmarks.
    counter = itertools.count()
    open_heap: List[Tuple[float, int, Position]] = []
    heapq.heappush(open_heap, (heuristic(start, goal), next(counter), start))

    nodes_expanded = 0
    nodes_generated = 1  # start was generated

    while open_heap:
        f, _, current = heapq.heappop(open_heap)

        # Lazy-pop filter: this entry was queued with some old g-value. If
        # best_g[current] is strictly smaller than the g implied by this
        # entry, a better path to `current` was found and pushed later, so
        # this entry is stale. Skip it.
        current_g = best_g[current]
        # f = g + h, so the g implied by this heap entry is f - h(current, goal).
        # We don't actually need to recompute; we just check that f is
        # consistent with current_g. Floating-point, so use a tolerance.
        implied_g = f - heuristic(current, goal)
        if implied_g > current_g + 1e-12:
            continue

        if current == goal:
            # Reconstruct the path by walking came_from backwards.
            path: List[Position] = [current]
            while path[-1] in came_from:
                path.append(came_from[path[-1]])
            path.reverse()
            return SearchResult(
                path=path,
                cost=current_g,
                nodes_expanded=nodes_expanded,
                nodes_generated=nodes_generated,
                came_from=came_from,
            )

        nodes_expanded += 1

        for nx, ny, step_cost in grid.neighbors(*current):
            neighbor: Position = (nx, ny)
            tentative_g = current_g + step_cost
            prev_g = best_g.get(neighbor, math.inf)
            if tentative_g + 1e-12 < prev_g:
                best_g[neighbor] = tentative_g
                came_from[neighbor] = current
                f_neighbor = tentative_g + heuristic(neighbor, goal)
                heapq.heappush(open_heap, (f_neighbor, next(counter), neighbor))
                nodes_generated += 1

    # Open set exhausted without reaching the goal.
    return SearchResult(
        path=None,
        cost=math.inf,
        nodes_expanded=nodes_expanded,
        nodes_generated=nodes_generated,
        came_from=came_from,
    )


# ---------------------------------------------------------------------------
# Uniform-cost search (a validation anchor used by the tests)
# ---------------------------------------------------------------------------

def uniform_cost_search(
    grid: GridWorld, start: Position, goal: Position
) -> SearchResult:
    """Dijkstra / uniform-cost search, written as an *independent* second
    implementation. The tests compare A*'s output against this one so that
    a shared bug in `search` has a chance of being caught.

    This is the "by-the-book" Dijkstra loop: open-set priority queue keyed on
    g, closed-set dict of settled nodes, and a lazy-pop filter just like the
    A* loop above (because heapq still has no decrease-key).
    """
    if start == goal:
        return SearchResult(
            path=[start], cost=0.0, nodes_expanded=0, nodes_generated=1
        )
    if not grid.passable(*start) or not grid.passable(*goal):
        return SearchResult(path=None, cost=math.inf, nodes_expanded=0, nodes_generated=0)

    dist: Dict[Position, float] = {start: 0.0}
    came_from: Dict[Position, Position] = {}
    counter = itertools.count()
    pq: List[Tuple[float, int, Position]] = [(0.0, next(counter), start)]
    expanded = 0
    generated = 1
    settled: set = set()

    while pq:
        g, _, node = heapq.heappop(pq)
        if node in settled:
            continue
        settled.add(node)
        if node == goal:
            path = [node]
            while path[-1] in came_from:
                path.append(came_from[path[-1]])
            path.reverse()
            return SearchResult(
                path=path,
                cost=g,
                nodes_expanded=expanded,
                nodes_generated=generated,
                came_from=came_from,
            )
        expanded += 1
        for nx, ny, step in grid.neighbors(*node):
            nb: Position = (nx, ny)
            if nb in settled:
                continue
            ng = g + step
            if ng + 1e-12 < dist.get(nb, math.inf):
                dist[nb] = ng
                came_from[nb] = node
                heapq.heappush(pq, (ng, next(counter), nb))
                generated += 1

    return SearchResult(
        path=None,
        cost=math.inf,
        nodes_expanded=expanded,
        nodes_generated=generated,
        came_from=came_from,
    )
