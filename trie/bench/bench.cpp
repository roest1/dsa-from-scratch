// Trie benchmark: compares our trie against std::unordered_map<string,int>
// on four workloads:
//
//   1. Insert throughput              — N random strings
//   2. Point lookup (hit)             — look up each stored key
//   3. Point lookup (miss)            — look up N unseen random keys
//   4. Prefix enumeration             — for each of K prefixes, enumerate all
//                                       stored keys beginning with it
//
// The trie is expected to lose at (2) and (3) — hash tables are genuinely
// faster for single-key point lookups — and to win overwhelmingly at (4),
// where the hash table has no choice but to scan every entry and string-
// compare the prefix. That gap is the reason to use a trie.
//
// Reproducible: all keys are drawn from a seeded mt19937, and the same key
// set is used for both structures.

#include "trie.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

static double now_ns() {
    using clock = std::chrono::steady_clock;
    return static_cast<double>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            clock::now().time_since_epoch())
            .count());
}

static std::string random_word(std::mt19937& rng, std::size_t min_len,
                               std::size_t max_len) {
    std::uniform_int_distribution<std::size_t> len_dist(min_len, max_len);
    std::uniform_int_distribution<int>         ch_dist(0, 25);
    const std::size_t                          n = len_dist(rng);
    std::string                                s;
    s.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        s.push_back(static_cast<char>('a' + ch_dist(rng)));
    }
    return s;
}

static std::vector<std::string> make_unique_corpus(std::size_t n,
                                                   std::uint64_t seed,
                                                   std::size_t min_len = 8,
                                                   std::size_t max_len = 16) {
    std::mt19937                    rng(static_cast<std::uint32_t>(seed));
    std::unordered_set<std::string> seen;
    std::vector<std::string>        out;
    out.reserve(n);
    while (out.size() < n) {
        std::string s = random_word(rng, min_len, max_len);
        if (seen.insert(s).second) out.push_back(std::move(s));
    }
    return out;
}

int main(int argc, char** argv) {
    std::size_t N = 200'000;
    if (argc > 1) N = static_cast<std::size_t>(std::atoll(argv[1]));

    std::printf("trie benchmark: N=%zu random lowercase strings, length 8..16\n",
                N);
    std::printf("comparing `trie` vs `std::unordered_map<std::string,int>`\n\n");

    auto keys  = make_unique_corpus(N, 0xC0FFEEu);
    auto miss  = make_unique_corpus(N, 0xFEEDFACEu);  // disjoint with high prob
    // Remove any accidental collisions between the two key sets so miss-
    // lookups are genuinely misses.
    {
        std::unordered_set<std::string> k(keys.begin(), keys.end());
        miss.erase(std::remove_if(miss.begin(), miss.end(),
                                  [&](const std::string& s) {
                                      return k.count(s) != 0;
                                  }),
                   miss.end());
    }

    // ---- 1. Insert throughput ------------------------------------------------
    double t0 = now_ns();
    trie tr;
    for (const auto& k : keys) tr.insert(k, 1);
    double t1 = now_ns();

    double t2 = now_ns();
    std::unordered_map<std::string, int> um;
    um.reserve(N);
    for (const auto& k : keys) um.emplace(k, 1);
    double t3 = now_ns();

    const double trie_insert_ns = (t1 - t0) / static_cast<double>(N);
    const double um_insert_ns   = (t3 - t2) / static_cast<double>(N);

    // ---- 2. Point lookup (hit) ----------------------------------------------
    std::size_t hit_sink = 0;

    double t4 = now_ns();
    for (const auto& k : keys) {
        int v = 0;
        if (tr.get(k, &v)) hit_sink += static_cast<std::size_t>(v);
    }
    double t5 = now_ns();

    double t6 = now_ns();
    for (const auto& k : keys) {
        auto it = um.find(k);
        if (it != um.end()) hit_sink += static_cast<std::size_t>(it->second);
    }
    double t7 = now_ns();

    const double trie_hit_ns = (t5 - t4) / static_cast<double>(N);
    const double um_hit_ns   = (t7 - t6) / static_cast<double>(N);

    // ---- 3. Point lookup (miss) ---------------------------------------------
    const std::size_t M = miss.size();
    std::size_t miss_sink = 0;

    double t8 = now_ns();
    for (const auto& k : miss) {
        int v = 0;
        if (tr.get(k, &v)) ++miss_sink;
    }
    double t9 = now_ns();

    double t10 = now_ns();
    for (const auto& k : miss) {
        auto it = um.find(k);
        if (it != um.end()) ++miss_sink;
    }
    double t11 = now_ns();

    const double trie_miss_ns = (t9  - t8)  / static_cast<double>(M);
    const double um_miss_ns   = (t11 - t10) / static_cast<double>(M);

    // ---- 4. Prefix enumeration ----------------------------------------------
    // Draw K prefixes from the actual key set so we know they have matches.
    // We run two regimes:
    //   (a) short prefixes (length 2..3) — many matches per query, the
    //       hash-table's linear scan looks its least bad here because much
    //       of its time goes into copying/sorting results.
    //   (b) long prefixes (length 5..8) — few matches per query, the hash
    //       table wastes almost all of its time on string prefix compares
    //       that fail immediately. This is where the trie wins big.
    // Each prefix is executed once against each structure. Total time and
    // total match count are reported.
    const std::size_t K = 200;
    std::mt19937      prng(0x50BEEF42u);
    std::uniform_int_distribution<std::size_t> idx_dist(0, N - 1);

    auto make_prefixes =
        [&](std::size_t lo, std::size_t hi) {
            std::uniform_int_distribution<std::size_t> plen_dist(lo, hi);
            std::vector<std::string>                   v;
            v.reserve(K);
            for (std::size_t i = 0; i < K; ++i) {
                const std::string& k = keys[idx_dist(prng)];
                v.push_back(k.substr(0, plen_dist(prng)));
            }
            return v;
        };

    auto run_prefix = [&](const std::vector<std::string>& prefixes,
                          double& trie_ms, double& um_ms,
                          std::size_t& trie_matches,
                          std::size_t& um_matches) {
        double a0 = now_ns();
        trie_matches = 0;
        for (const auto& p : prefixes) {
            auto v = tr.keys_with_prefix(p);
            trie_matches += v.size();
        }
        double a1 = now_ns();

        double b0 = now_ns();
        um_matches = 0;
        std::vector<std::string> scratch;
        for (const auto& p : prefixes) {
            scratch.clear();
            for (const auto& kv : um) {
                const std::string& s = kv.first;
                if (s.size() >= p.size()
                    && s.compare(0, p.size(), p) == 0) {
                    scratch.push_back(s);
                }
            }
            std::sort(scratch.begin(), scratch.end());  // match trie's ordering
            um_matches += scratch.size();
        }
        double b1 = now_ns();

        trie_ms = (a1 - a0) / 1e6;
        um_ms   = (b1 - b0) / 1e6;
    };

    auto short_prefixes = make_prefixes(2, 3);
    auto long_prefixes  = make_prefixes(5, 8);

    double trie_short_ms, um_short_ms;
    std::size_t trie_short_m, um_short_m;
    run_prefix(short_prefixes, trie_short_ms, um_short_ms,
               trie_short_m, um_short_m);

    double trie_long_ms, um_long_ms;
    std::size_t trie_long_m, um_long_m;
    run_prefix(long_prefixes, trie_long_ms, um_long_ms,
               trie_long_m, um_long_m);

    const double speedup_short = um_short_ms / trie_short_ms;
    const double speedup_long  = um_long_ms  / trie_long_ms;

    // ---- Memory footprint ----------------------------------------------------
    const std::size_t trie_nodes = tr.node_count();
    // Each node is sizeof(Node), which contains array<Node*,26> + int + bool,
    // rounded up to alignment. On x86-64 that's 26*8 + 4 + 1 padded to 216
    // bytes. unordered_map memory is much harder to pin down exactly, so we
    // just report node count and let the reader multiply.
    const std::size_t trie_bytes_est = trie_nodes * sizeof(void*) * 27;
        // Upper-bound the node size at 27 pointers' worth (26 children +
        // one word for value/has_value/padding) so the estimate is
        // implementation-independent.

    // ---- Report --------------------------------------------------------------
    std::printf("=== 1. insert throughput ===\n");
    std::printf("  %-28s %10.1f ns/op\n", "trie::insert",             trie_insert_ns);
    std::printf("  %-28s %10.1f ns/op\n", "unordered_map::emplace",   um_insert_ns);
    std::printf("\n");

    std::printf("=== 2. point lookup (hit) ===\n");
    std::printf("  %-28s %10.1f ns/op\n", "trie::get",                trie_hit_ns);
    std::printf("  %-28s %10.1f ns/op\n", "unordered_map::find",      um_hit_ns);
    std::printf("  (hash table expected to win here)\n");
    std::printf("\n");

    std::printf("=== 3. point lookup (miss) ===\n");
    std::printf("  %-28s %10.1f ns/op\n", "trie::get",                trie_miss_ns);
    std::printf("  %-28s %10.1f ns/op\n", "unordered_map::find",      um_miss_ns);
    std::printf("\n");

    std::printf("=== 4a. prefix enumeration, short prefixes (len 2-3), "
                "%zu queries ===\n", K);
    std::printf("  %-28s %10.2f ms total, %zu matches\n",
                "trie::keys_with_prefix",     trie_short_ms, trie_short_m);
    std::printf("  %-28s %10.2f ms total, %zu matches\n",
                "unordered_map linear scan",  um_short_ms,   um_short_m);
    std::printf("  trie speedup: %.1fx\n", speedup_short);
    std::printf("\n");

    std::printf("=== 4b. prefix enumeration, long prefixes (len 5-8), "
                "%zu queries ===\n", K);
    std::printf("  %-28s %10.2f ms total, %zu matches\n",
                "trie::keys_with_prefix",     trie_long_ms, trie_long_m);
    std::printf("  %-28s %10.2f ms total, %zu matches\n",
                "unordered_map linear scan",  um_long_ms,   um_long_m);
    std::printf("  trie speedup: %.1fx\n", speedup_long);
    std::printf("\n");

    std::printf("=== memory ===\n");
    std::printf("  trie nodes allocated:       %zu\n", trie_nodes);
    std::printf("  trie bytes (upper bound):   %zu  (~%.1f MB)\n",
                trie_bytes_est, trie_bytes_est / (1024.0 * 1024.0));
    std::printf("  unordered_map size:         %zu entries\n", um.size());
    std::printf("\n");

    // Consume the sinks so the optimizer can't eliminate the lookup loops.
    std::printf("(sinks: hit=%zu miss=%zu trie_matches=%zu um_matches=%zu)\n",
                hit_sink, miss_sink,
                trie_short_m + trie_long_m,
                um_short_m   + um_long_m);

    return 0;
}
