// graphs/tests/test_graphs.cpp
//
// Invariant-level tests for the adjacency-list graph and the five algorithms
// built on top of it. Follows the `ASSERT` + `RUN` pattern used in
// heap/tests/test_dary_heap.cpp. Plain C++17 stdlib only.
//
// The key cross-check is the BFS-vs-Dijkstra equivalence on uniform-weight
// graphs: if all edge weights are 1, BFS distances must equal Dijkstra
// distances. It catches the vast majority of bugs in either algorithm.

#include "bfs.hpp"
#include "connected_components.hpp"
#include "dfs.hpp"
#include "dijkstra.hpp"
#include "graph.hpp"
#include "topological_sort.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>
#include <vector>

#define ASSERT(cond)                                                           \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,       \
                         #cond);                                               \
            std::exit(1);                                                      \
        }                                                                      \
    } while (0)

#define RUN(fn)                                                                \
    do {                                                                       \
        std::printf("  %s\n", #fn);                                            \
        fn();                                                                  \
    } while (0)

// ----- helpers --------------------------------------------------------------

static graph make_chain(int n, bool directed) {
    graph g(n, directed);
    for (int i = 0; i + 1 < n; ++i) g.add_edge(i, i + 1, 1.0);
    return g;
}

static graph make_star(int n) {
    // Undirected star with vertex 0 as the hub.
    graph g(n, false);
    for (int i = 1; i < n; ++i) g.add_edge(0, i, 1.0);
    return g;
}

static graph make_complete(int n) {
    graph g(n, false);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) g.add_edge(i, j, 1.0);
    return g;
}

static graph make_random_undirected(int n, double avg_deg,
                                    std::uint32_t seed) {
    graph g(n, false);
    std::mt19937                     rng(seed);
    std::uniform_int_distribution<>  vd(0, n - 1);
    std::uniform_real_distribution<> wd(1.0, 10.0);
    const int target_edges = static_cast<int>((avg_deg * n) / 2.0);
    std::set<std::pair<int, int>> seen;
    int attempts = 0;
    while (static_cast<int>(g.num_edges()) < target_edges && attempts < target_edges * 10) {
        int u = vd(rng), v = vd(rng);
        if (u == v) { ++attempts; continue; }
        int a = std::min(u, v), b = std::max(u, v);
        if (seen.count({a, b})) { ++attempts; continue; }
        seen.insert({a, b});
        g.add_edge(u, v, wd(rng));
        ++attempts;
    }
    return g;
}

// Independent union-find for cross-checking connected_components.
struct ufind {
    std::vector<int> parent, rank_;
    explicit ufind(int n) : parent(n), rank_(n, 0) {
        for (int i = 0; i < n; ++i) parent[i] = i;
    }
    int find(int x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x         = parent[x];
        }
        return x;
    }
    void unite(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) return;
        if (rank_[a] < rank_[b]) std::swap(a, b);
        parent[b] = a;
        if (rank_[a] == rank_[b]) ++rank_[a];
    }
};

// ----- graph class ----------------------------------------------------------

static void test_graph_basic() {
    graph g(5, false);
    ASSERT(g.num_vertices() == 5);
    ASSERT(g.num_edges() == 0);
    ASSERT(!g.directed());
    g.add_edge(0, 1);
    g.add_edge(1, 2, 3.5);
    ASSERT(g.num_edges() == 2);
    ASSERT(g.neighbors(0).size() == 1);
    ASSERT(g.neighbors(1).size() == 2);  // undirected: both ways
    ASSERT(g.neighbors(2).size() == 1);
}

static void test_graph_directed() {
    graph g(3, true);
    g.add_edge(0, 1);
    g.add_edge(1, 2);
    ASSERT(g.directed());
    ASSERT(g.neighbors(0).size() == 1);
    ASSERT(g.neighbors(1).size() == 1);
    ASSERT(g.neighbors(2).size() == 0);
}

static void test_graph_bounds() {
    graph g(3, false);
    bool  threw = false;
    try { g.add_edge(0, 99); } catch (const std::out_of_range&) { threw = true; }
    ASSERT(threw);
    threw = false;
    try { (void)g.neighbors(-1); } catch (const std::out_of_range&) { threw = true; }
    ASSERT(threw);
}

static void test_graph_to_ascii() {
    graph g(3, true);
    g.add_edge(0, 1, 2.0);
    g.add_edge(0, 2, 3.0);
    const std::string s = g.to_ascii();
    ASSERT(s.find("3 vertices") != std::string::npos);
    ASSERT(s.find("directed") != std::string::npos);
    ASSERT(s.find("0 ->") != std::string::npos);
}

// ----- BFS ------------------------------------------------------------------

static void test_bfs_empty_and_single() {
    {
        graph g(0, false);
        auto  r = bfs(g, 0);
        ASSERT(r.distance.empty());
    }
    {
        graph g(1, false);
        auto  r = bfs(g, 0);
        ASSERT(r.distance.size() == 1);
        ASSERT(r.distance[0] == 0);
        ASSERT(r.parent[0] == -1);
    }
}

static void test_bfs_chain() {
    graph g  = make_chain(6, false);
    auto  r = bfs(g, 0);
    for (int i = 0; i < 6; ++i) ASSERT(r.distance[i] == i);
    ASSERT(r.parent[0] == -1);
    for (int i = 1; i < 6; ++i) ASSERT(r.parent[i] == i - 1);
}

static void test_bfs_star() {
    graph g = make_star(6);
    auto  r = bfs(g, 0);
    ASSERT(r.distance[0] == 0);
    for (int i = 1; i < 6; ++i) {
        ASSERT(r.distance[i] == 1);
        ASSERT(r.parent[i] == 0);
    }
}

static void test_bfs_disconnected() {
    graph g(6, false);
    g.add_edge(0, 1);
    g.add_edge(1, 2);
    g.add_edge(3, 4);
    auto r = bfs(g, 0);
    ASSERT(r.distance[0] == 0);
    ASSERT(r.distance[1] == 1);
    ASSERT(r.distance[2] == 2);
    ASSERT(r.distance[3] == -1);
    ASSERT(r.distance[4] == -1);
    ASSERT(r.distance[5] == -1);
}

// ----- DFS ------------------------------------------------------------------

static void test_dfs_chain_timestamps() {
    graph g = make_chain(5, true);
    auto  r = dfs(g, 0);
    // discovery times should strictly increase along the chain
    for (int i = 0; i < 5; ++i) ASSERT(r.discovery[i] == i);
    // finish times run backwards: last vertex finishes first
    for (int i = 0; i < 5; ++i) ASSERT(r.finish[i] == 9 - i);
    ASSERT(r.preorder.size() == 5);
    ASSERT(r.postorder.size() == 5);
    ASSERT(r.postorder.front() == 4);
    ASSERT(r.postorder.back() == 0);
}

static void test_dfs_bracket_property() {
    // In any DFS tree: v is a descendant of u iff
    // discovery[u] < discovery[v] < finish[v] < finish[u].
    graph g(7, true);
    g.add_edge(0, 1);
    g.add_edge(0, 2);
    g.add_edge(1, 3);
    g.add_edge(1, 4);
    g.add_edge(2, 5);
    g.add_edge(5, 6);
    auto r = dfs(g, 0);
    // All should be reachable
    for (int i = 0; i < 7; ++i) ASSERT(r.discovery[i] >= 0);
    // 3 and 4 are descendants of 1
    ASSERT(r.discovery[1] < r.discovery[3]);
    ASSERT(r.finish[3] < r.finish[1]);
    ASSERT(r.discovery[1] < r.discovery[4]);
    ASSERT(r.finish[4] < r.finish[1]);
    // 5 and 6 are descendants of 2
    ASSERT(r.discovery[2] < r.discovery[5]);
    ASSERT(r.finish[5] < r.finish[2]);
    ASSERT(r.discovery[5] < r.discovery[6]);
    ASSERT(r.finish[6] < r.finish[5]);
    // 1's subtree and 2's subtree are disjoint brackets
    const bool one_first = r.finish[1] < r.discovery[2];
    const bool two_first = r.finish[2] < r.discovery[1];
    ASSERT(one_first || two_first);
}

static void test_dfs_visits_reachable() {
    graph g(6, true);
    g.add_edge(0, 1);
    g.add_edge(1, 2);
    g.add_edge(3, 4);  // unreachable component
    auto r = dfs(g, 0);
    ASSERT(r.preorder.size() == 3);
    ASSERT(r.discovery[3] == -1);
    ASSERT(r.discovery[4] == -1);
}

// ----- Topological sort -----------------------------------------------------

static bool is_valid_topo(const graph& g, const std::vector<int>& order) {
    if (order.size() != g.num_vertices()) return false;
    std::vector<int> pos(g.num_vertices(), -1);
    for (std::size_t i = 0; i < order.size(); ++i) pos[order[i]] = static_cast<int>(i);
    for (int u = 0; u < static_cast<int>(g.num_vertices()); ++u) {
        for (const auto& [v, _w] : g.neighbors(u)) {
            if (pos[u] >= pos[v]) return false;
        }
    }
    return true;
}

static void test_topo_dag() {
    graph g(6, true);
    g.add_edge(5, 2);
    g.add_edge(5, 0);
    g.add_edge(4, 0);
    g.add_edge(4, 1);
    g.add_edge(2, 3);
    g.add_edge(3, 1);
    auto order = topological_sort(g);
    ASSERT(order.size() == 6);
    ASSERT(is_valid_topo(g, order));
}

static void test_topo_cycle_detection() {
    graph g(3, true);
    g.add_edge(0, 1);
    g.add_edge(1, 2);
    g.add_edge(2, 0);
    auto order = topological_sort(g);
    ASSERT(order.empty());  // cycle
}

static void test_topo_self_loop() {
    graph g(2, true);
    g.add_edge(0, 0);  // self-loop is a 1-cycle
    g.add_edge(0, 1);
    auto order = topological_sort(g);
    ASSERT(order.empty());
}

static void test_topo_undirected_rejected() {
    graph g(3, false);
    bool  threw = false;
    try { (void)topological_sort(g); }
    catch (const std::invalid_argument&) { threw = true; }
    ASSERT(threw);
}

static void test_topo_chain() {
    graph g = make_chain(5, true);
    auto  order = topological_sort(g);
    ASSERT(order.size() == 5);
    // Chain has a unique topo order.
    for (int i = 0; i < 5; ++i) ASSERT(order[i] == i);
}

// ----- Connected components -------------------------------------------------

static void test_components_empty() {
    graph g(0, false);
    auto  c = connected_components(g);
    ASSERT(c.empty());
}

static void test_components_isolated() {
    graph g(4, false);
    auto  c = connected_components(g);
    // All isolated vertices -> 4 components
    std::set<int> ids(c.begin(), c.end());
    ASSERT(ids.size() == 4);
}

static void test_components_classic() {
    graph g(7, false);
    g.add_edge(0, 1);
    g.add_edge(1, 2);
    g.add_edge(3, 4);
    // 5, 6 isolated
    auto c = connected_components(g);
    ASSERT(c[0] == c[1]);
    ASSERT(c[1] == c[2]);
    ASSERT(c[3] == c[4]);
    ASSERT(c[0] != c[3]);
    ASSERT(c[5] != c[0]);
    ASSERT(c[6] != c[0]);
    ASSERT(c[5] != c[6]);
}

static void test_components_matches_union_find() {
    const int     n    = 50;
    const auto    seed = 0xC0DECAFEu;
    graph         g    = make_random_undirected(n, 3.0, seed);
    const auto    c    = connected_components(g);
    // Build the reference labelling from an independent union-find pass.
    ufind uf(n);
    for (int u = 0; u < n; ++u)
        for (const auto& [v, _w] : g.neighbors(u))
            if (u < v) uf.unite(u, v);
    for (int u = 0; u < n; ++u)
        for (int v = u + 1; v < n; ++v) {
            const bool same_us = (c[u] == c[v]);
            const bool same_uf = (uf.find(u) == uf.find(v));
            ASSERT(same_us == same_uf);
        }
}

static void test_components_directed_rejected() {
    graph g(2, true);
    bool  threw = false;
    try { (void)connected_components(g); }
    catch (const std::invalid_argument&) { threw = true; }
    ASSERT(threw);
}

// ----- Dijkstra -------------------------------------------------------------

static void test_dijkstra_single_vertex() {
    graph g(1, false);
    auto  r = dijkstra(g, 0);
    ASSERT(r.distance.size() == 1);
    ASSERT(r.distance[0] == 0.0);
}

static void test_dijkstra_chain() {
    graph g(5, true);
    g.add_edge(0, 1, 2.5);
    g.add_edge(1, 2, 1.5);
    g.add_edge(2, 3, 1.0);
    g.add_edge(3, 4, 0.5);
    auto r = dijkstra(g, 0);
    ASSERT(r.distance[0] == 0.0);
    ASSERT(r.distance[1] == 2.5);
    ASSERT(r.distance[2] == 4.0);
    ASSERT(r.distance[3] == 5.0);
    ASSERT(r.distance[4] == 5.5);
}

static void test_dijkstra_relaxation_wins() {
    // Classic two-path: the long single edge should lose to the short
    // multi-edge detour, and Dijkstra must discover the detour.
    graph g(4, true);
    g.add_edge(0, 1, 10.0);      // direct, bad
    g.add_edge(0, 2, 1.0);
    g.add_edge(2, 3, 1.0);
    g.add_edge(3, 1, 1.0);       // detour, total 3.0
    auto r = dijkstra(g, 0);
    ASSERT(r.distance[1] == 3.0);
    ASSERT(r.parent[1] == 3);
    ASSERT(r.parent[3] == 2);
    ASSERT(r.parent[2] == 0);
}

static void test_dijkstra_unreachable() {
    graph g(3, true);
    g.add_edge(0, 1, 1.0);
    auto r = dijkstra(g, 0);
    ASSERT(r.distance[2] == DIJKSTRA_INF);
    ASSERT(r.parent[2] == -1);
}

static void test_dijkstra_matches_bfs_on_uniform_weights() {
    // The BFS-vs-Dijkstra equivalence test: on a graph with all weights = 1,
    // BFS distances (in # of hops) must equal Dijkstra distances. This
    // catches the vast majority of bugs in either implementation.
    const int n    = 80;
    const auto seed = 0xBEEFDECAu;
    graph g = make_random_undirected(n, 6.0, seed);
    // Stamp all weights to 1.0 by rebuilding.
    graph uniform_g(n, false);
    std::set<std::pair<int, int>> seen;
    for (int u = 0; u < n; ++u) {
        for (const auto& [v, _w] : g.neighbors(u)) {
            int a = std::min(u, v), b = std::max(u, v);
            if (!seen.insert({a, b}).second) continue;
            uniform_g.add_edge(u, v, 1.0);
        }
    }
    auto b = bfs(uniform_g, 0);
    auto d = dijkstra(uniform_g, 0);
    for (int i = 0; i < n; ++i) {
        if (b.distance[i] == -1) {
            ASSERT(d.distance[i] == DIJKSTRA_INF);
        } else {
            ASSERT(std::fabs(d.distance[i] - b.distance[i]) < 1e-9);
        }
    }
}

static void test_dijkstra_complete_graph() {
    // On K_n with unit weights, the source reaches everyone in one hop.
    const int n = 8;
    graph     g = make_complete(n);
    auto      r = dijkstra(g, 0);
    ASSERT(r.distance[0] == 0.0);
    for (int i = 1; i < n; ++i) ASSERT(r.distance[i] == 1.0);
}

// ----- main -----------------------------------------------------------------

int main() {
    std::printf("graphs tests:\n");

    std::printf(" graph class:\n");
    RUN(test_graph_basic);
    RUN(test_graph_directed);
    RUN(test_graph_bounds);
    RUN(test_graph_to_ascii);

    std::printf(" bfs:\n");
    RUN(test_bfs_empty_and_single);
    RUN(test_bfs_chain);
    RUN(test_bfs_star);
    RUN(test_bfs_disconnected);

    std::printf(" dfs:\n");
    RUN(test_dfs_chain_timestamps);
    RUN(test_dfs_bracket_property);
    RUN(test_dfs_visits_reachable);

    std::printf(" topological_sort:\n");
    RUN(test_topo_dag);
    RUN(test_topo_cycle_detection);
    RUN(test_topo_self_loop);
    RUN(test_topo_undirected_rejected);
    RUN(test_topo_chain);

    std::printf(" connected_components:\n");
    RUN(test_components_empty);
    RUN(test_components_isolated);
    RUN(test_components_classic);
    RUN(test_components_matches_union_find);
    RUN(test_components_directed_rejected);

    std::printf(" dijkstra:\n");
    RUN(test_dijkstra_single_vertex);
    RUN(test_dijkstra_chain);
    RUN(test_dijkstra_relaxation_wins);
    RUN(test_dijkstra_unreachable);
    RUN(test_dijkstra_matches_bfs_on_uniform_weights);
    RUN(test_dijkstra_complete_graph);

    std::printf("  OK\n");
    return 0;
}
