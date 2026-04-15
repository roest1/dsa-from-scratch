// graphs/src/dijkstra.hpp
//
// Dijkstra's single-source shortest paths, non-negative edge weights.
//
// This is the canonical binary-heap implementation using std::priority_queue
// as a min-heap (via std::greater comparator on (distance, vertex) pairs).
// We use the **lazy-deletion** pattern: when we find a shorter path to a
// vertex already on the heap, we push a *new* entry rather than decrease-key
// the old one, and on pop we skip any entry whose distance is stale. This
// is the exact scheme used in the a-star/ chapter's astar.py -- see the
// heap/ chapter's "What's not here: decrease-key" section for the rationale.
//
// Result:
//   .distance[v] = shortest-path cost from source to v, or +infinity if
//                  v is unreachable.
//   .parent[v]   = the previous vertex on a shortest path to v, or -1 if
//                  v is the source or unreachable.
//
// Complexity with a binary heap: O((V + E) log V). Each edge can push at
// most one entry, so the heap holds O(V + E) items; each heap op is
// O(log(V + E)) = O(log V) for polynomially-dense graphs. See the chapter
// README for the Fibonacci-heap and naive-array alternatives.
//
// Negative edges break the correctness invariant ("the popped vertex is
// settled"), and this implementation's result on such input is undefined.
// Use Bellman-Ford for negative edges; see the tradeoff table in the README.

#ifndef GRAPHS_DIJKSTRA_HPP
#define GRAPHS_DIJKSTRA_HPP

#include <cstdio>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

#include "graph.hpp"

struct dijkstra_result {
    std::vector<double> distance;  // +infinity if unreachable
    std::vector<int>    parent;    // -1 if source or unreachable
};

inline constexpr double DIJKSTRA_INF = std::numeric_limits<double>::infinity();

inline dijkstra_result dijkstra(const graph& g, int source) {
    const std::size_t n = g.num_vertices();
    dijkstra_result   r;
    r.distance.assign(n, DIJKSTRA_INF);
    r.parent.assign(n, -1);
    if (n == 0) return r;

    using entry = std::pair<double, int>;  // (distance, vertex)
    std::priority_queue<entry, std::vector<entry>, std::greater<entry>> pq;

    r.distance[source] = 0.0;
    pq.emplace(0.0, source);

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();
        // Lazy-delete stale entries: if we've already found a shorter path
        // to u than the one this heap entry represents, discard it.
        if (d > r.distance[u]) continue;
        for (const auto& [v, w] : g.neighbors(u)) {
            const double nd = d + w;
            if (nd < r.distance[v]) {
                r.distance[v] = nd;
                r.parent[v]   = u;
                pq.emplace(nd, v);
            }
        }
    }
    return r;
}

// Traced variant: prints each pop and its effect on the distance array.
// Useful for the visual demo only.
inline dijkstra_result dijkstra_trace(const graph& g, int source) {
    const std::size_t n = g.num_vertices();
    dijkstra_result   r;
    r.distance.assign(n, DIJKSTRA_INF);
    r.parent.assign(n, -1);
    if (n == 0) return r;

    using entry = std::pair<double, int>;
    std::priority_queue<entry, std::vector<entry>, std::greater<entry>> pq;

    r.distance[source] = 0.0;
    pq.emplace(0.0, source);

    std::printf("Dijkstra from %d:\n", source);
    std::vector<char> settled(n, 0);
    int step = 0;

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();
        if (d > r.distance[u]) continue;  // stale
        if (settled[u]) continue;          // already-finalized (extra guard)
        settled[u] = 1;

        std::printf("  step %d: pop %d (d=%.2f)  dist=[", step++, u, d);
        for (std::size_t i = 0; i < n; ++i) {
            if (i) std::printf(", ");
            if (r.distance[i] == DIJKSTRA_INF) std::printf("inf");
            else std::printf("%.1f", r.distance[i]);
        }
        std::printf("]\n");

        for (const auto& [v, w] : g.neighbors(u)) {
            const double nd = d + w;
            if (nd < r.distance[v]) {
                r.distance[v] = nd;
                r.parent[v]   = u;
                pq.emplace(nd, v);
            }
        }
    }
    return r;
}

#endif  // GRAPHS_DIJKSTRA_HPP
