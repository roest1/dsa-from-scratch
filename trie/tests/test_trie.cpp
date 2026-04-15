#include "trie.hpp"

#include <algorithm>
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

static void test_empty_trie() {
    trie t;
    ASSERT(t.empty());
    ASSERT(t.size() == 0);
    ASSERT(!t.contains(""));
    ASSERT(!t.contains("anything"));
    int v = -1;
    ASSERT(!t.get("anything", &v));
    ASSERT(v == -1);
    ASSERT(!t.starts_with("a"));
    ASSERT(t.keys_with_prefix("").empty());
    // Only the root node is allocated in an empty trie.
    ASSERT(t.node_count() == 1);
}

static void test_insert_contains_get_roundtrip() {
    trie t;
    t.insert("apple", 1);
    t.insert("banana", 2);
    t.insert("cherry", 3);

    ASSERT(t.size() == 3);
    ASSERT(t.contains("apple"));
    ASSERT(t.contains("banana"));
    ASSERT(t.contains("cherry"));
    ASSERT(!t.contains("grape"));

    int v = 0;
    ASSERT(t.get("apple", &v) && v == 1);
    ASSERT(t.get("banana", &v) && v == 2);
    ASSERT(t.get("cherry", &v) && v == 3);
    ASSERT(!t.get("durian", &v));
    // Previous value is untouched on miss.
    ASSERT(v == 3);
}

static void test_insert_overwrites() {
    trie t;
    t.insert("key", 1);
    ASSERT(t.size() == 1);
    t.insert("key", 42);
    ASSERT(t.size() == 1);
    int v = 0;
    ASSERT(t.get("key", &v) && v == 42);
}

static void test_prefix_that_is_not_a_key() {
    // "app" is a prefix of "apple" but only "apple" is stored.
    trie t;
    t.insert("apple", 7);
    ASSERT(t.contains("apple"));
    ASSERT(!t.contains("app"));
    ASSERT(!t.contains("appl"));
    ASSERT(!t.contains("a"));
    ASSERT(!t.contains(""));
    // But the prefix path does exist in the tree — starts_with should say so.
    ASSERT(t.starts_with("app"));
    ASSERT(t.starts_with("a"));
    ASSERT(t.starts_with("apple"));
    ASSERT(!t.starts_with("b"));
    ASSERT(!t.starts_with("apples"));
}

static void test_prefix_of_prefix_both_findable() {
    // Both "app" and "apple" are stored. Both must be individually findable.
    trie t;
    t.insert("app", 1);
    t.insert("apple", 2);
    ASSERT(t.size() == 2);
    int v = 0;
    ASSERT(t.get("app", &v) && v == 1);
    ASSERT(t.get("apple", &v) && v == 2);
    ASSERT(t.contains("app"));
    ASSERT(t.contains("apple"));
    ASSERT(!t.contains("appl"));
    ASSERT(!t.contains("a"));
}

static void test_empty_string_key() {
    // The empty string is a legal key; it lives at the root.
    trie t;
    ASSERT(!t.contains(""));
    t.insert("", 99);
    ASSERT(t.contains(""));
    int v = 0;
    ASSERT(t.get("", &v) && v == 99);
    ASSERT(t.size() == 1);
    // Empty prefix after an empty-key insertion should return a single result.
    auto ks = t.keys_with_prefix("");
    ASSERT(ks.size() == 1);
    ASSERT(ks[0] == "");
    ASSERT(t.erase(""));
    ASSERT(!t.contains(""));
    ASSERT(t.empty());
}

static void test_starts_with_cases() {
    trie t;
    t.insert("car", 1);
    t.insert("card", 2);
    t.insert("care", 3);
    t.insert("dog", 4);

    // Prefix of something stored.
    ASSERT(t.starts_with("ca"));
    ASSERT(t.starts_with("car"));
    ASSERT(t.starts_with("card"));
    ASSERT(t.starts_with("care"));
    ASSERT(t.starts_with("d"));
    ASSERT(t.starts_with("dog"));
    // Not a prefix of anything.
    ASSERT(!t.starts_with("cat"));
    ASSERT(!t.starts_with("cars"));
    ASSERT(!t.starts_with("e"));
    // Empty prefix: yes while nonempty.
    ASSERT(t.starts_with(""));
}

static void test_keys_with_prefix_sorted() {
    trie t;
    // Insert in deliberately scrambled order.
    t.insert("banana", 1);
    t.insert("band", 2);
    t.insert("ban", 3);
    t.insert("bandana", 4);
    t.insert("apple", 5);
    t.insert("bandit", 6);

    auto ban = t.keys_with_prefix("ban");
    std::vector<std::string> expected_ban = {
        "ban", "banana", "band", "bandana", "bandit"};
    ASSERT(ban == expected_ban);

    auto band = t.keys_with_prefix("band");
    std::vector<std::string> expected_band = {"band", "bandana", "bandit"};
    ASSERT(band == expected_band);

    auto none = t.keys_with_prefix("zoo");
    ASSERT(none.empty());

    auto all = t.keys_with_prefix("");
    std::vector<std::string> expected_all = {
        "apple", "ban", "banana", "band", "bandana", "bandit"};
    ASSERT(all == expected_all);
}

static void test_erase_basic() {
    trie t;
    t.insert("apple", 1);
    t.insert("app",   2);
    t.insert("apply", 3);
    t.insert("apricot", 4);
    ASSERT(t.size() == 4);

    // Erasing a missing key is a no-op and returns false.
    ASSERT(!t.erase("zebra"));
    ASSERT(t.size() == 4);

    // Erasing "apple" must not disturb "app" or "apply".
    ASSERT(t.erase("apple"));
    ASSERT(t.size() == 3);
    ASSERT(!t.contains("apple"));
    ASSERT(t.contains("app"));
    ASSERT(t.contains("apply"));
    ASSERT(t.contains("apricot"));

    // Erasing "app" must not disturb "apply".
    ASSERT(t.erase("app"));
    ASSERT(t.size() == 2);
    ASSERT(!t.contains("app"));
    ASSERT(t.contains("apply"));
    // starts_with("app") still true because "apply" still hangs off that path.
    ASSERT(t.starts_with("app"));

    // Erasing the last key under the "ap" branch should prune the whole
    // branch. We check this by comparing node counts before and after erasing
    // all "ap*" keys.
    const std::size_t before = t.node_count();
    ASSERT(t.erase("apply"));
    ASSERT(t.erase("apricot"));
    ASSERT(t.empty());
    const std::size_t after = t.node_count();
    // Only the root should remain.
    ASSERT(after == 1);
    ASSERT(after < before);
}

static void test_erase_pruning_does_not_touch_siblings() {
    // "cat" and "car" share "ca". Erasing "cat" must leave "car" reachable
    // and must not prune the "ca" prefix node.
    trie t;
    t.insert("cat", 1);
    t.insert("car", 2);
    ASSERT(t.erase("cat"));
    ASSERT(!t.contains("cat"));
    ASSERT(t.contains("car"));
    ASSERT(t.starts_with("ca"));
    int v = 0;
    ASSERT(t.get("car", &v) && v == 2);
}

static void test_erase_overwrite_roundtrip() {
    // Insert, erase, reinsert should behave like a fresh insert.
    trie t;
    t.insert("key", 1);
    ASSERT(t.erase("key"));
    ASSERT(!t.contains("key"));
    ASSERT(t.empty());
    t.insert("key", 2);
    int v = 0;
    ASSERT(t.get("key", &v) && v == 2);
    ASSERT(t.size() == 1);
}

// Generate a random lowercase string of length in [1, max_len].
static std::string random_word(std::mt19937& rng, std::size_t max_len) {
    std::uniform_int_distribution<std::size_t> len_dist(1, max_len);
    std::uniform_int_distribution<int>         ch_dist(0, 25);
    const std::size_t                          n = len_dist(rng);
    std::string                                s;
    s.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        s.push_back(static_cast<char>('a' + ch_dist(rng)));
    }
    return s;
}

static void test_stress_random_insert_contains() {
    std::mt19937                        rng(0xC0FFEEu);
    trie                                t;
    std::unordered_set<std::string>     seen;
    std::vector<std::pair<std::string, int>> kv;
    kv.reserve(10000);

    for (int i = 0; i < 12000; ++i) {
        std::string k = random_word(rng, 12);
        if (seen.insert(k).second) {
            t.insert(k, i);
            kv.emplace_back(k, i);
        }
    }

    ASSERT(t.size() == kv.size());
    for (const auto& p : kv) {
        int v = -1;
        ASSERT(t.get(p.first, &v));
        ASSERT(v == p.second);
    }
}

static void test_stress_random_erase_preserves_survivors() {
    std::mt19937                        rng(0xDECAFBADu);
    trie                                t;
    std::vector<std::pair<std::string, int>> kv;
    std::unordered_set<std::string>     seen;

    // Build up ~6000 unique keys.
    for (int i = 0; i < 8000 && kv.size() < 6000; ++i) {
        std::string k = random_word(rng, 10);
        if (seen.insert(k).second) {
            t.insert(k, i);
            kv.emplace_back(k, i);
        }
    }

    // Delete half of them in random order; track which survive.
    std::shuffle(kv.begin(), kv.end(), rng);
    const std::size_t cut = kv.size() / 2;
    for (std::size_t i = 0; i < cut; ++i) {
        ASSERT(t.erase(kv[i].first));
    }

    ASSERT(t.size() == kv.size() - cut);

    // Every deleted key is gone.
    for (std::size_t i = 0; i < cut; ++i) {
        ASSERT(!t.contains(kv[i].first));
    }
    // Every surviving key is still there with its original value.
    for (std::size_t i = cut; i < kv.size(); ++i) {
        int v = -1;
        ASSERT(t.get(kv[i].first, &v));
        ASSERT(v == kv[i].second);
    }

    // Prefix invariant: keys_with_prefix("") must equal the sorted set of
    // surviving keys.
    std::vector<std::string> expected;
    expected.reserve(kv.size() - cut);
    for (std::size_t i = cut; i < kv.size(); ++i) {
        expected.push_back(kv[i].first);
    }
    std::sort(expected.begin(), expected.end());
    auto got = t.keys_with_prefix("");
    ASSERT(got == expected);
}

static void test_prefix_enumeration_matches_linear_scan() {
    // Random corpus, then for several prefixes verify trie output equals a
    // brute-force linear filter — in sorted order.
    std::mt19937                        rng(0xBEEF0042u);
    trie                                t;
    std::vector<std::string>            corpus;
    std::unordered_set<std::string>     seen;
    for (int i = 0; i < 3000; ++i) {
        std::string k = random_word(rng, 8);
        if (seen.insert(k).second) {
            t.insert(k, i);
            corpus.push_back(k);
        }
    }
    std::sort(corpus.begin(), corpus.end());

    const std::vector<std::string> prefixes = {
        "a", "ab", "ba", "zz", "qq", "", "hello", "x"};
    for (const auto& pfx : prefixes) {
        std::vector<std::string> expected;
        for (const auto& k : corpus) {
            if (k.size() >= pfx.size()
                && k.compare(0, pfx.size(), pfx) == 0) {
                expected.push_back(k);
            }
        }
        auto got = t.keys_with_prefix(pfx);
        ASSERT(got == expected);
    }
}

static void test_move_construction_and_assignment() {
    trie a;
    a.insert("hello", 1);
    a.insert("world", 2);

    trie b(std::move(a));
    ASSERT(b.size() == 2);
    ASSERT(b.contains("hello"));
    ASSERT(b.contains("world"));
    ASSERT(a.empty());  // moved-from is empty but usable

    trie c;
    c.insert("temp", 5);
    c = std::move(b);
    ASSERT(c.size() == 2);
    ASSERT(c.contains("hello"));
    ASSERT(c.contains("world"));
    ASSERT(!c.contains("temp"));
    ASSERT(b.empty());
}

int main() {
    std::printf("trie tests:\n");

    RUN(test_empty_trie);
    RUN(test_insert_contains_get_roundtrip);
    RUN(test_insert_overwrites);
    RUN(test_prefix_that_is_not_a_key);
    RUN(test_prefix_of_prefix_both_findable);
    RUN(test_empty_string_key);
    RUN(test_starts_with_cases);
    RUN(test_keys_with_prefix_sorted);
    RUN(test_erase_basic);
    RUN(test_erase_pruning_does_not_touch_siblings);
    RUN(test_erase_overwrite_roundtrip);
    RUN(test_stress_random_insert_contains);
    RUN(test_stress_random_erase_preserves_survivors);
    RUN(test_prefix_enumeration_matches_linear_scan);
    RUN(test_move_construction_and_assignment);

    std::printf("  OK\n");
    return 0;
}
