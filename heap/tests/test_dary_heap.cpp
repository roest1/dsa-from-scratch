#include "dary_heap.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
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

template <std::size_t D>
static void test_empty_heap() {
    dary_heap<int, D> h;
    ASSERT(h.empty());
    ASSERT(h.size() == 0);
    ASSERT(h.check_invariant());
}

template <std::size_t D>
static void test_push_single() {
    dary_heap<int, D> h;
    h.push(42);
    ASSERT(!h.empty());
    ASSERT(h.size() == 1);
    ASSERT(h.top() == 42);
    ASSERT(h.check_invariant());
    ASSERT(h.pop() == 42);
    ASSERT(h.empty());
}

template <std::size_t D>
static void test_pop_order_is_sorted() {
    std::mt19937                    rng(0xBEEFCAFEu);
    std::uniform_int_distribution<> dist(-10000, 10000);
    std::vector<int>                values;
    dary_heap<int, D>               h;

    for (int i = 0; i < 5000; ++i) {
        int v = dist(rng);
        values.push_back(v);
        h.push(v);
        ASSERT(h.check_invariant());
    }

    std::sort(values.begin(), values.end());
    for (int expected : values) {
        ASSERT(!h.empty());
        ASSERT(h.top() == expected);
        int got = h.pop();
        ASSERT(got == expected);
    }
    ASSERT(h.empty());
}

template <std::size_t D>
static void test_heapify_bulk_build() {
    std::mt19937                    rng(0x1234u);
    std::uniform_int_distribution<> dist(-5000, 5000);
    std::vector<int>                input(2000);
    for (auto& v : input) v = dist(rng);

    dary_heap<int, D> h(input);
    ASSERT(h.check_invariant());
    ASSERT(h.size() == input.size());

    std::sort(input.begin(), input.end());
    for (int expected : input) {
        ASSERT(h.pop() == expected);
    }
    ASSERT(h.empty());
}

template <std::size_t D>
static void test_duplicates() {
    dary_heap<int, D> h;
    for (int i = 0; i < 100; ++i) h.push(7);
    ASSERT(h.size() == 100);
    ASSERT(h.check_invariant());
    for (int i = 0; i < 100; ++i) ASSERT(h.pop() == 7);
    ASSERT(h.empty());
}

template <std::size_t D>
static void test_max_heap_via_comparator() {
    dary_heap<int, D, std::greater<int>> h;
    for (int v : {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5}) h.push(v);
    ASSERT(h.check_invariant());
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    std::vector<int> expected = {9, 6, 5, 5, 5, 4, 3, 3, 2, 1, 1};
    ASSERT(got == expected);
}

template <std::size_t D>
static void test_interleaved_push_pop() {
    std::mt19937 rng(0xDECAFBADu);
    dary_heap<int, D>                heap;
    std::vector<int>                 shadow;
    std::uniform_int_distribution<>  val_dist(0, 1000);
    std::uniform_int_distribution<>  op_dist(0, 1);

    for (int i = 0; i < 5000; ++i) {
        if (heap.empty() || op_dist(rng) == 0) {
            int v = val_dist(rng);
            heap.push(v);
            shadow.push_back(v);
        } else {
            auto it = std::min_element(shadow.begin(), shadow.end());
            int  expected = *it;
            shadow.erase(it);
            ASSERT(heap.pop() == expected);
        }
        ASSERT(heap.check_invariant());
    }
}

int main() {
    std::printf("dary_heap tests:\n");

    std::printf(" D=2:\n");
    RUN(test_empty_heap<2>);
    RUN(test_push_single<2>);
    RUN(test_pop_order_is_sorted<2>);
    RUN(test_heapify_bulk_build<2>);
    RUN(test_duplicates<2>);
    RUN(test_max_heap_via_comparator<2>);
    RUN(test_interleaved_push_pop<2>);

    std::printf(" D=4:\n");
    RUN(test_empty_heap<4>);
    RUN(test_push_single<4>);
    RUN(test_pop_order_is_sorted<4>);
    RUN(test_heapify_bulk_build<4>);
    RUN(test_duplicates<4>);
    RUN(test_max_heap_via_comparator<4>);
    RUN(test_interleaved_push_pop<4>);

    std::printf(" D=8:\n");
    RUN(test_empty_heap<8>);
    RUN(test_push_single<8>);
    RUN(test_pop_order_is_sorted<8>);
    RUN(test_heapify_bulk_build<8>);
    RUN(test_duplicates<8>);
    RUN(test_max_heap_via_comparator<8>);
    RUN(test_interleaved_push_pop<8>);

    std::printf("  OK\n");
    return 0;
}
