// graphs/src/connected_components.hpp
//
// Connected components of an undirected graph via BFS flood fill.
//
// Returns a vector `comp` of size V with comp[v] = id of v's component,
// numbered 0, 1, 2, ... in the order the components are discovered.
//
// For directed graphs this is *not* the right primitive: you want either
// weakly connected components (run this on the underlying undirected graph)
// or strongly connected components (Tarjan or Kosaraju). We enforce
// undirectedness to keep the contract honest.
//
// Complexity: O(V + E). Alternative: incremental union-find, which does the
// same work in amortized near-constant time per edge and naturally handles
// streaming edge insertions -- see the chapter README.

#ifndef GRAPHS_CONNECTED_COMPONENTS_HPP
#define GRAPHS_CONNECTED_COMPONENTS_HPP

#include <queue>
#include <stdexcept>
#include <vector>

#include "graph.hpp"

inline std::vector<int> connected_components(const graph& g) {
    if (g.directed()) {
        throw std::invalid_argument(
            "connected_components: graph must be undirected");
    }
    const std::size_t n = g.num_vertices();
    std::vector<int>  comp(n, -1);
    int               next_id = 0;
    std::queue<int>   q;

    for (std::size_t s = 0; s < n; ++s) {
        if (comp[s] != -1) continue;
        comp[s] = next_id;
        q.push(static_cast<int>(s));
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (const auto& [v, _w] : g.neighbors(u)) {
                if (comp[v] == -1) {
                    comp[v] = next_id;
                    q.push(v);
                }
            }
        }
        ++next_id;
    }
    return comp;
}

#endif  // GRAPHS_CONNECTED_COMPONENTS_HPP
