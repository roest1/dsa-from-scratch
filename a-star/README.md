# A\* Search

A\* is the algorithm you reach for when you know where you are, you know where you want to go, and the graph between them is too big to search blindly. It is **best-first search with a conscience**: at every step it picks the frontier node that *looks* best according to a heuristic estimate of remaining cost, but the estimate has to obey a specific mathematical rule (admissibility), and under that rule A\* is guaranteed to return an optimal path. That guarantee is what separates A\* from greedy search, which runs fast and often wrong.

This chapter is a switch of language. [`hash-table/`](../hash-table/) is in C and [`heap/`](../heap/) is in C++, because those entries are about memory layout and machine-level cost. A\* is about abstraction and heuristic design. Python is the right tool for that: the algorithm is short and clear, the `heapq` module gives us the priority queue for free, and the benchmark still produces numbers an order of magnitude apart between heuristics, which is the whole point of the chapter.

The implementation is in [`src/astar.py`](src/astar.py). It's under 200 lines of real code, tests included, and it runs on the Python standard library alone: no numpy, no pytest, no third-party anything.

## Where it shows up

- **Games.** Nearly every 2D game with pathfinding uses A\* or a variant (jump point search, hierarchical A\*). Starcraft units, rogue-like monsters, and every RTS from the '90s on.
- **Robotics.** A\* on an occupancy grid is the canonical global planner. ROS's `nav_core` ships it. Modern stacks layer A\* under sampling-based planners to smooth the result.
- **Routing.** Road-network shortest path (OSRM, Google Maps) runs contraction hierarchies at the core, but A\* with a landmark or geometric heuristic is still the teaching example and still the implementation of choice for smaller networks.
- **Planning.** STRIPS-style AI planners use A\* over an abstract state space with a domain-specific heuristic (typically a relaxation of the problem).
- **Puzzle solving.** 15-puzzle, Rubik's cube, Sokoban — all classically solved with A\* and a pattern-database heuristic.

## Structure of the algorithm

A\* maintains two numbers for every node it has seen:

```
g(n) = known best cost from start to n
h(n) = heuristic estimate of remaining cost from n to goal
f(n) = g(n) + h(n)
```

The frontier (the "open set") is a priority queue keyed on `f(n)`. At each step we pop the open-set node with the smallest `f`, check if it is the goal, and otherwise "expand" it: for each neighbour `n'`, we compute a new tentative `g(n') = g(n) + cost(n, n')` and, if this is strictly better than the best `g` we have ever recorded for `n'`, we record the improvement, set the parent pointer `came_from[n'] = n`, and push `n'` onto the open set with its new `f`-value.

On goal pop, we reconstruct the path by walking `came_from` backwards from the goal to the start.

Pseudocode, close to what the module implements:

```
search(grid, start, goal, h):
    best_g[start] = 0
    open = min-heap keyed on f
    push (f=h(start,goal), start) onto open
    while open not empty:
        pop (f, current) from open
        if implied_g(f, current) > best_g[current]:  # stale
            continue
        if current == goal:
            return reconstruct(came_from, goal)
        for (nbr, step_cost) in neighbors(current):
            tentative = best_g[current] + step_cost
            if tentative < best_g.get(nbr, inf):
                best_g[nbr] = tentative
                came_from[nbr] = current
                push (f=tentative + h(nbr,goal), nbr) onto open
    return no-path
```

Two things are worth saying out loud about this pseudocode:

1. **There is no explicit "closed set".** The `best_g` dictionary already tells us, for any node we have seen before, the best `g` we ever had for it. If we pop a stale heap entry (one whose `g` is worse than `best_g[current]`), we throw it away with a single dictionary lookup. Under a **consistent** heuristic (see below) this is provably enough: we never need to re-expand a node, so `best_g` doubles as the "already settled" set. Under a merely **admissible** heuristic, A\* may in principle re-improve a node's `g` — the code handles that too, because the next push will have a smaller `f` and the freshly-cheaper entry will float up.

2. **The priority queue is `heapq` used in the "lazy pop" pattern.** Python's stdlib heap has no `decrease_key`, so when we find a cheaper path to a node already on the heap, we don't try to update the existing entry — we just push a new one with the better `f`, and rely on the pop loop's stale check to discard the older entry when it eventually surfaces. This is the exact pattern the heap/ chapter calls out in its ["What's *not* here: decrease-key"](../heap/README.md#whats-not-here-decrease-key) section: *"In practice, most modern A\* implementations skip the decrease-key path entirely. They just push a new entry with the better priority, pop the stale one lazily, and check on pop whether the popped vertex has already been settled."* This entry is the promised caller of that pattern.

## Invariants

Tests in [`tests/test_astar.py`](tests/test_astar.py) enforce these:

1. **Structural:** `nodes_expanded ≤ nodes_generated`, always. You cannot expand a node you did not first generate.
2. **Path consistency:** the `cost` returned equals the sum of edge costs along the returned `path`, recomputed by walking the grid. If the number says 8.0 but the path only contains 6 moves, the search loop is lying.
3. **Trivial cases:** `start == goal` returns a single-element path with cost 0 and zero expansions. 1×1 and 2×2 grids behave.
4. **Unreachable:** if the goal is walled off, `path is None` and `cost == inf`. If the start or goal cell is itself a wall, same answer.
5. **Dijkstra equivalence:** A\* with `h_zero` and an independently written uniform-cost search (also in `astar.py`) return the same cost on the same grid. The independent implementation is there specifically so that a shared bug in the main `search` has a chance of being caught.
6. **Admissibility preserves optimal cost:** A\* with `h_manhattan` and A\* with `h_zero` return the same cost on a 4-neighbour grid. Manhattan is admissible there; any admissible heuristic *must* yield the same optimal cost as the zero heuristic.
7. **Heuristic dominance:** on an obstacle-free 30×15 grid with an interior goal, A\* with `h_manhattan` expands **strictly fewer** nodes than A\* with `h_zero`. The strict inequality is the point. If you can't measure dominance, your heuristic is not doing any work.
8. **8-neighbour semantics:** diagonal moves cost `√2`, corner-squeezing between two walls is forbidden, and the octile heuristic `max(dx,dy) + (√2−1)·min(dx,dy)` returns the same optimal cost as the Euclidean heuristic (both admissible for the 8-neighbour grid).
9. **Stress:** a 50×50 grid at 20% obstacle density, seeded, two searches (`h_zero` and `h_manhattan`) — same optimal cost to within floating-point slop, and Manhattan expands no more nodes than Dijkstra.

A total of **21 tests**, all green. Run `make test`.

## Derived properties

### Optimality under admissibility

**Definition.** A heuristic `h` is *admissible* if `h(n) ≤ h*(n)` for every node `n`, where `h*(n)` is the true optimal cost from `n` to the goal. Admissibility says: the heuristic never overestimates.

**Theorem.** If `h` is admissible and there is a finite-cost path from `start` to `goal`, then A\* with `h` returns a path whose cost equals `h*(start)`.

**Proof sketch.** Suppose, for contradiction, that A\* pops the goal with `g(goal) > h*(start)`. At the moment we pop `goal`, look at the open set. The optimal path from `start` to `goal` exists, and it must have *some* node `n` on it that is currently in the open set (the start is in the open set the first time around, and every time we pop a node on the optimal path, either we've reached the goal or the next optimal-path node is generated and pushed).

For this `n`:

- `g(n) = g*(n)`, because A\* always keeps the best-known `g` and under admissibility it can only improve toward the true optimum, never past it. (This needs a small induction on pops — skip it here; the formal version is Russell & Norvig Ch. 3.)
- `h(n) ≤ h*(n)` by admissibility.
- So `f(n) = g(n) + h(n) = g*(n) + h(n) ≤ g*(n) + h*(n) = h*(start)` (the last equality because `n` is *on* an optimal path).

But A\* popped `goal` with `f(goal) = g(goal) + 0 > h*(start) ≥ f(n)`. That contradicts the priority-queue invariant, which says A\* pops the node with minimum `f` first: `n` should have come out before `goal`. Therefore `g(goal) ≤ h*(start)`, and since `h*(start) ≤ g(goal)` (the optimum is a lower bound on any returned path cost), we get `g(goal) = h*(start)`. ∎

### Consistency ⇒ never re-expand

**Definition.** A heuristic `h` is *consistent* (aka *monotone*) if for every edge `(n, n')` with step cost `c(n, n')`:

```
h(n) ≤ c(n, n') + h(n')
```

This is a local triangle-inequality condition. Every consistent heuristic is admissible (induction on path length), but not every admissible heuristic is consistent.

**Theorem.** If `h` is consistent and A\* pops node `n` for the first time with `g(n) = g*(n)`, then A\* will never later discover a strictly better path to `n`. Equivalently: `f`-values along the sequence of pops are non-decreasing.

**Proof sketch.** Assume A\* just popped `n` with `g(n) = g*(n)`. Consider any successor `n'` of `n`. The tentative `g(n')` along this edge is `g(n) + c(n, n')`, so:

```
f(n') = g(n) + c(n, n') + h(n')
      ≥ g(n) + h(n)                (rearrange consistency: c + h(n') ≥ h(n))
      = f(n)
```

Every child we push has `f ≥ f(n)`. So the *next* pop has `f ≥ f(n)`. The `f`-sequence of pops is non-decreasing, which means once a node `n` is popped with some `f(n) = g*(n) + h(n)`, no later push can have `f < f(n)` — and in particular no later path to `n` can have a strictly smaller `g(n)`. So `n` is settled on first pop. The code exploits this: the lazy-pop filter `implied_g > best_g[current]` silently skips every stale re-entry, and a consistent heuristic guarantees it never skips a *useful* one. ∎

Manhattan on a 4-neighbour grid is consistent. Octile on an 8-neighbour grid is consistent. Euclidean on both is consistent. Zero is trivially consistent. So in practice everything in this chapter runs in the "pop each node at most once" regime.

### Relationship to Dijkstra

Set `h(n) ≡ 0` everywhere. Then `f(n) = g(n)` and the open-set priority is just "cheapest known `g` first" — which is exactly Dijkstra / uniform-cost search. A\* with `h_zero` is Dijkstra, not as a metaphor but as a theorem, and the test `test_h_zero_matches_dijkstra` literally compares the costs against an independently-written uniform-cost search.

This is why the benchmark uses `h_zero` as the baseline: every speedup number is "A\* with an informed heuristic vs. Dijkstra on the same graph".

### Relationship to greedy best-first

Set `g(n) ≡ 0` everywhere. Then `f(n) = h(n)` and A\* just chases the heuristic, popping whichever frontier node *looks* closest to the goal. This is **greedy best-first search**, and it is often very fast. It is also freely willing to run off a cliff: it gives up optimality, and in pathological cases it also gives up completeness.

The point of A\* is to keep the `g` component — so we can't get tricked into ignoring a cheap detour — while still using `h` to focus the search. Remove either term and the algorithm degrades to something classical.

### The priority queue connection

The open set is a priority queue keyed on `f`. The operations we need are `push`, `pop-min`, and `peek-min`. The operation we'd *like* to have is `decrease-key` — when a cheaper path to an already-queued node is found, update in place instead of pushing a duplicate. Python's `heapq` does not offer it.

The [heap chapter](../heap/README.md) explains why, in a single line under ["What's *not* here: decrease-key"](../heap/README.md#whats-not-here-decrease-key): maintaining `decrease-key` requires a handle/index map that you must keep synchronized with every swap, which is more code and more bugs than it is worth. The pragmatic alternative — used by nearly every modern A\* implementation including this one — is **lazy pop**:

- When a cheaper path to `n` is found, push a new `(f', counter, n)` entry. Do not touch the old one.
- On pop, check whether the popped entry is *stale*: `best_g[n]` has improved since this entry was pushed, which we detect by comparing the `f` on the entry against `best_g[n] + h(n)` (a floating-point tolerance keeps ULP noise from biting us). Stale entries get dropped silently.

Memory cost: the heap can hold up to one duplicate per `decrease_key` event, which is `O(|E|)` in the worst case. Time cost per operation: still `O(log N)` with `N` the number of *entries in the heap*, i.e. `log(|E| + |V|) = O(log |V|)` for any graph where `|E|` is polynomial in `|V|`. Code complexity cost: much lower than an indexed heap. For production A\*, this tradeoff is an unambiguous win.

The counter in the heap tuple `(f, counter, pos)` is the other thing worth noting: when two entries have the same `f`, Python's heap would fall back to comparing `pos`, which for a `tuple[int, int]` is a silent wrong-ish tiebreaker and, worse, a **non-reproducible** one under hashing changes. `itertools.count()` gives us a FIFO tiebreaker for free and makes the benchmark numbers reproducible run-to-run.

## Benchmark

Run yourself with `make bench`. The harness generates reproducible 100×100, 300×300 and 500×500 random grids at 20% obstacle density, runs A\* with four heuristics on the same start/goal pair, takes the median of 5 runs with `time.perf_counter()`, and reports:

- `expanded`: nodes popped off the open set and relaxed
- `generated`: nodes pushed onto the open set (≥ expanded)
- `path_len`: number of cells in the returned path
- `cost`: sum of edge costs along the path
- `time_ms`: median wall clock
- `speedup`: `expanded(Dijkstra) / expanded(this heuristic)`
- `opt`: `yes` iff the returned cost equals the reference optimum (Dijkstra's)

Measured on Python 3.12 / x86-64 Linux/WSL2:

### 4-neighbour grids

```
100x100  density=0.20  seed=677796
  heuristic           expanded   generated   path_len         cost    time_ms   speedup  opt
  -----------------------------------------------------------------------------------------
  zero  (Dijkstra)        8012        8013        199      198.000      9.780      1.00x  yes
  Manhattan               4850        5196        199      198.000      7.000      1.65x  yes
  octile                  7202        7621        199      198.000     13.206      1.11x  yes
  Euclidean               7426        7508        199      198.000     10.604      1.08x  yes

300x300  density=0.20  seed=677794
  zero  (Dijkstra)       71963       71965        601      600.000     98.226      1.00x  yes
  Manhattan              46452       49748        601      600.000     75.207      1.55x  yes
  octile                 67978       71502        601      600.000    134.388      1.06x  yes
  Euclidean              69225       69462        601      600.000    112.420      1.04x  yes

500x500  density=0.20  seed=677794
  zero  (Dijkstra)      199430      199431        999      998.000    309.961      1.00x  yes
  Manhattan             128288      137066        999      998.000    232.756      1.55x  yes
  octile                190074      199974        999      998.000    433.190      1.05x  yes
  Euclidean             193118      193471        999      998.000    356.189      1.03x  yes
```

### 8-neighbour grids

```
100x100  density=0.20  seed=677796
  heuristic           expanded   generated   path_len         cost    time_ms   speedup  opt
  -----------------------------------------------------------------------------------------
  zero  (Dijkstra)        8012        8140        129      156.995     17.829      1.00x  yes
  Manhattan  (!ad)         176         458        139      162.853      0.489     45.52x   no
  octile                  2698        3896        129      156.995      8.348      2.97x  yes
  Euclidean               3792        5373        129      156.995     10.583      2.11x  yes

300x300  density=0.20  seed=677794
  zero  (Dijkstra)       71963       73146        404      484.600    177.255      1.00x  yes
  Manhattan  (!ad)         582        1400        423      495.730      1.679    123.65x   no
  octile                 28956       40346        404      484.600     97.715      2.49x  yes
  Euclidean              40003       54757        404      484.600    122.314      1.80x  yes

500x500  density=0.20  seed=677794
  zero  (Dijkstra)      199430      202751        656      797.075    565.705      1.00x  yes
  Manhattan  (!ad)         976        2434        695      819.921      3.287    204.33x   no
  octile                 73398      102384        656      797.075    281.587      2.72x  yes
  Euclidean             105459      143465        656      797.075    374.781      1.89x  yes
```

### What the numbers show

**1. Informed search is a real win.** On a 500×500 4-neighbour grid Dijkstra expands 199,430 nodes; Manhattan A\* expands 128,288 — a 1.55× reduction in graph work and a 1.33× reduction in wall time. It is the same grid and the same optimal cost (998.000). The savings are not from better constants; they are from touching fewer cells.

**2. The 4-neighbour ceiling is set by the heuristic tightness.** Manhattan is the *exact* cost-to-go on an obstacle-free 4-neighbour grid, so when obstacles are sparse A\* with Manhattan stays almost glued to the optimal corridor. Octile and Euclidean, while admissible on a 4-neighbour grid, *under-estimate* (they allow for cheaper diagonals that do not exist in this graph), so they cast a wider net and only get a 1.04–1.11× node-count reduction. The Python overhead of the extra heuristic arithmetic actually pushes their wall time above Dijkstra's — a useful warning that "admissible" is not the same as "profitable".

**3. Manhattan on 8-neighbour is a cautionary tale.** Manhattan *is not admissible* on an 8-neighbour grid: the true cost of a diagonal is `√2 ≈ 1.414`, but Manhattan charges the heuristic 2. A\* still terminates — in fact it terminates *dramatically* faster (45–204× fewer expansions) because the overestimate makes it greedier — but the path it returns is **not optimal**. The `opt=no` column shows this explicitly: 162.853 vs. the true optimum of 156.995, 495.730 vs. 484.600, 819.921 vs. 797.075. Inadmissible heuristics trade optimality for speed, and the trade is sometimes enormous.

**4. Octile is the right 8-neighbour heuristic.** On 8-neighbour grids, octile is admissible and consistent, and it is *exact* on the obstacle-free subproblem. The measured node expansions drop by 2.5–2.7× vs. Dijkstra, with optimal paths. Euclidean is admissible but looser (it permits moves at non-grid angles), so it expands more nodes. Both preserve optimality.

**5. The `nodes_generated` column is the heap traffic.** On the 500×500 8-neighbour config, octile generates 102,384 nodes but only expands 73,398 — a gap of about 29k, which represents stale lazy-pop entries and duplicates from path improvement. That gap is the cost of using a handle-free heap: it trades ~40% extra heap entries for a much simpler code path. The [heap chapter's](../heap/README.md) tradeoff argument for "just push duplicates" is visible directly in this column.

## Tradeoff table

| Algorithm              | Optimal? | Complete? | Memory          | Preproc.    | Ease | Notes                                                |
| ---------------------- | -------- | --------- | --------------- | ----------- | ---- | ---------------------------------------------------- |
| BFS                    | unit cost only | yes | O(V)            | none        | easy | Degenerates badly on weighted graphs                 |
| Dijkstra / UCS         | yes      | yes       | O(V)            | none        | easy | Uninformed — explores a ball around the start       |
| A\* + Manhattan (4-nbr)| yes      | yes       | O(V)            | none        | easy | The default for grid worlds                          |
| A\* + octile (8-nbr)   | yes      | yes       | O(V)            | none        | easy | Tightest admissible heuristic for 8-nbr grids        |
| A\* + Euclidean        | yes      | yes       | O(V)            | none        | easy | Admissible, slightly looser than octile              |
| Greedy best-first      | no       | no        | O(V)            | none        | easy | Fast, sometimes catastrophically wrong               |
| Bidirectional Dijkstra | yes      | yes       | O(V)            | none        | mid  | ~√N savings over Dijkstra on uniform graphs          |
| Bidirectional A\*      | yes      | yes       | O(V)            | none        | hard | Meeting-in-the-middle rule is subtle                |
| IDA\*                  | yes      | yes       | **O(depth)**    | none        | mid  | For memory-starved contexts; re-expands a lot        |
| Jump Point Search (JPS)| yes      | yes       | O(V)            | none        | hard | Huge constant-factor win on open grids, grid-specific |
| Contraction hierarchies| yes      | yes       | O(V+E)          | heavy       | hard | Orders of magnitude faster on road networks         |
| D\* Lite               | yes      | yes       | O(V)            | none        | hard | Incrementally repairs paths when the map changes    |

The short version: **for static 2D grid worlds, plain A\* with the tightest admissible heuristic you can compute is the right answer**. If the map is dynamic, use D\* Lite. If memory is tiny, use IDA\*. If the graph is a road network and you can afford preprocessing, use contraction hierarchies. If you are willing to lose optimality for speed on open grids, use greedy best-first or JPS.

## When NOT to use A\*

- **You can tolerate suboptimal paths.** Greedy best-first is often 10–100× faster and returns paths that are "good enough" for games and UI. The 8-neighbour Manhattan row in the benchmark is literally this tradeoff: 204× faster, about 3% longer paths. If 3% is fine, take the speedup.
- **The graph is dynamic.** A\* re-plans from scratch. For a mobile robot where the map changes every second, plain A\* is a lot of wasted work; **D\* Lite** or **lifelong planning A\*** is engineered for incremental replanning.
- **Memory is tight.** A\*'s open set can grow to `O(V)` and you also pay for `came_from`, `best_g`, and the lazy-pop duplicates on the heap. If you are on a microcontroller and all of that is too much, **IDA\*** (iterative deepening A\*) uses `O(depth)` memory at the cost of re-expanding nodes.
- **Branching factor is huge and continuous.** A\* on a dense continuous space (e.g. planning for a car in a 7-D state space with gear, steering, speed) drowns in memory. **Sampling-based planners** (RRT, RRT\*, PRM) are the usual answer there.
- **You need a non-additive cost structure.** A\*'s proof relies on `g` being a sum of non-negative edge costs. For soft-constraint planning, reward shaping, or probabilistic planning, you usually want a full MDP and value iteration / LAO\* / AO\* / MCTS.
- **Negative edge weights exist.** A\* assumes `c(n, n') ≥ 0`. With negative edges, use Bellman–Ford (no heuristic) or Johnson's algorithm.

## Example

A 10×10 grid with a wall strip in the middle. Start `S` at `(0,0)`, goal `G` at `(9,9)`, 4-neighbour moves:

```
S.........
..........
..........
..........
..######..
..######..
..........
..........
..........
.........G
```

Running A\* with Manhattan against this grid (via the `astar` module) produces an optimal path of cost 18, expanded through roughly the nodes along the left-then-down-then-right-then-down corridor around the wall, with `nodes_expanded` well under half of what Dijkstra visits on the same grid. Replace `h_manhattan` with `h_zero` and the frontier fans out symmetrically from `S`; you can observe this by rendering the `came_from` dict with `grid.render(path=...)`.

## References

- **Hart, P. E.; Nilsson, N. J.; Raphael, B.** (1968). *A Formal Basis for the Heuristic Determination of Minimum Cost Paths*. IEEE Transactions on Systems Science and Cybernetics, SSC-4(2), 100–107. — The original A\* paper. Worth reading in the original; the proof structure we use above is theirs, just modernized.
- **Hart, P. E.; Nilsson, N. J.; Raphael, B.** (1972). *Correction to "A Formal Basis for the Heuristic Determination of Minimum Cost Paths"*. SIGART Newsletter, 37, 28–29. — Fixes a subtle bug in the original proof around consistency vs. admissibility.
- **Pearl, J.** (1984). *Heuristics: Intelligent Search Strategies for Computer Problem Solving*. Addison-Wesley. — The classical monograph on informed search. Still the best source for the optimality-and-completeness theory.
- **Russell, S.; Norvig, P.** *Artificial Intelligence: A Modern Approach* (any edition), Chapter 3: Informed Search Strategies. The standard undergraduate presentation, with clean proofs.
- **Patel, A.** *Introduction to A\**. [redblobgames.com/pathfinding/a-star/introduction.html](https://www.redblobgames.com/pathfinding/a-star/introduction.html). — Still the best *visual* introduction on the internet. If you are teaching A\*, start here, then read Pearl.
- **Koenig, S.; Likhachev, M.** (2002). *D\* Lite*. AAAI 2002. — The incremental-replanning successor to A\* used in real robotics.
- **Harabor, D.; Grastien, A.** (2011). *Online Graph Pruning for Pathfinding on Grid Maps*. AAAI 2011. — Jump Point Search: the huge constant-factor optimization for A\* on uniform-cost grids.

## Build

```
make         # run tests (default target)
make test    # run unit tests
make bench   # run benchmark harness
make clean
```

All from within this directory. Requires Python 3.8+ (for dataclasses) and nothing else.
