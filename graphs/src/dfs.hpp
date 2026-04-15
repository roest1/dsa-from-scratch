// graphs/src/dfs.hpp
//
// Depth-first search with Tarjan-style discovery / finish timestamps.
//
// DFS is the foundation for topological sort, strongly-connected components,
// bridge/articulation finding, edge classification (tree / back / forward /
// cross), and cycle detection in directed graphs. We therefore expose not
// just the visit order but the full timestamp machinery.
//
// An iterative implementation (explicit stack of "position in neighbor
// list") is used rather than recursive DFS, so that the benchmark can
// throw 100k-vertex graphs at it without blowing up the C++ call stack.
//
// Result:
//   .preorder     = vertices in the order they were first discovered
//   .postorder    = vertices in the order DFS finished with them
//                   (children fully processed)
//   .discovery[v] = the "time" at which v was first discovered
//   .finish[v]    = the "time" at which v's subtree was fully explored
//   .parent[v]    = the vertex from which DFS discovered v (or -1 for roots)
//
// In a connected graph, a discovery / finish timestamp forms a balanced
// bracket structure: discovery[u] < discovery[v] < finish[v] < finish[u]
// iff v is a descendant of u in the DFS forest.
//
// Complexity: O(V + E). Every vertex is pushed onto the explicit stack at
// most once; every edge is inspected at most once from its tail (twice for
// undirected graphs, which still sums to Theta(V + E)).

#ifndef GRAPHS_DFS_HPP
#define GRAPHS_DFS_HPP

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "graph.hpp"

struct dfs_result {
    std::vector<int> preorder;
    std::vector<int> postorder;
    std::vector<int> discovery;  // -1 if unvisited
    std::vector<int> finish;     // -1 if unvisited
    std::vector<int> parent;     // -1 if root or unvisited
};

namespace graphs_internal {

// Walks the DFS forest starting at `start`, updating the result in place.
// Vertices are considered "unvisited" iff discovery[v] == -1.
inline void dfs_visit_from(const graph& g, int start, int& timer,
                           dfs_result& r) {
    // Explicit stack of (vertex, index into its neighbor list). We set
    // discovery[v] on push and finish[v] when the stack frame is popped.
    struct frame {
        int         v;
        std::size_t idx;
    };
    std::vector<frame> stack;

    r.discovery[start] = timer++;
    r.preorder.push_back(start);
    stack.push_back({start, 0});

    while (!stack.empty()) {
        frame&      f   = stack.back();
        const auto& adj = g.neighbors(f.v);
        bool        descended = false;
        while (f.idx < adj.size()) {
            int nxt = adj[f.idx].first;
            ++f.idx;
            if (r.discovery[nxt] == -1) {
                r.discovery[nxt] = timer++;
                r.parent[nxt]    = f.v;
                r.preorder.push_back(nxt);
                stack.push_back({nxt, 0});
                descended = true;
                break;
            }
        }
        if (!descended) {
            // All of f.v's out-edges have been examined; close the frame.
            r.finish[f.v] = timer++;
            r.postorder.push_back(f.v);
            stack.pop_back();
        }
    }
}

}  // namespace graphs_internal

// DFS starting from a single source. Vertices not reachable from `source`
// get discovery/finish == -1 and do not appear in preorder/postorder.
inline dfs_result dfs(const graph& g, int source) {
    const std::size_t n = g.num_vertices();
    dfs_result r;
    r.discovery.assign(n, -1);
    r.finish.assign(n, -1);
    r.parent.assign(n, -1);
    if (n == 0) return r;
    int timer = 0;
    graphs_internal::dfs_visit_from(g, source, timer, r);
    return r;
}

// DFS forest over the whole graph: visit every vertex at least once, starting
// new DFS trees at unvisited vertices in ascending index order. This is the
// form topological sort and connected-components want.
inline dfs_result dfs_forest(const graph& g) {
    const std::size_t n = g.num_vertices();
    dfs_result r;
    r.discovery.assign(n, -1);
    r.finish.assign(n, -1);
    r.parent.assign(n, -1);
    int timer = 0;
    for (std::size_t v = 0; v < n; ++v) {
        if (r.discovery[v] == -1) {
            graphs_internal::dfs_visit_from(g, static_cast<int>(v), timer, r);
        }
    }
    return r;
}

// Recursive-style traced DFS. Prints the DFS tree with indentation.
// Use for the visual demo only; uses real recursion and therefore is not
// suitable for very deep graphs.
inline dfs_result dfs_trace(const graph& g, int source) {
    const std::size_t n = g.num_vertices();
    dfs_result r;
    r.discovery.assign(n, -1);
    r.finish.assign(n, -1);
    r.parent.assign(n, -1);
    if (n == 0) return r;

    int timer = 0;
    std::printf("DFS from %d (indent = recursion depth):\n", source);

    // We implement the trace iteratively too, to avoid touching the C++ stack
    // on weird inputs. Depth is tracked from the explicit stack size.
    struct frame {
        int         v;
        std::size_t idx;
        int         depth;
    };
    std::vector<frame> stack;

    auto indent = [](int d) {
        for (int i = 0; i < d; ++i) std::printf("  ");
    };

    r.discovery[source] = timer++;
    r.preorder.push_back(source);
    indent(0);
    std::printf("enter %d (d=%d)\n", source, r.discovery[source]);
    stack.push_back({source, 0, 0});

    while (!stack.empty()) {
        frame&      f   = stack.back();
        const auto& adj = g.neighbors(f.v);
        bool        descended = false;
        while (f.idx < adj.size()) {
            int nxt = adj[f.idx].first;
            ++f.idx;
            if (r.discovery[nxt] == -1) {
                r.discovery[nxt] = timer++;
                r.parent[nxt]    = f.v;
                r.preorder.push_back(nxt);
                indent(f.depth + 1);
                std::printf("enter %d (d=%d)\n", nxt, r.discovery[nxt]);
                stack.push_back({nxt, 0, f.depth + 1});
                descended = true;
                break;
            }
        }
        if (!descended) {
            r.finish[f.v] = timer++;
            r.postorder.push_back(f.v);
            indent(f.depth);
            std::printf("leave %d (f=%d)\n", f.v, r.finish[f.v]);
            stack.pop_back();
        }
    }
    return r;
}

#endif  // GRAPHS_DFS_HPP
