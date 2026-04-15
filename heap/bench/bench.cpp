// Heap benchmark: measures push/pop throughput and comparison count for
// d-ary heaps at d in {2, 4, 8, 16}, plus std::priority_queue as a baseline.
//
// Reproducible: keys are generated from a seeded mt19937. The same key
// sequence feeds every variant so comparisons are apples-to-apples.
//
// What the chapter README says the numbers should show:
//   - comparison count scales as D / ln(D) · ln(n), minimized near D=3
//   - wall time, however, often prefers D=4 or D=8 due to cache locality
//   - heapify is O(n), not O(n log n) — the measured comparisons per item
//     should be a small constant, not log n

#include "dary_heap.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <queue>
#include <random>
#include <vector>

struct CountingLess {
    std::size_t* counter;
    bool operator()(int a, int b) const noexcept {
        ++(*counter);
        return a < b;
    }
};

static double now_ns() {
    using clock = std::chrono::steady_clock;
    return static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            clock::now().time_since_epoch())
            .count());
}

static std::vector<int> make_input(std::size_t n, std::uint64_t seed) {
    std::mt19937                       rng(static_cast<std::uint32_t>(seed));
    std::uniform_int_distribution<int> dist(0, 1'000'000'000);
    std::vector<int>                   v(n);
    for (auto& x : v) x = dist(rng);
    return v;
}

template <std::size_t D>
static void run_dary(const std::vector<int>& input) {
    std::size_t          push_comps = 0;
    std::size_t          pop_comps  = 0;
    const std::size_t    n          = input.size();

    // -- push / pop round trip ------------------------------------------------
    dary_heap<int, D, CountingLess> heap(CountingLess{&push_comps});
    double t0 = now_ns();
    for (int v : input) heap.push(v);
    double t1 = now_ns();

    push_comps = 0;                          // reset: we want only pop comps
    CountingLess counting_pop{&pop_comps};   // fresh counter
    dary_heap<int, D, CountingLess> drain_heap(input, counting_pop);
    pop_comps = 0;                           // don't count the heapify

    double t2 = now_ns();
    while (!drain_heap.empty()) drain_heap.pop();
    double t3 = now_ns();

    // -- heapify (O(n) bulk build) -------------------------------------------
    std::size_t build_comps = 0;
    CountingLess counting_build{&build_comps};
    double t4 = now_ns();
    dary_heap<int, D, CountingLess> built(input, counting_build);
    double t5 = now_ns();

    const double push_ns_per_op = (t1 - t0) / static_cast<double>(n);
    const double pop_ns_per_op  = (t3 - t2) / static_cast<double>(n);
    const double build_ns_per_item = (t5 - t4) / static_cast<double>(n);

    // Recount push comparisons with a fresh heap (earlier counter was reset
    // mid-run for clarity; redo cleanly).
    std::size_t true_push_comps = 0;
    CountingLess counting_push{&true_push_comps};
    dary_heap<int, D, CountingLess> reheap(counting_push);
    for (int v : input) reheap.push(v);

    std::printf("%4zu  %10.1f  %10.1f  %13.1f  %12.2f  %11.2f  %13.2f\n",
                D,
                push_ns_per_op,
                pop_ns_per_op,
                build_ns_per_item,
                static_cast<double>(true_push_comps) / n,
                static_cast<double>(pop_comps) / n,
                static_cast<double>(build_comps) / n);
}

static void run_stdpq(const std::vector<int>& input) {
    // std::priority_queue is a max-heap by default; use std::greater to
    // make it a min-heap so the workload matches the d-ary runs.
    const std::size_t n = input.size();

    std::priority_queue<int, std::vector<int>, std::greater<int>> pq;
    double t0 = now_ns();
    for (int v : input) pq.push(v);
    double t1 = now_ns();

    std::priority_queue<int, std::vector<int>, std::greater<int>> drain(
        std::greater<int>{}, input);  // heapify
    double t2 = now_ns();
    while (!drain.empty()) drain.pop();
    double t3 = now_ns();

    std::printf("  std::priority_queue (reference, d=2):\n");
    std::printf("      push_ns=%.1f  pop_ns=%.1f\n",
                (t1 - t0) / n,
                (t3 - t2) / n);
}

int main(int argc, char** argv) {
    std::size_t n = 1'000'000;
    if (argc > 1) n = static_cast<std::size_t>(std::atoll(argv[1]));

    auto input = make_input(n, 0xC0FFEE);

    std::printf("heap benchmark: N=%zu random int keys\n", n);
    std::printf("comparison counts are averaged over N operations\n\n");

    std::printf("   D    push(ns)     pop(ns)  build(ns/item)  "
                "push_cmp/op  pop_cmp/op  build_cmp/item\n");
    run_dary<2>(input);
    run_dary<4>(input);
    run_dary<8>(input);
    run_dary<16>(input);
    std::printf("\n");
    run_stdpq(input);

    return 0;
}
