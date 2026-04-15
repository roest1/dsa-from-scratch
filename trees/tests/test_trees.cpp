#include "avl.hpp"
#include "bst.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <unordered_set>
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

// ---------------------------------------------------------------------------
// Shared tests: any tree type with the common interface runs these.
// ---------------------------------------------------------------------------

template <typename Tree>
static void test_empty_tree() {
    Tree t;
    ASSERT(t.size() == 0);
    ASSERT(t.height() == 0);
    ASSERT(!t.contains(0));
    ASSERT(!t.contains(42));
    ASSERT(t.inorder().empty());
    ASSERT(t.check_invariant());
    // to_ascii never crashes on empty
    std::string s = t.to_ascii();
    ASSERT(!s.empty());
}

template <typename Tree>
static void test_single_insert() {
    Tree t;
    ASSERT(t.insert(7));
    ASSERT(t.size() == 1);
    ASSERT(t.height() == 1);
    ASSERT(t.contains(7));
    ASSERT(!t.contains(8));
    auto io = t.inorder();
    ASSERT(io.size() == 1);
    ASSERT(io[0] == 7);
    ASSERT(t.check_invariant());
}

template <typename Tree>
static void test_insert_duplicate() {
    Tree t;
    ASSERT(t.insert(5));
    ASSERT(!t.insert(5));
    ASSERT(t.size() == 1);
    ASSERT(t.check_invariant());
}

template <typename Tree>
static void test_insert_many_and_contains() {
    Tree                     t;
    std::vector<int>         values;
    std::unordered_set<int>  inserted;
    std::mt19937             rng(0xC0FFEEu);
    std::uniform_int_distribution<int> dist(-100000, 100000);

    while (values.size() < 500) {
        int v = dist(rng);
        if (inserted.insert(v).second) {
            ASSERT(t.insert(v));
            values.push_back(v);
            ASSERT(t.check_invariant());
        }
    }

    for (int v : values) ASSERT(t.contains(v));

    // Sample some certainly-absent values.
    for (int v = 1000001; v < 1000100; ++v) ASSERT(!t.contains(v));

    auto io = t.inorder();
    std::vector<int> sorted_values = values;
    std::sort(sorted_values.begin(), sorted_values.end());
    ASSERT(io == sorted_values);
}

template <typename Tree>
static void test_erase_leaf_one_child_two_children() {
    Tree t;
    // Build a specific shape so all three erase cases are exercised:
    //
    //            50
    //           .  .
    //         30    70
    //        .  .     .
    //       20  40    80
    //             .
    //             45
    //
    // 20 is a leaf, 40 has one right child, 50 has two children.
    for (int v : {50, 30, 70, 20, 40, 80, 45}) ASSERT(t.insert(v));
    ASSERT(t.check_invariant());
    ASSERT(t.size() == 7);

    // Leaf
    ASSERT(t.erase(20));
    ASSERT(!t.contains(20));
    ASSERT(t.size() == 6);
    ASSERT(t.check_invariant());

    // One child (40 -> 45)
    ASSERT(t.erase(40));
    ASSERT(!t.contains(40));
    ASSERT(t.contains(45));
    ASSERT(t.size() == 5);
    ASSERT(t.check_invariant());

    // Two children (50 is the root with 30 on the left and 70 on the right).
    ASSERT(t.erase(50));
    ASSERT(!t.contains(50));
    ASSERT(t.contains(30));
    ASSERT(t.contains(45));
    ASSERT(t.contains(70));
    ASSERT(t.contains(80));
    ASSERT(t.size() == 4);
    ASSERT(t.check_invariant());
}

template <typename Tree>
static void test_erase_all_empties_tree() {
    Tree t;
    for (int i = 1; i <= 50; ++i) ASSERT(t.insert(i * 7 % 97));
    while (t.size() > 0) {
        int v = t.inorder().front();
        ASSERT(t.erase(v));
        ASSERT(t.check_invariant());
    }
    ASSERT(t.size() == 0);
    ASSERT(t.height() == 0);
    ASSERT(!t.contains(0));
}

template <typename Tree>
static void test_erase_absent_returns_false() {
    Tree t;
    for (int v : {10, 20, 30}) t.insert(v);
    ASSERT(!t.erase(99));
    ASSERT(t.size() == 3);
}

template <typename Tree>
static void test_stress_random_ops() {
    Tree                              t;
    std::unordered_set<int>           shadow;
    std::mt19937                      rng(0xDECAFBADu);
    std::uniform_int_distribution<int> val_dist(0, 10000);
    std::uniform_int_distribution<int> op_dist(0, 2);

    for (int i = 0; i < 5000; ++i) {
        int op = op_dist(rng);
        int v  = val_dist(rng);
        if (op == 0) {
            bool tree_added   = t.insert(v);
            bool shadow_added = shadow.insert(v).second;
            ASSERT(tree_added == shadow_added);
        } else if (op == 1) {
            bool tree_has   = t.contains(v);
            bool shadow_has = shadow.count(v) != 0;
            ASSERT(tree_has == shadow_has);
        } else {
            bool tree_removed   = t.erase(v);
            bool shadow_removed = (shadow.erase(v) != 0);
            ASSERT(tree_removed == shadow_removed);
        }
        ASSERT(t.check_invariant());
        ASSERT(t.size() == shadow.size());
    }

    auto io = t.inorder();
    std::vector<int> expected(shadow.begin(), shadow.end());
    std::sort(expected.begin(), expected.end());
    ASSERT(io == expected);
}

template <typename Tree>
static void test_to_ascii_contains_values() {
    Tree t;
    for (int v : {50, 30, 70, 20, 40, 60, 80}) t.insert(v);
    std::string s = t.to_ascii();
    ASSERT(!s.empty());
    for (int v : {50, 30, 70, 20, 40, 60, 80}) {
        std::string key = std::to_string(v);
        ASSERT(s.find(key) != std::string::npos);
    }
}

// ---------------------------------------------------------------------------
// BST-specific tests
// ---------------------------------------------------------------------------

static void test_bst_sorted_insert_is_degenerate() {
    bst t;
    for (int i = 1; i <= 200; ++i) t.insert(i);
    ASSERT(t.size() == 200);
    // The villain result: height equals n on sorted input.
    ASSERT(t.height() == 200);
    ASSERT(t.check_invariant());
}

static void test_bst_random_insert_is_log_height() {
    // Expected height of a random BST on n keys is ~4.31 * ln(n). For
    // n = 1000 that's about 30; give ourselves a generous ceiling.
    const int n = 1000;
    std::vector<int> xs(n);
    for (int i = 0; i < n; ++i) xs[i] = i;

    std::size_t max_height = 0;
    for (std::uint32_t seed : {1u, 2u, 3u, 4u, 5u}) {
        std::mt19937 rng(seed);
        std::shuffle(xs.begin(), xs.end(), rng);
        bst t;
        for (int v : xs) t.insert(v);
        ASSERT(t.size() == static_cast<std::size_t>(n));
        ASSERT(t.check_invariant());
        if (t.height() > max_height) max_height = t.height();
    }
    // Very generous: the theoretical bound is ~31 but we just need the
    // random tree to be *nothing like* the sorted-input case of height 1000.
    ASSERT(max_height <= 60);
}

// ---------------------------------------------------------------------------
// AVL-specific tests
// ---------------------------------------------------------------------------

static void test_avl_rotation_cases_single_and_double() {
    // LL: insert 3, 2, 1 -> right rotation at 3 -> root 2, left 1, right 3.
    {
        avl_tree t;
        t.insert(3); t.insert(2); t.insert(1);
        ASSERT(t.height() == 2);
        ASSERT(t.check_invariant());
        ASSERT(t.inorder() == (std::vector<int>{1, 2, 3}));
    }
    // RR: insert 1, 2, 3 -> left rotation.
    {
        avl_tree t;
        t.insert(1); t.insert(2); t.insert(3);
        ASSERT(t.height() == 2);
        ASSERT(t.check_invariant());
        ASSERT(t.inorder() == (std::vector<int>{1, 2, 3}));
    }
    // LR: insert 3, 1, 2 -> double rotation.
    {
        avl_tree t;
        t.insert(3); t.insert(1); t.insert(2);
        ASSERT(t.height() == 2);
        ASSERT(t.check_invariant());
        ASSERT(t.inorder() == (std::vector<int>{1, 2, 3}));
    }
    // RL: insert 1, 3, 2 -> double rotation.
    {
        avl_tree t;
        t.insert(1); t.insert(3); t.insert(2);
        ASSERT(t.height() == 2);
        ASSERT(t.check_invariant());
        ASSERT(t.inorder() == (std::vector<int>{1, 2, 3}));
    }
}

static void test_avl_sorted_insert_stays_balanced() {
    avl_tree t;
    const int n = 100;
    for (int i = 1; i <= n; ++i) {
        ASSERT(t.insert(i));
        ASSERT(t.check_invariant());
    }
    ASSERT(t.size() == static_cast<std::size_t>(n));

    // Tight bound: height <= 1.44 * log2(n + 2). For n=100, that's ~9.78.
    // We'll assert a hard integer ceiling of 2 * log2(100) = ~14.
    const double log2_n = std::log2(static_cast<double>(n));
    const std::size_t loose_bound = static_cast<std::size_t>(2.0 * log2_n) + 1;
    ASSERT(t.height() <= loose_bound);

    // And a much tighter empirical bound that the proof guarantees.
    const std::size_t tight_bound = static_cast<std::size_t>(
        1.44 * std::log2(static_cast<double>(n) + 2.0)) + 1;
    ASSERT(t.height() <= tight_bound);
}

static void test_avl_large_stress_balance_bound() {
    // Insert 10000 random unique values and verify the height stays within
    // the AVL bound 1.44 * log2(n+2).
    std::mt19937 rng(0xABCD1234u);
    std::uniform_int_distribution<int> dist(0, 1000000);

    avl_tree t;
    std::unordered_set<int> seen;
    while (seen.size() < 10000) {
        int v = dist(rng);
        if (seen.insert(v).second) t.insert(v);
    }
    ASSERT(t.check_invariant());

    const double n = static_cast<double>(t.size());
    const std::size_t bound = static_cast<std::size_t>(
        1.44 * std::log2(n + 2.0)) + 1;
    ASSERT(t.height() <= bound);
}

static void test_avl_random_insert_erase_invariant() {
    avl_tree                           t;
    std::unordered_set<int>            shadow;
    std::mt19937                       rng(0x5A17CAFEu);
    std::uniform_int_distribution<int> val_dist(0, 5000);

    // Phase 1: inserts dominated.
    for (int i = 0; i < 4000; ++i) {
        int v = val_dist(rng);
        bool a = t.insert(v);
        bool b = shadow.insert(v).second;
        ASSERT(a == b);
        ASSERT(t.check_invariant());
    }
    // Phase 2: erases dominated.
    for (int i = 0; i < 4000; ++i) {
        int v = val_dist(rng);
        bool a = t.erase(v);
        bool b = (shadow.erase(v) != 0);
        ASSERT(a == b);
        ASSERT(t.check_invariant());
    }
    ASSERT(t.size() == shadow.size());
}

// ---------------------------------------------------------------------------

int main() {
    std::printf("tree tests:\n");

    std::printf(" bst (unbalanced):\n");
    RUN(test_empty_tree<bst>);
    RUN(test_single_insert<bst>);
    RUN(test_insert_duplicate<bst>);
    RUN(test_insert_many_and_contains<bst>);
    RUN(test_erase_leaf_one_child_two_children<bst>);
    RUN(test_erase_all_empties_tree<bst>);
    RUN(test_erase_absent_returns_false<bst>);
    RUN(test_stress_random_ops<bst>);
    RUN(test_to_ascii_contains_values<bst>);
    RUN(test_bst_sorted_insert_is_degenerate);
    RUN(test_bst_random_insert_is_log_height);

    std::printf(" avl:\n");
    RUN(test_empty_tree<avl_tree>);
    RUN(test_single_insert<avl_tree>);
    RUN(test_insert_duplicate<avl_tree>);
    RUN(test_insert_many_and_contains<avl_tree>);
    RUN(test_erase_leaf_one_child_two_children<avl_tree>);
    RUN(test_erase_all_empties_tree<avl_tree>);
    RUN(test_erase_absent_returns_false<avl_tree>);
    RUN(test_stress_random_ops<avl_tree>);
    RUN(test_to_ascii_contains_values<avl_tree>);
    RUN(test_avl_rotation_cases_single_and_double);
    RUN(test_avl_sorted_insert_stays_balanced);
    RUN(test_avl_large_stress_balance_bound);
    RUN(test_avl_random_insert_erase_invariant);

    std::printf("  OK\n");
    return 0;
}
