// graphs/src/topological_sort.hpp
//
// Topological sort of a directed graph via DFS finish times.
//
// Theorem: in a DAG, the reverse of DFS postorder is a valid topological
// ordering. Proof sketch: when DFS finishes a vertex v, all of v's
// descendants have already finished, so they come before v in postorder.
// Reversing postorder puts v before all its descendants, which is exactly
// the topo-order condition "u before v whenever u -> v".
//
// Cycle detection falls out for free. As we run DFS, a vertex is in one of
// three states: UNSEEN (not yet discovered), ACTIVE (on the DFS stack, i.e.
// discovery set but finish not yet), or DONE (finish set). If we ever find
// an edge u -> v where v is ACTIVE, we have found a back edge, which in a
// directed graph is a cycle. We abort and return an empty vector.
//
// Requires a directed graph (throws otherwise). Complexity: O(V + E).

#ifndef GRAPHS_TOPOLOGICAL_SORT_HPP
#define GRAPHS_TOPOLOGICAL_SORT_HPP

#include <algorithm>
#include <stdexcept>
#include <vector>

#include "graph.hpp"

inline std::vector<int> topological_sort(const graph& g) {
    if (!g.directed()) {
        throw std::invalid_argument(
            "topological_sort: graph must be directed");
    }

    const std::size_t n = g.num_vertices();
    enum state : unsigned char { UNSEEN = 0, ACTIVE = 1, DONE = 2 };
    std::vector<unsigned char> color(n, UNSEEN);
    std::vector<int>           order;  // postorder
    order.reserve(n);

    struct frame {
        int         v;
        std::size_t idx;
    };
    std::vector<frame> stack;

    for (std::size_t s = 0; s < n; ++s) {
        if (color[s] != UNSEEN) continue;
        color[s] = ACTIVE;
        stack.push_back({static_cast<int>(s), 0});

        while (!stack.empty()) {
            frame&      f   = stack.back();
            const auto& adj = g.neighbors(f.v);
            bool        descended = false;
            while (f.idx < adj.size()) {
                int nxt = adj[f.idx].first;
                ++f.idx;
                unsigned char c = color[nxt];
                if (c == UNSEEN) {
                    color[nxt] = ACTIVE;
                    stack.push_back({nxt, 0});
                    descended = true;
                    break;
                } else if (c == ACTIVE) {
                    // Back edge to an ancestor in the DFS stack: cycle.
                    return {};
                }
                // c == DONE: cross edge or forward edge; safe, skip.
            }
            if (!descended) {
                color[f.v] = DONE;
                order.push_back(f.v);
                stack.pop_back();
            }
        }
    }

    // Reverse postorder.
    std::reverse(order.begin(), order.end());
    return order;
}

#endif  // GRAPHS_TOPOLOGICAL_SORT_HPP
