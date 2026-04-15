// graphs/bench/bench.cpp
//
// Visual demo followed by numerical benchmarks for the graphs entry.
//
// The visual demo runs first and shows a small 10-vertex example through
// every algorithm: to_ascii, BFS, DFS, topological sort, Dijkstra. The
// traces are the `*_trace` functions that live next to the algorithms.
//
// The numerical benchmarks then measure BFS, DFS, topological sort, and
// Dijkstra wall time on random graphs of increasing size (1k, 10k, 100k
// vertices at average degree ~10). The theory says BFS and DFS are linear
// in V + E and Dijkstra is O((V+E) log V). The table lets the reader see
// the log V factor show up in the ns/edge column as N scales.
//
// Reproducibility: all randomness is seeded from a fixed 64-bit constant.

#include "bfs.hpp"
#include "connected_components.hpp"
#include "dfs.hpp"
#include "dijkstra.hpp"
#include "graph.hpp"
#include "topological_sort.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <set>
#include <vector>

static double now_ns() {
    using clock = std::chrono::steady_clock;
    return static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            clock::now().time_since_epoch())
            .count());
}

// ---------------------------------------------------------------------------
// Visual demo
// ---------------------------------------------------------------------------

static graph build_demo_graph_weighted() {
    // A 10-vertex directed weighted graph with a few interesting features:
    //   - two alternative paths from 0 to 5 (short and long)
    //   - a dead-end vertex (9)
    //   - a branch that forms a diamond
    graph g(10, true);
    g.add_edge(0, 1, 4.0);
    g.add_edge(0, 2, 1.0);
    g.add_edge(2, 1, 2.0);
    g.add_edge(1, 3, 1.0);
    g.add_edge(2, 3, 5.0);
    g.add_edge(3, 4, 3.0);
    g.add_edge(3, 5, 2.0);
    g.add_edge(4, 5, 1.0);
    g.add_edge(4, 6, 2.0);
    g.add_edge(5, 7, 4.0);
    g.add_edge(6, 7, 1.0);
    g.add_edge(7, 8, 2.0);
    g.add_edge(8, 9, 1.0);
    return g;
}

static void visual_demo() {
    std::printf("========================================\n");
    std::printf("  graphs visual demo\n");
    std::printf("========================================\n\n");

    graph g = build_demo_graph_weighted();

    std::printf("Adjacency list (to_ascii):\n");
    std::printf("%s\n", g.to_ascii().c_str());

    // BFS from 0. BFS ignores edge weights, so it computes hop counts.
    auto b = bfs_trace(g, 0);
    std::printf("BFS hop distances: [");
    for (std::size_t i = 0; i < b.distance.size(); ++i) {
        if (i) std::printf(", ");
        if (b.distance[i] == -1) std::printf("-");
        else std::printf("%d", b.distance[i]);
    }
    std::printf("]\n\n");

    // DFS trace from 0.
    auto d = dfs_trace(g, 0);
    std::printf("DFS preorder:  [");
    for (std::size_t i = 0; i < d.preorder.size(); ++i) {
        if (i) std::printf(", ");
        std::printf("%d", d.preorder[i]);
    }
    std::printf("]\n");
    std::printf("DFS postorder: [");
    for (std::size_t i = 0; i < d.postorder.size(); ++i) {
        if (i) std::printf(", ");
        std::printf("%d", d.postorder[i]);
    }
    std::printf("]\n\n");

    // Topological sort: the demo graph is a DAG (constructed that way), so
    // this should succeed and return an ordering consistent with all edges.
    auto topo = topological_sort(g);
    std::printf("Topological order: [");
    for (std::size_t i = 0; i < topo.size(); ++i) {
        if (i) std::printf(", ");
        std::printf("%d", topo[i]);
    }
    std::printf("]\n\n");

    // Dijkstra trace from 0 on the weighted graph.
    auto dj = dijkstra_trace(g, 0);
    std::printf("Dijkstra final distances from 0: [");
    for (std::size_t i = 0; i < dj.distance.size(); ++i) {
        if (i) std::printf(", ");
        if (dj.distance[i] == DIJKSTRA_INF) std::printf("inf");
        else std::printf("%.1f", dj.distance[i]);
    }
    std::printf("]\n\n");
}

// ---------------------------------------------------------------------------
// Random graph generators (fresh, no state shared across runs)
// ---------------------------------------------------------------------------

static graph gen_random_directed(std::size_t n, std::size_t avg_deg,
                                 std::uint64_t seed, bool as_dag) {
    graph g(n, true);
    std::mt19937_64                 rng(seed);
    std::uniform_int_distribution<> wd(1, 10);
    const std::size_t target_edges = (avg_deg * n);
    if (as_dag) {
        // In a DAG, edges must respect a total order; generate u < v.
        std::uniform_int_distribution<std::size_t> ud(0, n - 2);
        while (g.num_edges() < target_edges) {
            std::size_t u   = ud(rng);
            std::size_t gap = std::uniform_int_distribution<std::size_t>(
                1, n - 1 - u)(rng);
            std::size_t v = u + gap;
            g.add_edge(static_cast<int>(u), static_cast<int>(v),
                       static_cast<double>(wd(rng)));
        }
    } else {
        std::uniform_int_distribution<std::size_t> vd(0, n - 1);
        while (g.num_edges() < target_edges) {
            std::size_t u = vd(rng), v = vd(rng);
            if (u == v) continue;
            g.add_edge(static_cast<int>(u), static_cast<int>(v),
                       static_cast<double>(wd(rng)));
        }
    }
    return g;
}

// ---------------------------------------------------------------------------
// Numerical benchmarks
// ---------------------------------------------------------------------------

struct row {
    std::size_t n;
    std::size_t e;
    double      bfs_ns;
    double      dfs_ns;
    double      topo_ns;
    double      dijk_ns;
};

static row benchmark_size(std::size_t n, std::size_t avg_deg,
                          std::uint64_t seed) {
    row out;
    out.n = n;

    // ---- general random directed graph (for BFS / DFS / Dijkstra) --------
    graph g = gen_random_directed(n, avg_deg, seed, /*as_dag=*/false);
    out.e   = g.num_edges();

    // BFS
    double t0 = now_ns();
    auto   br = bfs(g, 0);
    double t1 = now_ns();
    (void)br;
    out.bfs_ns = t1 - t0;

    // DFS (forest; visits everything so V+E work is guaranteed)
    t0           = now_ns();
    auto dr      = dfs_forest(g);
    t1           = now_ns();
    (void)dr;
    out.dfs_ns = t1 - t0;

    // Dijkstra
    t0           = now_ns();
    auto djr     = dijkstra(g, 0);
    t1           = now_ns();
    (void)djr;
    out.dijk_ns = t1 - t0;

    // ---- topological sort on a fresh DAG of the same size ---------------
    graph dag = gen_random_directed(n, avg_deg, seed ^ 0xA5A5A5A5ull,
                                    /*as_dag=*/true);
    t0        = now_ns();
    auto order = topological_sort(dag);
    t1        = now_ns();
    if (order.size() != n) {
        std::fprintf(stderr, "BUG: topo sort of a DAG returned empty\n");
        std::exit(2);
    }
    out.topo_ns = t1 - t0;

    return out;
}

static void print_row(const row& r) {
    const double ve = static_cast<double>(r.n + r.e);
    std::printf("%7zu  %9zu  %11.2f  %11.2f  %11.2f  %11.2f  "
                "%8.2f  %8.2f  %8.2f  %8.2f\n",
                r.n, r.e,
                r.bfs_ns / 1e6,
                r.dfs_ns / 1e6,
                r.topo_ns / 1e6,
                r.dijk_ns / 1e6,
                r.bfs_ns / ve,
                r.dfs_ns / ve,
                r.topo_ns / ve,
                r.dijk_ns / ve);
}

static void numerical_bench() {
    std::printf("========================================\n");
    std::printf("  numerical benchmarks\n");
    std::printf("========================================\n");
    std::printf("random directed graphs, average out-degree ~10\n");
    std::printf("weights are integers in [1,10]; seed = 0xC0FFEE42\n\n");

    std::printf("      V          E     bfs (ms)     dfs (ms)    topo (ms)  "
                "dijk (ms)  "
                "bfs/VE    dfs/VE   topo/VE  dijk/VE\n");
    std::printf("-----------------------------------------------------------"
                "---------------------------------------------\n");

    std::vector<std::size_t> sizes = {1000, 10000, 100000};
    std::uint64_t            seed  = 0xC0FFEE42ull;
    for (std::size_t n : sizes) {
        row r = benchmark_size(n, 10, seed);
        print_row(r);
    }
    std::printf("\nColumns bfs/VE, dfs/VE, topo/VE, dijk/VE are ns per\n"
                "(V + E) unit: linear algorithms have a flat column,\n"
                "Dijkstra's column grows as log V.\n");
}

int main() {
    visual_demo();
    numerical_bench();
    return 0;
}
