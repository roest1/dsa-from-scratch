// graphs/src/bfs.hpp
//
// Breadth-first search on an adjacency-list graph.
//
// BFS treats the graph as unweighted: every edge is one "hop". It visits
// vertices in order of increasing hop distance from the source, and it is
// the canonical shortest-path algorithm for unweighted graphs.
//
// Result:
//   .distance[v] = min # of hops from source to v, or -1 if v is unreachable
//   .parent[v]   = the previous vertex on a shortest hop path to v,
//                  or -1 if v is the source or unreachable
//
// Complexity: O(V + E). Each vertex is enqueued at most once (guarded by
// distance == -1), and each edge is relaxed at most once from its tail.

#ifndef GRAPHS_BFS_HPP
#define GRAPHS_BFS_HPP

#include <cstdio>
#include <queue>
#include <string>
#include <vector>

#include "graph.hpp"

struct bfs_result {
    std::vector<int> distance;  // -1 if unreachable
    std::vector<int> parent;    // -1 if root or unreachable
};

inline bfs_result bfs(const graph& g, int source) {
    const std::size_t n = g.num_vertices();
    bfs_result r;
    r.distance.assign(n, -1);
    r.parent.assign(n, -1);
    if (n == 0) return r;

    r.distance[source] = 0;
    std::queue<int> q;
    q.push(source);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (const auto& [v, _w] : g.neighbors(u)) {
            if (r.distance[v] == -1) {
                r.distance[v] = r.distance[u] + 1;
                r.parent[v]   = u;
                q.push(v);
            }
        }
    }
    return r;
}

// A traced variant that prints the frontier at each BFS level. Useful for
// the visual demo; do not call in hot loops. Returns the same result as
// plain bfs().
inline bfs_result bfs_trace(const graph& g, int source) {
    const std::size_t n = g.num_vertices();
    bfs_result r;
    r.distance.assign(n, -1);
    r.parent.assign(n, -1);
    if (n == 0) return r;

    std::printf("BFS from %d:\n", source);
    r.distance[source] = 0;
    std::vector<int> frontier = {source};
    int level = 0;
    while (!frontier.empty()) {
        std::printf("  level %d: [", level);
        for (std::size_t i = 0; i < frontier.size(); ++i) {
            if (i) std::printf(", ");
            std::printf("%d", frontier[i]);
        }
        std::printf("]\n");

        std::vector<int> next;
        for (int u : frontier) {
            for (const auto& [v, _w] : g.neighbors(u)) {
                if (r.distance[v] == -1) {
                    r.distance[v] = r.distance[u] + 1;
                    r.parent[v]   = u;
                    next.push_back(v);
                }
            }
        }
        frontier = std::move(next);
        ++level;
    }
    return r;
}

#endif  // GRAPHS_BFS_HPP
