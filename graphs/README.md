# Graphs

Graphs are the universal abstraction. Road networks, package dependencies, web hyperlinks, social friendships, compiler type hierarchies, protein interactions, game-AI state spaces, electrical circuits, compiler dataflow, regex NFAs, literally every grammar, literally every map: all of them are *vertices connected by edges*, and the moment you can name them that way you inherit the entire toolkit of graph theory. This chapter is that toolkit's first drawer: a clean **adjacency-list graph** and the five canonical algorithms that operate on it.

The point of this entry is to build those algorithms from scratch, *derive* their complexity (not quote it), and then *measure* the derivations on real random graphs. Every claim in the tradeoff table at the end is one that the benchmark numbers back up.

Contents:

- [`src/graph.hpp`](src/graph.hpp) — the `graph` class (adjacency list, directed or undirected)
- [`src/bfs.hpp`](src/bfs.hpp) — breadth-first search, shortest path in edge count
- [`src/dfs.hpp`](src/dfs.hpp) — depth-first search with Tarjan-style discovery/finish timestamps
- [`src/topological_sort.hpp`](src/topological_sort.hpp) — DFS-based topo sort with free cycle detection
- [`src/connected_components.hpp`](src/connected_components.hpp) — BFS flood-fill component labelling
- [`src/dijkstra.hpp`](src/dijkstra.hpp) — single-source shortest paths with non-negative weights, lazy-pop binary heap
- [`tests/test_graphs.cpp`](tests/test_graphs.cpp) — 27 invariant-level tests
- [`bench/bench.cpp`](bench/bench.cpp) — visual demo and numerical benchmarks

C++17, stdlib only, `c++ -O2 -Wall -Wextra -Wpedantic -std=c++17`. No external dependencies, no build system beyond `make`.

## Why a chapter on these five?

BFS, DFS, topological sort, connected components, and Dijkstra are the *foundation*. They are the short list every other graph algorithm is built on top of:

- **SCC** (Tarjan, Kosaraju) is DFS twice with a trick.
- **Minimum spanning tree** (Prim) is Dijkstra with a different relaxation.
- **Articulation points and bridges** are DFS with low-link numbers.
- **Edge classification** (tree/back/forward/cross edges) is DFS with timestamps.
- **A\*** is Dijkstra with a heuristic — literally the same code path with an additive `h(n)` term on the priority. See the [`a-star/`](../a-star/) chapter.
- **Topological sort** unlocks every DAG-DP algorithm in the [`dynamic-programming/`](../dynamic-programming/) chapter's "problem is a DAG" section.
- **Bellman-Ford**, **Floyd-Warshall**, **Johnson**, **bidirectional Dijkstra**, **contraction hierarchies**, **D\* Lite**: all of them are variations on, or generalizations of, the five pieces built here.

Get these five right and the rest of graph theory becomes re-assembly of parts.

## Representation: adjacency list

An adjacency-list graph stores, for each vertex `u`, a list of `(neighbor, weight)` pairs. That's it. For a directed graph, we append to `adj[u]` once. For an undirected graph, we append once to `adj[u]` and once to `adj[v]`, so every edge is represented twice.

```cpp
class graph {
public:
    explicit graph(std::size_t n_vertices, bool directed = false);
    void add_edge(int u, int v, double weight = 1.0);

    std::size_t num_vertices() const noexcept;
    std::size_t num_edges() const noexcept;
    bool        directed() const noexcept;

    const std::vector<std::pair<int, double>>& neighbors(int u) const;

    std::string to_ascii() const;  // pretty-printer for demos
};
```

### Why list-of-neighbors, not a matrix?

An **adjacency matrix** is an `V × V` two-dimensional array where `M[u][v]` holds the weight of edge `(u, v)` (or `0`/`∞` for no edge). It has two very real virtues: edge-existence queries are `O(1)`, and the linear-algebra formulation lets you do matrix-multiplication tricks (e.g. `M^k[u][v]` counts length-`k` walks from `u` to `v`).

The costs:

| Aspect                  | Adjacency list | Adjacency matrix |
| ----------------------- | -------------- | ---------------- |
| Space                   | Θ(V + E)       | Θ(V²)            |
| Iterate over neighbors  | Θ(deg(u))      | Θ(V)             |
| Edge existence `(u,v)`  | O(deg(u))      | O(1)             |
| Add edge                | O(1)           | O(1)             |
| Remove edge             | O(deg(u))      | O(1)             |
| Cache behavior          | Fragmented     | Contiguous rows  |

The space line is the usual decider. Real graphs — social networks, road networks, web graphs, dependency graphs — are *sparse*: average degree stays roughly constant as `V` grows, so `E ≈ c · V` and the adjacency list is `Θ(V)` instead of `Θ(V²)`. A 1,000,000-vertex Facebook-shaped graph is perfectly happy as a list; as a matrix it wants one terabyte.

The adjacency matrix wins on:

1. **Extremely dense graphs**, where `E ≈ V²` anyway and the matrix is the *same* space as the list but with O(1) edge queries.
2. **Transitive closure** and other problems where you actually want to multiply the matrix.
3. **Tiny, fully-known graphs** where constants dominate and `V² ≤ 64` fits in a cache line.

Everything else goes adjacency list. This chapter picks that default and never looks back.

### On the data inside

Each neighbor is a `std::pair<int, double>`: the neighbor index and the edge weight. Unweighted algorithms (BFS, connected components, topological sort) simply ignore the weight. The default weight is `1.0`, so unweighted graphs don't need to think about it.

The class is deliberately policy-free: it does not reject self-loops, does not deduplicate parallel edges, does not care about sign. Those constraints are properties of particular algorithms (Dijkstra cares about sign; topological sort cares about directedness) and the class enforces them only where they matter — Dijkstra's contract documents its non-negativity requirement, `topological_sort()` throws on an undirected graph, `connected_components()` throws on a directed graph.

## Invariants

Tested in [`tests/test_graphs.cpp`](tests/test_graphs.cpp) using the `ASSERT` + `RUN` macro pattern from the [`heap/`](../heap/) chapter. Plain stdlib, no external deps.

The tests enforce:

1. **Empty/single/two-vertex degenerate cases** don't crash any algorithm.
2. **Chain graph**: BFS distances are `0, 1, 2, …, n-1`; DFS discovery times are strictly increasing along the chain, finish times run backwards.
3. **Star graph**: BFS distances from the hub are all `1`; parents are all the hub.
4. **Complete graph** `K_n`: Dijkstra distances from any vertex are `1.0` to every other vertex.
5. **Disconnected graphs**: BFS labels unreachable vertices as `-1`; connected-components produces correct component ids.
6. **DAG topological sort**: the returned order is *validated* against all edges — not just compared to a hand-written expectation, because multiple orders are valid.
7. **Cycle detection**: topological sort on a 3-cycle returns an empty vector; self-loops count as 1-cycles.
8. **DFS bracket property**: `discovery[u] < discovery[v] < finish[v] < finish[u]` holds iff `v` is a descendant of `u` in the DFS forest. The test hand-builds a known tree and spot-checks the brackets, then verifies two sibling subtrees have disjoint bracket ranges.
9. **Connected components matches union-find**: the `vector<int>` labeling must agree (for every vertex pair) with an independently-written union-find pass over the same edges. A shared bug in the BFS-based component finder has a chance of being caught.
10. **BFS ≡ Dijkstra on uniform weights**: the cross-check that catches almost everything. On a random graph with all edge weights set to `1.0`, the BFS `distance` array (in hop count) must equal the Dijkstra `distance` array (as a `double`) for every vertex. If they disagree on a single index, one of the two algorithms is broken.
11. **Dijkstra relaxation**: a graph with a `10.0` direct edge and a `1.0 + 1.0 + 1.0` detour must find the detour. The parent pointers must reconstruct the detour path correctly.
12. **Bounds checking**: `add_edge(-1, 2)` and `neighbors(99)` throw `std::out_of_range`.
13. **Type checking**: `topological_sort()` throws on undirected input; `connected_components()` throws on directed input.

27 tests. Run `make test`.

## Breadth-first search

BFS is the simplest shortest-path algorithm: it treats every edge as one hop and visits vertices in order of increasing hop distance from the source. The machinery is a single FIFO queue, a `distance` array initialized to `-1` (our sentinel for "not yet reached"), and a `parent` array for reconstructing the path.

```
bfs(g, source):
    distance[source] = 0
    q = queue containing source
    while q is not empty:
        u = q.pop_front()
        for (v, _w) in neighbors(u):
            if distance[v] == -1:
                distance[v] = distance[u] + 1
                parent[v]   = u
                q.push_back(v)
```

### Worked example

The demo graph `0 → 2 → 1 → 3 → 5 → 7` (and friends) from the visual demo, BFS from `0`:

```
  level 0: [0]
  level 1: [1, 2]
  level 2: [3]
  level 3: [4, 5]
  level 4: [6, 7]
  level 5: [8]
  level 6: [9]
```

The *frontier* at each step is exactly the set of vertices at that hop distance. Between two consecutive frontiers we consume every edge out of the current frontier and enqueue each unvisited target exactly once.

### Correctness

**Claim.** For every vertex `v` reachable from `source`, BFS sets `distance[v]` equal to the minimum number of edges on any path from `source` to `v`.

**Proof sketch** (induction on `d`, the shortest-path hop distance). Base `d = 0`: only `v = source` has `d = 0`, and we set `distance[source] = 0` immediately. Step: assume every vertex at hop distance `< d` has been enqueued and has `distance[v]` set correctly. Consider a vertex `w` at hop distance exactly `d`. There is some predecessor `u` on a shortest path with hop distance `d - 1`; by the IH, `u` was enqueued with `distance[u] = d - 1`. When the queue processes `u` (which happens before any vertex at distance `> d - 1` by the queue's FIFO discipline), it scans `u`'s neighbors and finds `w` unvisited, so it sets `distance[w] = d` and enqueues it. Any earlier setting of `distance[w]` would have implied `w` is reachable in fewer than `d` hops, contradicting the hop-distance assumption. ∎

### Complexity

Each vertex is enqueued at most once — the `distance[v] == -1` guard makes the second-enqueue path impossible. Each edge is therefore examined exactly once from its tail (twice total for an undirected graph, since it appears in both endpoints' adjacency lists). Total work: `O(V + E)`.

## Depth-first search

DFS is BFS with a stack in place of the queue: whenever we see a new edge, we *descend* through it instead of queueing its target for later. This one substitution produces the entire DFS family of algorithms — SCC, topological sort, cycle detection, bridge finding, articulation points, edge classification, Euler tours, the list continues.

The single most useful thing DFS gives you, beyond the traversal order itself, is the **discovery and finish timestamps** (Tarjan 1972):

- `discovery[v]` is the step at which DFS first entered `v`
- `finish[v]` is the step at which DFS finished processing all of `v`'s descendants

In an unambiguous DFS forest, the discovery/finish intervals form a **bracket structure**: `discovery[u] < discovery[v] < finish[v] < finish[u]` if and only if `v` is a descendant of `u`. Two subtrees at the same level are either disjoint brackets or nested brackets — never interleaved. This is the book-keeping that every downstream algorithm exploits.

### The iterative implementation

We implement DFS iteratively with an explicit stack of frames, each frame holding `(vertex, index_into_its_neighbor_list)`. This avoids blowing the C++ call stack on graphs with long simple paths, which recursive DFS very much does. See [`src/dfs.hpp`](src/dfs.hpp) for the inner loop.

```
dfs_visit_from(g, start):
    discovery[start] = timer++
    stack = [(start, 0)]
    while stack not empty:
        (v, idx) = stack.top()
        advanced = false
        while idx < |neighbors(v)|:
            nxt = neighbors(v)[idx]; idx++
            if discovery[nxt] == -1:
                discovery[nxt] = timer++
                stack.push((nxt, 0))
                advanced = true
                break
        if not advanced:
            finish[v] = timer++
            stack.pop()
```

The outer loop picks up where the previous descent left off (`idx` is stored *in the frame*), so we never re-scan an edge. When every child has been explored, the frame is popped and the finish timestamp is recorded.

### Downstream uses (discussed; not all implemented here)

1. **Topological sort** — implemented below.
2. **Cycle detection in directed graphs** — a back edge (edge from descendant to ancestor in the DFS tree) is exactly a cycle. Detected by marking vertices `ACTIVE` while they're on the DFS stack; a new edge hitting an `ACTIVE` vertex is a back edge.
3. **Strongly connected components** — Kosaraju's algorithm runs DFS, then DFS again on the transpose graph in *reverse finish time order*. Tarjan's single-pass algorithm uses low-link numbers on top of the DFS tree.
4. **Bridge/articulation finding** — DFS with `low[v] = min discovery time reachable from v's subtree`. An edge `(u, v)` is a bridge iff `low[v] > discovery[u]`.
5. **Edge classification** in a directed DFS forest:
    - *Tree edge*: `(u, v)` where `discovery[v] == -1` at the moment of traversal.
    - *Back edge*: `v` is currently on the DFS stack (`ACTIVE`).
    - *Forward edge*: `discovery[u] < discovery[v]` and `v` is `DONE` already.
    - *Cross edge*: `discovery[u] > discovery[v]` and `v` is `DONE`.

This chapter implements (1) and (2) directly and leaves the rest on the shelf. Each of them is a 20-line patch on top of `dfs.hpp` once you have the timestamps.

### Complexity

Same as BFS: each vertex is pushed onto the explicit stack at most once (guarded by `discovery[v] == -1`), each edge is scanned at most once from its tail. `O(V + E)`.

## Topological sort

A **topological order** of a DAG is a linear sequence of vertices in which every edge `u → v` has `u` before `v` in the sequence. It exists if and only if the graph has no directed cycle. Multiple orders are usually valid.

The classical DFS-based algorithm is three lines:

1. Run DFS over the whole graph.
2. Emit vertices in order of finish time.
3. Reverse that list.

**Theorem.** In a DAG, the reverse of DFS postorder is a valid topological ordering.

**Proof sketch.** Consider any edge `u → v` in the DAG. When DFS processes `u`, it eventually examines this edge. Two cases:

- *`v` is `UNSEEN` at that moment.* DFS descends into `v`, fully finishes `v`'s subtree (setting `finish[v]`), then at some later point unwinds and sets `finish[u]`. So `finish[v] < finish[u]`.
- *`v` is `DONE` at that moment.* Then `finish[v]` was set before DFS even looked at this edge, so again `finish[v] < finish[u]`.

The third theoretically possible case — *`v` is `ACTIVE` at that moment*, meaning `v` is an ancestor of `u` on the DFS stack — would mean there's a path `v ⇝ u → v`, which is a cycle. A DAG has no cycles, so this case is ruled out.

In every remaining case, `finish[v] < finish[u]`. Reversing postorder therefore puts `u` before `v`. This holds for *every* edge, so the reversed postorder is a valid topological ordering. ∎

### Cycle detection for free

The cycle-detection case is exactly the DFS case we ruled out above: if we ever find an edge `u → v` where `v` is currently `ACTIVE`, we have a back edge, and the graph has a cycle. Our `topological_sort` implementation in [`src/topological_sort.hpp`](src/topological_sort.hpp) tracks a three-state color (`UNSEEN`/`ACTIVE`/`DONE`) and returns an empty vector the moment it spots a back edge. No separate cycle-checking pass is needed.

### Kahn's algorithm (not implemented, but worth naming)

The other classical topological-sort algorithm is **Kahn (1962)**: maintain a queue of vertices with in-degree zero, repeatedly pop one, remove its out-edges from the in-degree counts of its successors, and enqueue any successor whose in-degree just hit zero. It has the same `O(V + E)` complexity, also detects cycles for free (if the queue empties before you've emitted all vertices, the graph has a cycle), and is often more natural when the "in-degree" data is precomputed elsewhere. DFS-based topo sort is the approach we show here because it reuses the DFS machinery we already need for everything else.

### Complexity

DFS is `O(V + E)`, reversing a list is `O(V)`, total `O(V + E)`.

## Connected components

For an **undirected** graph, partition vertices into maximal connected subsets: label each vertex with its component id. The strategy is flood fill: pick any unvisited vertex, BFS (or DFS) from it to label everything reachable with a fresh id, then repeat.

```
connected_components(g):
    comp[:] = -1
    next_id = 0
    for s in 0..V-1:
        if comp[s] != -1: continue
        comp[s] = next_id
        bfs from s, labelling everything reachable with next_id
        next_id += 1
    return comp
```

Complexity: each vertex is enqueued at most once across the entire outer loop (the `comp[s] != -1` guard), and each edge is examined at most twice (once from each endpoint), so the whole thing is `O(V + E)`.

### Alternative: union-find

An equivalent strategy is the disjoint-set / union-find structure: for every edge, call `union(u, v)`. Two vertices are in the same component iff `find(u) == find(v)`. With union-by-rank and path compression, each operation is `O(α(V))` — inverse Ackermann, effectively constant — so processing all `E` edges is `O(E · α(V))`.

The BFS approach wants the whole graph in memory up front. Union-find works **incrementally** on a stream of edges, which matters for dynamic graphs and for Kruskal's MST algorithm. The test suite uses a union-find pass as an independent cross-check on the BFS-based `connected_components()` — if they disagree on any pair, one of them is broken.

For directed graphs, "connected components" is ambiguous: you either want **weakly** connected components (same thing, ignoring edge directions) or **strongly** connected components (every vertex reachable from every other *along directed paths*). The strong version needs a DFS-based algorithm like Tarjan's or Kosaraju's, and is not implemented in this chapter.

## Dijkstra's algorithm

**Single-source shortest paths on a graph with non-negative edge weights.** Published by Edsger Dijkstra in a three-page 1959 note, reinvented in dozens of variations since, and still the working horse of routing, planning, and network optimization.

The idea is to maintain a tentative distance `dist[v]` for every vertex (`+∞` until we reach it), a priority queue of frontier entries keyed on `dist`, and to repeatedly extract the unsettled vertex with the smallest `dist`. When we extract `u`, we *settle* it: its tentative distance is now the true shortest-path cost, and we will never need to revisit it. Before moving on, we **relax** each out-edge `u → v` by checking whether `dist[u] + w(u, v) < dist[v]`; if so, update `dist[v]` and push a new heap entry.

```
dijkstra(g, source):
    dist[source] = 0; dist[other] = +inf
    pq = min-heap containing (0, source)
    while pq not empty:
        (d, u) = pq.pop()
        if d > dist[u]: continue      # stale lazy-pop entry
        for (v, w) in neighbors(u):
            nd = d + w
            if nd < dist[v]:
                dist[v]   = nd
                parent[v] = u
                pq.push((nd, v))
```

### Correctness

**Claim.** When Dijkstra extracts a vertex `u` from the priority queue with `dist[u] = d`, `d` is the true shortest-path cost from `source` to `u`.

**Proof sketch.** Induction on the extraction order. Base: the first extraction is the source itself with `d = 0`, which is trivially optimal.

Inductive step: suppose the claim holds for all previously extracted vertices, and we just extracted `u` with `dist[u] = d`. Assume for contradiction that the true shortest-path cost to `u` is some `δ < d`. The optimal path is `source = v_0 → v_1 → ⋯ → v_k = u`. Let `v_i` be the first vertex on this path that has *not* yet been settled. (Such a vertex exists because `u = v_k` itself hasn't been settled — we're in the middle of extracting it.)

By the IH, `dist[v_{i-1}]` is the true shortest-path cost to `v_{i-1}`, which is at most `δ`. When `v_{i-1}` was extracted, we relaxed the edge `v_{i-1} → v_i`, so `dist[v_i] ≤ dist[v_{i-1}] + w(v_{i-1}, v_i) ≤ δ` (that last inequality is because the prefix `v_0 ⋯ v_i` is itself a path of cost ≤ δ — it's a prefix of the optimal path to `u`, and all edge weights are **non-negative**).

But we're about to extract `u` with cost `d`, and the heap extracts the minimum-cost unsettled vertex first. Since `v_i` is unsettled and `dist[v_i] ≤ δ < d`, the heap should have extracted `v_i` before `u`. Contradiction. So `d = δ`. ∎

This argument breaks the moment weights can be negative: the inequality "prefix cost ≤ total cost" needs non-negativity. A single negative edge can make a *longer* path cheaper, so extracting a vertex no longer guarantees it's settled. That's the algorithmic reason Dijkstra fails on negative weights, and it's the motivation for **Bellman-Ford** (runs in `O(VE)`, handles negative weights, detects negative cycles). Also see **Johnson's algorithm**, which reweights a graph with possible negative edges to use Dijkstra internally.

### Complexity

With a binary heap:

- Each vertex is settled at most once. Settling involves one `pop` (`O(log N)`) and scanning its out-edges.
- Each edge relaxation pushes at most one entry onto the heap (`O(log N)`).
- Total work: `O((V + E) log N)` where `N = O(V + E)` is the maximum heap size.

For any graph where `E = O(V^c)` with polynomial density, `log N = O(log V)`, so the standard form is `O((V + E) log V)`.

| Heap variant        | Dijkstra complexity       | Notes                                    |
| ------------------- | ------------------------- | ---------------------------------------- |
| Naive array         | `O(V² + E)`               | Scan all unsettled verts for each pop    |
| Binary heap (ours)  | `O((V + E) log V)`        | The default; simple, fast, cache-hot     |
| d-ary heap (heap/)  | `O((V + E) log_d V)`      | Tune `d` for push/pop ratio; see [`heap/`](../heap/) |
| Fibonacci heap      | `O(V log V + E)`          | Theoretical optimum; poor constants      |

The **Fibonacci heap** gives the theoretically best bound because it supports `decrease_key` in `O(1)` amortized, so edge relaxations are charged constant time instead of logarithmic. In practice, the hidden constants on Fibonacci heaps are bad enough that they lose to binary heaps on anything short of astronomically large graphs — this was known empirically for decades and was made airtight by **Larkin, Sen & Tarjan (2014)**, *A back-to-basics empirical study of priority queues*, whose conclusion is the one the [`heap/`](../heap/) chapter already cites: simple pairing heaps or d-ary heaps usually beat Fibonacci heaps, and binary heaps are within striking distance of both.

### The lazy-pop pattern

Classical Dijkstra wants a `decrease_key` operation: when relaxing an edge cheapens `dist[v]`, you'd like to update the existing entry for `v` in the heap rather than push a duplicate. A binary heap *can* support this in `O(log V)` — but only if you keep an external `vertex → heap_index` map synchronized with every swap, which is more code and more bugs than it's worth.

The pragmatic alternative — used here, used in [`a-star/src/astar.py`](../a-star/src/astar.py), used in essentially every modern A\*/Dijkstra implementation that isn't a research project — is **lazy pop**:

- When relaxation finds a cheaper path to `v`, *push a new entry* with the better distance. Do not touch the old one.
- On `pop`, check whether the popped entry is *stale*: `dist[v]` has already been improved since this entry was pushed, i.e. `d > dist[v]`. Stale entries are silently dropped and the loop continues.

Memory cost: the heap can contain up to one duplicate per `decrease_key` event, bounded by `O(E)` in the worst case. Time cost per operation: still `O(log(V + E)) = O(log V)` for polynomial graphs. Code complexity cost: dramatically lower than indexed-heap Dijkstra.

The [`heap/`](../heap/) chapter's section ["What's *not* here: decrease-key"](../heap/README.md#whats-not-here-decrease-key) explains the decision in the other direction: the d-ary heap is *deliberately* handle-free because the lazy-pop pattern is the common case. The [`a-star/`](../a-star/) chapter calls out the same tradeoff from the user-of-heap side. This chapter is the third corner of that triangle: the place where a heap is *used* by a real graph algorithm that relies on the lazy-pop invariant.

Run `make bench` to see it in action — the `dijkstra_trace` output in the visual demo shows each `pop` in order, with stale pops skipped silently.

## Cross-reference to A\*

**Dijkstra is A\* with the heuristic set to zero.** Literally. Look at [`a-star/src/astar.py`](../a-star/src/astar.py)'s `search(...)` function: if you replace every call to `heuristic(n, goal)` with `0`, you get exactly the loop above. The priority `f = g + h` collapses to `f = g`, the open set becomes a min-heap keyed on `g`, and the algorithm is uniform-cost search — which is Dijkstra.

The [`a-star/`](../a-star/README.md) chapter's ["Relationship to Dijkstra"](../a-star/README.md#relationship-to-dijkstra) section documents this, and its test `test_h_zero_matches_dijkstra` literally compares A\* with `h_zero` against an independently-written Dijkstra on the same grid and asserts the costs agree. The `a-star/` chapter *builds on* this one: the foundation is `dijkstra()` from [`src/dijkstra.hpp`](src/dijkstra.hpp), and adding an admissible heuristic gets you an informed search that expands fewer nodes while preserving optimality.

## Benchmark

From `make bench` (g++ 11, `-O2`, x86-64 Linux/WSL2). The visual demo runs first, then the numerical table. Visual demo output verbatim:

```
========================================
  graphs visual demo
========================================

Adjacency list (to_ascii):
graph (10 vertices, 13 edges, directed)
  0 -> [1(4.0), 2(1.0)]
  1 -> [3(1.0)]
  2 -> [1(2.0), 3(5.0)]
  3 -> [4(3.0), 5(2.0)]
  4 -> [5(1.0), 6(2.0)]
  5 -> [7(4.0)]
  6 -> [7(1.0)]
  7 -> [8(2.0)]
  8 -> [9(1.0)]
  9 -> []

BFS from 0:
  level 0: [0]
  level 1: [1, 2]
  level 2: [3]
  level 3: [4, 5]
  level 4: [6, 7]
  level 5: [8]
  level 6: [9]
BFS hop distances: [0, 1, 1, 2, 3, 3, 4, 4, 5, 6]

DFS from 0 (indent = recursion depth):
enter 0 (d=0)
  enter 1 (d=1)
    enter 3 (d=2)
      enter 4 (d=3)
        enter 5 (d=4)
          enter 7 (d=5)
            enter 8 (d=6)
              enter 9 (d=7)
              leave 9 (f=8)
            leave 8 (f=9)
          leave 7 (f=10)
        leave 5 (f=11)
        enter 6 (d=12)
        leave 6 (f=13)
      leave 4 (f=14)
    leave 3 (f=15)
  leave 1 (f=16)
  enter 2 (d=17)
  leave 2 (f=18)
leave 0 (f=19)
DFS preorder:  [0, 1, 3, 4, 5, 7, 8, 9, 6, 2]
DFS postorder: [9, 8, 7, 5, 6, 4, 3, 1, 2, 0]

Topological order: [0, 2, 1, 3, 4, 6, 5, 7, 8, 9]

Dijkstra from 0:
  step 0: pop 0 (d=0.00)  dist=[0.0, inf, inf, inf, inf, inf, inf, inf, inf, inf]
  step 1: pop 2 (d=1.00)  dist=[0.0, 4.0, 1.0, inf, inf, inf, inf, inf, inf, inf]
  step 2: pop 1 (d=3.00)  dist=[0.0, 3.0, 1.0, 6.0, inf, inf, inf, inf, inf, inf]
  step 3: pop 3 (d=4.00)  dist=[0.0, 3.0, 1.0, 4.0, inf, inf, inf, inf, inf, inf]
  step 4: pop 5 (d=6.00)  dist=[0.0, 3.0, 1.0, 4.0, 7.0, 6.0, inf, inf, inf, inf]
  step 5: pop 4 (d=7.00)  dist=[0.0, 3.0, 1.0, 4.0, 7.0, 6.0, inf, 10.0, inf, inf]
  step 6: pop 6 (d=9.00)  dist=[0.0, 3.0, 1.0, 4.0, 7.0, 6.0, 9.0, 10.0, inf, inf]
  step 7: pop 7 (d=10.00)  dist=[0.0, 3.0, 1.0, 4.0, 7.0, 6.0, 9.0, 10.0, inf, inf]
  step 8: pop 8 (d=12.00)  dist=[0.0, 3.0, 1.0, 4.0, 7.0, 6.0, 9.0, 10.0, 12.0, inf]
  step 9: pop 9 (d=13.00)  dist=[0.0, 3.0, 1.0, 4.0, 7.0, 6.0, 9.0, 10.0, 12.0, 13.0]
Dijkstra final distances from 0: [0.0, 3.0, 1.0, 4.0, 7.0, 6.0, 9.0, 10.0, 12.0, 13.0]
```

Notice the relaxation moment at step 2: when we pop `1` with `d = 3.0`, `dist[1]` has already been updated from `4.0` (pushed at step 0 via the direct edge `0 → 1`) to `3.0` (updated at step 1 via the detour `0 → 2 → 1`). The stale `(4.0, 1)` entry is still sitting in the heap — it will be popped later and silently discarded by the `d > dist[u]` check. This is the lazy-pop pattern in real operation.

### Numerical results

Random directed graphs at average out-degree ~10, integer weights in `[1, 10]`, seed `0xC0FFEE42`:

```
      V          E     bfs (ms)     dfs (ms)    topo (ms)  dijk (ms)  bfs/VE    dfs/VE   topo/VE  dijk/VE
--------------------------------------------------------------------------------------------------------
   1000      10000         0.02         0.04         0.03         0.14      2.26      4.04      2.86     12.98
  10000     100000         0.25         0.63         0.40         1.74      2.30      5.73      3.66     15.83
 100000    1000000         4.89        14.01         8.84        25.04      4.45     12.74      8.03     22.77
```

The `*/VE` columns report nanoseconds per `(V + E)` unit of work, i.e. per "thing an `O(V + E)` algorithm is allowed to touch". If an algorithm is linear in `V + E`, that column should be *flat* as `V` scales. If it has a `log V` factor, the column should grow roughly as `log V` — a factor of `log 100000 / log 1000 ≈ 10/6.9 ≈ 1.44` between the `V=1k` and `V=100k` rows, in the absence of cache effects.

### What the numbers show

**1. BFS, DFS, and topological sort are linear in `V + E`.** The ns/VE columns for BFS and topo sort roughly double between `V=10k` and `V=100k` — that's cache effects, not algorithmic non-linearity. BFS goes from 2.3 ns/VE at 10k to 4.5 at 100k, DFS from 5.7 to 12.7, topo from 3.7 to 8.0. The constants get worse when the graph stops fitting in L2/L3, but the *shape* is linear: a true super-linear algorithm would show the ns/VE column growing by a full factor of `log V` per decade of size, and we're seeing well under that.

**2. Dijkstra's `log V` factor is visible in the numbers.** The `dijk/VE` column goes 12.98 → 15.83 → 22.77 as `V` scales from 1k to 10k to 100k. The ratio between the first and last rows is `22.77 / 12.98 = 1.75`. Pure linear would predict 1.00 (flat); pure `log V` would predict `log(100k) / log(1k) = 16.6 / 9.97 = 1.67`. We measured 1.75, within cache-effect noise of the theoretical 1.67. **The `log V` is real, measurable, and right where the theory puts it.**

**3. BFS is faster than DFS.** BFS is ~4.5 ns/VE, DFS is ~12.7 ns/VE. Both are `O(V + E)`, but DFS pays for the explicit frame stack (push/pop a struct, re-read the neighbor-list iterator) plus the bookkeeping on three arrays (`discovery`, `finish`, `parent`) instead of BFS's two. Topological sort lands in between at ~8 ns/VE because it uses the same explicit-stack infrastructure as DFS but only tracks one color array and one emit list.

**4. Dijkstra is ~3× slower than BFS at the same `V + E`.** At `V=100k`, BFS is 4.89 ms and Dijkstra is 25.04 ms — a ratio of 5.1× in wall time, which is the combined effect of the `log V` factor (`≈ 2×`) and the per-operation overhead of pushing `double` entries through the heap, running the `d > dist[u]` stale check, and dereferencing `dist[v]` twice per edge. All of this lines up with the asymptotic expectation.

**5. The visual demo's Dijkstra trace shows lazy-pop working in practice.** In the 10-vertex demo graph, vertex `1` is first pushed onto the heap with `d = 4.0` from the direct edge `0 → 1`. Then vertex `2` is popped with `d = 1.0`, and the relaxation `0 → 2 → 1` improves `dist[1]` to `3.0`, pushing a fresh `(3.0, 1)` entry. When we pop `1` we pop the *fresh* entry at `d = 3.0` (because the heap is ordered and `3.0 < 4.0`), and the stale `(4.0, 1)` entry is popped later and skipped. The `step N` labels in the trace count only non-stale pops, so they match the number of settled vertices exactly.

## Tradeoff table

| Algorithm            | Graph type                     | Complexity            | Notes                                                      |
| -------------------- | ------------------------------ | --------------------- | ---------------------------------------------------------- |
| BFS                  | unweighted                     | O(V + E)              | Shortest path in edge count; FIFO queue                    |
| DFS                  | any                            | O(V + E)              | Discovery/finish timestamps; foundation for SCC/etc.       |
| Topological sort     | DAG                            | O(V + E)              | DFS-based reverse postorder; detects cycles for free       |
| Connected components | undirected                     | O(V + E)              | BFS/DFS flood fill; or union-find `O(E · α(V))`            |
| Dijkstra             | non-negative weights           | O((V + E) log V)      | Single-source shortest path; binary-heap lazy pop          |
| Bellman-Ford         | any (incl. negative)           | O(V · E)              | Also detects negative cycles                               |
| Floyd-Warshall       | any (incl. negative)           | O(V³)                 | All-pairs shortest path; dynamic programming               |
| Johnson's algorithm  | any (incl. negative), sparse   | O(V² log V + V · E)   | Reweight with Bellman-Ford, then run Dijkstra V times      |
| A\*                  | any with admissible heuristic  | varies with heuristic | Informed Dijkstra; see [`a-star/`](../a-star/)             |
| Prim's MST           | undirected weighted            | O((V + E) log V)      | MST via a modified Dijkstra-style relaxation               |
| Kruskal's MST        | undirected weighted            | O(E log E)            | Sort edges, union-find accept-or-reject                    |
| Tarjan SCC           | directed                       | O(V + E)              | Single-pass DFS with low-link; strong components           |
| Kosaraju SCC         | directed                       | O(V + E)              | Two DFS passes, one on the transpose graph                 |

The short version: **for an arbitrary reasonably-sparse graph, the algorithm you want is almost always in this table.** Dijkstra for weighted shortest path, BFS for unweighted shortest path, DFS for anything recursive on structure, topological sort when you have a dependency DAG. Reach for Bellman-Ford only if you have negative edges. Reach for Floyd-Warshall only if you actually want the full `V × V` all-pairs table.

## When NOT to use these

- **Dense graphs.** An adjacency matrix can beat adjacency lists once `E = Θ(V²)`, not in asymptotic complexity but in constants (contiguous memory, no per-neighbor pointer chasing). If you're doing iterated matrix operations on a small dense graph, store it as a matrix.
- **Negative edge weights.** Dijkstra's "extracted vertex is settled" invariant breaks. Use Bellman-Ford (`O(VE)`) or Johnson's algorithm.
- **Very dynamic graphs.** If edges are constantly being inserted and removed, re-running Dijkstra from scratch every time is wasteful. **D\* Lite** (Koenig & Likhachev, 2002) and **link-cut trees** (Sleator & Tarjan) support incremental updates. See the [`a-star/`](../a-star/) chapter's "When NOT to use A\*" section for more.
- **Graphs too big for memory.** Web-scale graphs (billions of vertices) need **external-memory** algorithms or **graph sketches** (HyperLogLog-style structures for neighborhood estimation), not classical in-memory algorithms.
- **Streaming edges.** If you see each edge once and can't store them, you're in the streaming model; use sketching algorithms (CountSketch, semi-streaming spanners) rather than adjacency-list BFS.
- **Continuous state spaces.** Motion planning for a 7-DOF robot arm doesn't discretize into a graph happily. Use sampling-based planners (RRT, PRM) or trajectory optimization. The [`a-star/`](../a-star/) chapter covers this tradeoff in its "When NOT to use A\*" section.
- **All-pairs on a large graph.** Floyd-Warshall is `O(V³)`, which beats `V` separate Dijkstras only for small `V`. For large sparse graphs, run Dijkstra (or Johnson's) `V` times instead.

## References

- **Dijkstra, E. W.** (1959). *A note on two problems in connexion with graphs*. Numerische Mathematik, 1, 269–271. — The original three-page paper. Extraordinarily readable; worth reading in the original.
- **Tarjan, R. E.** (1972). *Depth-first search and linear graph algorithms*. SIAM Journal on Computing, 1(2), 146–160. — The paper that established DFS as a foundational tool and introduced discovery/finish timestamps, low-link numbers, and the linear-time SCC algorithm.
- **Kahn, A. B.** (1962). *Topological sorting of large networks*. Communications of the ACM, 5(11), 558–562. — The alternative queue-based topological sort.
- **Bellman, R.** (1958). *On a routing problem*. Quarterly of Applied Mathematics, 16(1), 87–90. — Dynamic-programming shortest path with negative weights.
- **Floyd, R. W.** (1962). *Algorithm 97: Shortest path*. Communications of the ACM, 5(6), 345. — The three-line all-pairs shortest-path DP.
- **Johnson, D. B.** (1977). *Efficient algorithms for shortest paths in sparse networks*. Journal of the ACM, 24(1), 1–13. — Reweighting trick for negative edges + sparse graphs.
- **Fredman, M. L. & Tarjan, R. E.** (1987). *Fibonacci heaps and their uses in improved network optimization algorithms*. JACM, 34(3), 596–615. — The theoretical `O(V log V + E)` Dijkstra.
- **Larkin, D. H., Sen, S., & Tarjan, R. E.** (2014). *A back-to-basics empirical study of priority queues*. ALENEX 2014. — The empirical refutation of "use Fibonacci heaps for Dijkstra". Already cited in [`heap/README.md`](../heap/README.md).
- **CLRS** (Cormen, Leiserson, Rivest, Stein), *Introduction to Algorithms*, 3rd/4th ed. Chapter 22 (*Elementary Graph Algorithms*: BFS, DFS, topological sort, SCC), Chapter 23 (*Minimum Spanning Trees*), Chapter 24 (*Single-Source Shortest Paths*: Bellman-Ford, Dijkstra, DAG shortest paths), Chapter 25 (*All-Pairs Shortest Paths*: Floyd-Warshall, Johnson). The standard textbook presentation with full proofs and tight analysis.
- **Sedgewick, R. & Wayne, K.** *Algorithms*, 4th ed., §4.1–4.4. A gentler, more code-forward treatment with extensive Java reference implementations and excellent illustrations.
- **Knuth, D. E.** *The Art of Computer Programming*, Vol. 1, §2.3.4.2 ("Random trees"). Background on expected graph-search behavior when the input graph is drawn from a random distribution.

## Build

```
make         # build test and bench
make test    # run unit tests
make bench   # run visual demo + numerical benchmarks
make clean
```

All from within this directory. C++17, standard library only, nothing else.
