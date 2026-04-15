// Trees benchmark: compares unbalanced BST, AVL, and std::set on workloads
// that expose the "balancing matters" story.
//
//   1. Visual demo -- print small trees side by side to show that a sorted
//      insert into a plain BST becomes a linked list while the AVL stays
//      balanced. This is the chapter's headline image.
//
//   2. Height growth on sorted input. Insert 1..N in order. BST height
//      should equal N (degenerate). AVL height should be ~1.44 * log2(N+2).
//      Time 1000 random lookups against the final tree; BST is catastrophic.
//
//   3. Height growth on random input. BST expected height ~4.31 * ln N,
//      AVL bound 1.44 * log2(N+2). Both are O(log N); BST is competitive.
//
//   4. Mixed workload (insert/contains/erase on random keys) for all three
//      variants. Reports ns/op totals.
//
// Reproducible: everything uses a seeded mt19937.

#include "avl.hpp"
#include "bst.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

static double now_ns() {
    using clock = std::chrono::steady_clock;
    return static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            clock::now().time_since_epoch())
            .count());
}

// Keep the BST contains() path honest: we want to actually walk the tree,
// not have the optimizer fold the whole loop away.
static volatile int sink;

// ---------------------------------------------------------------------------
// Visual demo
// ---------------------------------------------------------------------------

static void visual_demo() {
    std::printf("=========================================================\n");
    std::printf("  visual demo: why balancing matters\n");
    std::printf("=========================================================\n\n");

    const std::vector<int> sorted_values = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100};

    std::printf("-- 1. BST, sorted input 10..100 "
                "(height = N, degenerates to a linked list) --\n\n");
    {
        bst t;
        for (int v : sorted_values) t.insert(v);
        std::printf("%s", t.to_ascii().c_str());
        std::printf("  size=%zu  height=%zu\n\n", t.size(), t.height());
    }

    std::printf("-- 2. AVL, same sorted input (rotations keep it balanced) --\n\n");
    {
        avl_tree t;
        for (int v : sorted_values) t.insert(v);
        std::printf("%s", t.to_ascii().c_str());
        std::printf("  size=%zu  height=%zu\n\n", t.size(), t.height());
    }

    std::printf("-- 3. BST, the SAME values inserted in random order "
                "(typical shape) --\n\n");
    {
        std::vector<int> shuffled = sorted_values;
        std::mt19937     rng(0xC0FFEEu);
        std::shuffle(shuffled.begin(), shuffled.end(), rng);

        std::printf("insert order: ");
        for (std::size_t i = 0; i < shuffled.size(); ++i) {
            std::printf("%s%d", i == 0 ? "" : " ", shuffled[i]);
        }
        std::printf("\n\n");

        bst t;
        for (int v : shuffled) t.insert(v);
        std::printf("%s", t.to_ascii().c_str());
        std::printf("  size=%zu  height=%zu\n\n", t.size(), t.height());
    }
}

// ---------------------------------------------------------------------------
// Workloads
// ---------------------------------------------------------------------------

// Exercise 1000 random lookups against a finished tree and return ns/op.
template <typename Tree>
static double lookup_ns_per_op(const Tree& t, std::size_t n,
                               std::uint32_t seed, std::size_t queries) {
    std::mt19937                       rng(seed);
    std::uniform_int_distribution<int> dist(0, static_cast<int>(n) + 1);
    // Materialize the queries so measurement doesn't include RNG cost.
    std::vector<int> qs(queries);
    for (auto& x : qs) x = dist(rng);

    double t0 = now_ns();
    int    acc = 0;
    for (int q : qs) acc += t.contains(q) ? 1 : 0;
    double t1 = now_ns();
    sink = acc;
    return (t1 - t0) / static_cast<double>(queries);
}

static void bench_sorted_input(std::size_t n) {
    std::printf("--- sorted input, N = %zu ---\n", n);
    std::printf("%-14s %12s %18s\n", "variant", "height", "contains ns/op");

    // AVL
    {
        avl_tree t;
        for (std::size_t i = 0; i < n; ++i) t.insert(static_cast<int>(i));
        double ns = lookup_ns_per_op(t, n, 0xA1u, 1000);
        std::printf("%-14s %12zu %18.1f\n", "avl", t.height(), ns);
    }

    // std::set
    {
        std::set<int> s;
        for (std::size_t i = 0; i < n; ++i) s.insert(static_cast<int>(i));
        // std::set doesn't expose height directly; use log2(n) as a proxy.
        std::mt19937                       rng(0xA1u);
        std::uniform_int_distribution<int> dist(0, static_cast<int>(n) + 1);
        std::vector<int> qs(1000);
        for (auto& x : qs) x = dist(rng);
        double t0  = now_ns();
        int    acc = 0;
        for (int q : qs) acc += s.count(q) ? 1 : 0;
        double t1 = now_ns();
        sink = acc;
        std::printf("%-14s %12s %18.1f\n",
                    "std::set", "(log2 n)", (t1 - t0) / 1000.0);
    }

    // Plain BST: for small N we run it directly; for huge N we still run it,
    // but we only do a handful of lookups because each one is O(N).
    {
        bst t;
        for (std::size_t i = 0; i < n; ++i) t.insert(static_cast<int>(i));
        std::size_t queries = (n <= 10000) ? 1000 : 100;
        double ns = lookup_ns_per_op(t, n, 0xA1u, queries);
        std::printf("%-14s %12zu %18.1f  (villain)\n",
                    "bst", t.height(), ns);
    }

    std::printf("\n");
}

static void bench_random_input(std::size_t n) {
    std::printf("--- random input, N = %zu ---\n", n);
    std::printf("%-14s %12s %18s\n", "variant", "height", "contains ns/op");

    std::vector<int> input(n);
    for (std::size_t i = 0; i < n; ++i) input[i] = static_cast<int>(i);
    std::mt19937 rng(0xBADC0DEu);
    std::shuffle(input.begin(), input.end(), rng);

    {
        bst t;
        for (int v : input) t.insert(v);
        double ns = lookup_ns_per_op(t, n, 0xB2u, 1000);
        std::printf("%-14s %12zu %18.1f\n", "bst", t.height(), ns);
    }
    {
        avl_tree t;
        for (int v : input) t.insert(v);
        double ns = lookup_ns_per_op(t, n, 0xB2u, 1000);
        std::printf("%-14s %12zu %18.1f\n", "avl", t.height(), ns);
    }
    {
        std::set<int> s;
        for (int v : input) s.insert(v);
        std::mt19937                       qrng(0xB2u);
        std::uniform_int_distribution<int> dist(0, static_cast<int>(n) + 1);
        std::vector<int> qs(1000);
        for (auto& x : qs) x = dist(qrng);
        double t0  = now_ns();
        int    acc = 0;
        for (int q : qs) acc += s.count(q) ? 1 : 0;
        double t1 = now_ns();
        sink = acc;
        std::printf("%-14s %12s %18.1f\n",
                    "std::set", "(log2 n)", (t1 - t0) / 1000.0);
    }

    // Theoretical references for the reader.
    const double n_d = static_cast<double>(n);
    const double ln_n = std::log(n_d);
    const double log2_n = std::log2(n_d);
    std::printf("  theory: random BST ~4.31 ln N = %.1f,  "
                "AVL <= 1.44 log2(N+2) = %.1f\n",
                4.31 * ln_n, 1.44 * log2_n);
    std::printf("\n");
}

// Mixed workload: random interleaving of insert/contains/erase on a
// small-ish key universe so that roughly half the ops are no-ops. This is
// the kind of churn you'd see backing an ordered set in production.
template <typename Tree>
static double mixed_workload_ns_per_op(std::size_t ops, std::uint32_t seed) {
    Tree                               t;
    std::mt19937                       rng(seed);
    std::uniform_int_distribution<int> op_dist(0, 2);
    std::uniform_int_distribution<int> val_dist(0, 1000000);

    // Pre-generate so the measurement doesn't include RNG cost.
    std::vector<int> vals(ops);
    std::vector<int> opsv(ops);
    for (std::size_t i = 0; i < ops; ++i) {
        vals[i] = val_dist(rng);
        opsv[i] = op_dist(rng);
    }

    double t0  = now_ns();
    int    acc = 0;
    for (std::size_t i = 0; i < ops; ++i) {
        if (opsv[i] == 0)      t.insert(vals[i]);
        else if (opsv[i] == 1) acc += t.contains(vals[i]) ? 1 : 0;
        else                   t.erase(vals[i]);
    }
    double t1 = now_ns();
    sink = acc;
    return (t1 - t0) / static_cast<double>(ops);
}

// Specialization for std::set so the loop body matches exactly.
static double mixed_workload_ns_per_op_set(std::size_t ops, std::uint32_t seed) {
    std::set<int>                      t;
    std::mt19937                       rng(seed);
    std::uniform_int_distribution<int> op_dist(0, 2);
    std::uniform_int_distribution<int> val_dist(0, 1000000);

    std::vector<int> vals(ops);
    std::vector<int> opsv(ops);
    for (std::size_t i = 0; i < ops; ++i) {
        vals[i] = val_dist(rng);
        opsv[i] = op_dist(rng);
    }

    double t0  = now_ns();
    int    acc = 0;
    for (std::size_t i = 0; i < ops; ++i) {
        if (opsv[i] == 0)      t.insert(vals[i]);
        else if (opsv[i] == 1) acc += t.count(vals[i]) ? 1 : 0;
        else                   t.erase(vals[i]);
    }
    double t1 = now_ns();
    sink = acc;
    return (t1 - t0) / static_cast<double>(ops);
}

static void bench_mixed_workload() {
    const std::size_t ops = 500000;
    std::printf("--- mixed workload, %zu random insert/contains/erase ops ---\n", ops);
    std::printf("%-14s %18s\n", "variant", "ns/op");
    std::printf("%-14s %18.1f\n", "bst",
                mixed_workload_ns_per_op<bst>(ops, 0xFACEFEEDu));
    std::printf("%-14s %18.1f\n", "avl",
                mixed_workload_ns_per_op<avl_tree>(ops, 0xFACEFEEDu));
    std::printf("%-14s %18.1f\n", "std::set",
                mixed_workload_ns_per_op_set(ops, 0xFACEFEEDu));
    std::printf("\n");
}

// ---------------------------------------------------------------------------

int main() {
    visual_demo();

    std::printf("=========================================================\n");
    std::printf("  1. height growth on SORTED input\n");
    std::printf("=========================================================\n\n");
    bench_sorted_input(1000);
    bench_sorted_input(10000);
    bench_sorted_input(100000);

    std::printf("=========================================================\n");
    std::printf("  2. height growth on RANDOM input\n");
    std::printf("=========================================================\n\n");
    bench_random_input(1000);
    bench_random_input(10000);
    bench_random_input(100000);

    std::printf("=========================================================\n");
    std::printf("  3. mixed insert/contains/erase workload\n");
    std::printf("=========================================================\n\n");
    bench_mixed_workload();

    return 0;
}
