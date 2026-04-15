# Trie

A trie is a tree in which every stored key is a path from the root, one edge per character. The name comes from *re**trie**val*, and was coined by Fredkin in 1960. It is the canonical data structure for the question "give me everything that starts with `app`" — the question that autocomplete, IP-routing tables, spell-checkers, dictionary compression, T9 text entry, and bioinformatics sequence lookup all boil down to.

If you squint, a hash table and a trie are almost opposites. A hash table takes your key, runs it through a randomizing function, and scatters it. It is **fantastic** at answering *"is this exact key stored?"* and **terrible** at answering anything else, because the randomization has thrown away all the structure of the key. A trie does the opposite: it keeps every prefix as an explicit tree path, so every prefix question is a walk, and every exact-key question is also a walk — just a longer one. That walk costs O(L) in the length of the key, while the hash table's exact-key lookup is O(1) expected. You pay a little on point lookups to get a lot back on prefix work.

This chapter builds a **standard 26-child pointer trie** for lowercase-ASCII keys mapping to `int` values. It is the textbook version — `std::array<Node*, 26>` per node, no compression, no adaptive sizing. The payoff is that the code is short enough to fit on two screens and every claim in the analysis can be traced directly to a line of source. The benchmark at the end then shows the tradeoff in measured nanoseconds.

The implementation is in [`src/trie.hpp`](src/trie.hpp). It is a single header, ~200 lines.

## The interface

```cpp
class trie {
public:
    void insert(const std::string& key, int value);            // O(L)
    bool contains(const std::string& key) const;               // O(L)
    bool get(const std::string& key, int* out) const;          // O(L)
    bool erase(const std::string& key);                        // O(L)
    bool starts_with(const std::string& prefix) const;         // O(|prefix|)
    std::vector<std::string>                                   // O(|prefix| + |output|)
         keys_with_prefix(const std::string& prefix) const;
    std::size_t size()  const noexcept;                        // O(1)
    bool        empty() const noexcept;                        // O(1)
};
```

`insert` overwrites. `erase` returns whether the key was present and prunes branches that become empty. `keys_with_prefix` returns its results in lexicographic order, which falls out of traversing children `a..z` in index order — no separate sort is needed.

The alphabet is hard-coded to lowercase `'a'..'z'`. Keys containing any other byte are rejected by the public API. This keeps the node representation fixed and cache-friendly. A more general trie would parameterize the alphabet size, or use a hash map of children per node, or skip empty children with a bitmap.

## Structure

Each node holds 26 child pointers and an optional value:

```cpp
struct Node {
    std::array<Node*, 26> children{};   // index 0..25 for 'a'..'z'
    int  value     = 0;
    bool has_value = false;
};
```

A trie storing `{cat, car, card, care, cup}` looks like this. Boxes with `*` mark nodes that carry a value; all others are routing-only:

```
                        (root)
                          |
                          c
                          |
                         (.)
                        / \
                       a   u
                       |   |
                      (.) (.)
                      / \   \
                     r   t   p
                     |   |   |
                    (*) (*) (*)   <- "car", "cat", "cup"
                    / \
                   d   e
                   |   |
                  (*) (*)         <- "card", "care"
```

Two things to notice. First, common prefixes are shared: all five keys share the `c` edge, "car", "card", "care" share the `ca r` path, and no `c…` prefix is stored twice. That sharing is the whole point of the structure. Second, the path from the root spells the key — there is no hash, no randomization, no lookup table. Just a walk.

A key that is a proper prefix of another key (like `app` when `apple` is also stored) is represented by marking the intermediate node with `has_value = true`. The path to that node is a complete key and *also* a step on the path to a longer key. This is why the test suite has a test called `test_prefix_of_prefix_both_findable`.

## Invariants

Tested in [`tests/test_trie.cpp`](tests/test_trie.cpp):

1. **Path equals key.** For every stored key `k`, walking the `root → root.children[k[0]-'a'] → …` path ends at a node with `has_value = true` whose `value` equals the value that was last inserted for `k`. Tested in `test_insert_contains_get_roundtrip`, `test_insert_overwrites`, `test_stress_random_insert_contains`.

2. **Prefix-of-prefix.** Storing both `app` and `apple` makes both individually findable. Tested in `test_prefix_of_prefix_both_findable`.

3. **`contains` vs `starts_with` are distinct.** `contains(p)` is true only if `p` was explicitly inserted; `starts_with(p)` is true if any stored key begins with `p`. A stored "apple" does **not** make `contains("app")` return true. Tested in `test_prefix_that_is_not_a_key` and `test_starts_with_cases`.

4. **Sorted enumeration.** `keys_with_prefix(p)` returns its output in lexicographic order, with no redundant sort step. Tested in `test_keys_with_prefix_sorted` and cross-checked against brute-force filtering in `test_prefix_enumeration_matches_linear_scan`.

5. **Erase prunes empty branches.** After `erase(k)`, any node that now has no value and no children is deleted. A sequence of erases that removes every key must leave only the root node allocated. Tested in `test_erase_basic` (comparing `node_count()` before and after) and `test_erase_pruning_does_not_touch_siblings`.

6. **Erase preserves siblings and ancestors.** Erasing `"cat"` must not affect `"car"`. Erasing `"apple"` must not affect `"app"` or `"apply"`. Tested in `test_erase_basic`, `test_erase_pruning_does_not_touch_siblings`, and the fuzz test `test_stress_random_erase_preserves_survivors`, which inserts thousands of random keys, deletes half, and verifies that every survivor is still present with its original value.

## Derived complexity

### `insert`, `contains`, `get`, `erase`: O(L)

Let `L` be the length of the key. Each of these operations walks the root-to-leaf path for the key, taking **exactly one array-indexed step per character**:

```cpp
for (char c : key) {
    std::size_t idx = c - 'a';
    n = n->children[idx];   // O(1) per step
    if (!n) return nullptr; // early out on miss
}
```

No comparisons against other keys, no hash computation over the whole string, no collision walks. Each step is a constant-cost array index. The total work is `L` constant-cost steps, so the operation is **O(L)**.

This is worth dwelling on, because it's the most misunderstood complexity in the whole data-structures zoo:

- It is **not** O(log N). There's no tree of keys being bisected; `N` doesn't appear at all.
- It is **not** O(1). The work grows with the length of the key. A key twice as long takes twice as long to look up.
- It is **not** the same as a hash table's O(1). A hash table's "O(1)" silently includes hashing the whole key, which is itself O(L). So in both structures the real cost scales with L, but the constants are very different. The trie does L pointer chases; the hash table does one hash pass over L bytes plus one string compare on the bucket. In practice the hash table wins on exact lookups because its inner loop — hashing and comparing bytes — is extremely cache-friendly and branch-predictable, while the trie's pointer chase is a classic cache-miss machine. The bench section below shows the gap: ~5x on our hardware.

`insert` and `erase` are O(L) for the same reason — a single walk of length `L`, plus a constant amount of allocation or pruning per level. The pruning on `erase` runs in a recursive post-order pass up the same path, so it adds at most a constant factor.

### `starts_with(prefix)`: O(|prefix|)

Walk the trie along the prefix. If the walk falls off (a needed child is null), return false. If the walk finishes at a node that itself has a value or has any descendant value, return true. In the worst case — when we reach a node whose subtree is sparse — the "has any descendant" check walks until it finds the first stored key, which is another `O(L)` traversal bounded by the deepest key below that node. In practice (and in the tests) every non-null subtree has a value quickly, so this degenerates to `O(|prefix|)`.

### `keys_with_prefix(prefix)`: O(|prefix| + |output|)

Two steps. First, walk to the prefix node, which is `O(|prefix|)`. Second, do a DFS of that node's subtree to collect every marked key. The DFS visits each output key once, and appends its suffix characters to a shared buffer, yielding an output list of `m` strings with total character count `S`. The total work is `O(|prefix| + S)`, which simplifies to `O(|prefix| + |output|)` if we count each output key as a unit — the length factor is folded in because each character emitted corresponds to exactly one DFS step.

**This is the killer property.** A hash table has no prefix machinery whatsoever: to answer the same question it must iterate every entry and check `key.compare(0, p.size(), p) == 0` for each one. That's `O(N · |prefix|)` per query, independent of how few keys actually match. The trie touches only the matching subtree; the hash table touches everything. The benchmark below quantifies this as a **56x** speedup for short prefixes with ~137 matches per query and a **5400x** speedup for long prefixes with ~1 match per query. Nothing else in this chapter moves the needle like that.

### Memory

A node holds 26 pointers plus a value and a flag. On a 64-bit system that's `26 × 8 + 4 + 1 = 213` bytes, padded by the compiler to 216 or so. The worst case is every key shares no prefix with any other key, in which case we allocate one node per character of every key: `N · L` nodes, `~216 · N · L` bytes. For `N = 200,000` keys of length 10–16, that's on the order of hundreds of megabytes — and the benchmark confirms it (see below).

In practice the structure is much smaller, because any shared prefix — even a two-character one — shares its nodes among all descendant keys. The root level alone is shared by every key in the entire trie. The second level is shared by every key with the same first character (on average `N / 26`). Compression effects like this are why real-world tries storing English words are much smaller than their worst-case bound — but **our** benchmark uses uniformly random strings, so there's almost no sharing past the first couple of levels and the memory footprint is close to worst case. That's honest: it makes the "memory pressure" column of the tradeoff table expensive, which is where the trie genuinely loses.

For tighter memory there are two classical compactions:

- **Radix tree / Patricia trie** (Morrison, 1968): compress runs of single-child nodes into a single node carrying a string fragment. Any chain of nodes with one child each — very common — collapses to a single labeled edge. Memory becomes `O(N · L / compression_factor)`, and the compression factor depends on the prefix structure of the data.
- **Double-array trie** (Aoe, 1989): store the child table as two arrays indexed by a packing scheme. Near-zero per-node overhead at the cost of an intricate insertion algorithm.

This chapter does not implement either. The point of this chapter is the standard 26-child trie done carefully, because that's the version you need to understand before you can profitably study the compact ones.

## Benchmark

From `make bench`, measured on x86-64 Linux (WSL2) with g++ 11 `-O2`, **N = 200,000** random lowercase strings of length 8–16, seeded from `0xC0FFEE`:

```
=== 1. insert throughput ===
  trie::insert                      896.9 ns/op
  unordered_map::emplace            115.5 ns/op

=== 2. point lookup (hit) ===
  trie::get                         214.7 ns/op
  unordered_map::find                49.2 ns/op
  (hash table expected to win here)

=== 3. point lookup (miss) ===
  trie::get                          53.6 ns/op
  unordered_map::find                50.7 ns/op

=== 4a. prefix enumeration, short prefixes (len 2-3), 200 queries ===
  trie::keys_with_prefix            15.09 ms total, 27345 matches
  unordered_map linear scan        847.99 ms total, 27345 matches
  trie speedup: 56.2x

=== 4b. prefix enumeration, long prefixes (len 5-8), 200 queries ===
  trie::keys_with_prefix             0.14 ms total,   200 matches
  unordered_map linear scan        775.66 ms total,   200 matches
  trie speedup: 5400.7x

=== memory ===
  trie nodes allocated:       1,780,343
  trie bytes (upper bound):   ~366.7 MB
  unordered_map size:         200,000 entries
```

### What the numbers show

**1. The hash table wins on point lookups, by about 4x.** At 49.2 ns vs 214.7 ns per hit, `std::unordered_map::find` is roughly four times faster than `trie::get`. This is exactly what we expected: for a single known key, the hash table runs a tight byte-level hash, jumps to one bucket, and does one string compare. The trie does 12 dependent pointer chases (the mean key length is 12), each of which is a potential cache miss because sibling nodes in an unbalanced random trie are scattered across the heap. The *work* is similar at the instruction level, but the memory-access pattern is much worse. On the miss workload (53.6 ns vs 50.7 ns) the gap almost closes, because the trie falls off the path early while the hash table still has to hash the whole key.

**2. The hash table wins on insert by about 8x.** This is the trie's most expensive workload by far — 896.9 ns per insert, against 115.5 ns for the hash table. Every insert allocates up to 12 new `Node` structures via `new`, each of which calls the system allocator and zeroes 216 bytes. The hash table reuses slots in a single contiguous bucket array with amortized O(1) growth. The lesson: **if your workload is insert-heavy and prefix-cold, the trie is the wrong tool.** A custom node-pool allocator would close much of this gap — every node is the same size and has the same lifetime as the trie, so a slab allocator would be ideal — but this chapter deliberately uses plain `new`/`delete` so the numbers reflect what a straightforward implementation actually does.

**3. The trie wins on prefix enumeration by one to four orders of magnitude.** This is the entire point of the chapter.

For **short prefixes** (length 2–3) with about 137 matches per query on average, the trie takes 15 ms for 200 queries — roughly 75 microseconds per query. The hash table takes 848 ms — 4.2 ms per query. That's a **56x** speedup, and the ratio is dominated by the fact that the hash table must walk every one of its 200,000 entries for every query, even though only ~137 of them match.

For **long prefixes** (length 5–8) with about 1 match per query, the gap becomes absurd: **5400x**. The trie takes 140 microseconds to answer 200 queries — about 700 nanoseconds each, essentially the cost of walking 5 to 8 pointers down the tree. The hash table still has to scan all 200,000 entries per query and runs a string-prefix compare on each one, finding almost nothing. Its time is nearly identical to the short-prefix case (776 ms vs 848 ms) because the work scales with N, not with output size.

This is the shape of the payoff: as queries get more selective, the hash table's wasted work stays constant while the trie's total work shrinks to just the output. Autocomplete, dictionary-completion, and IP-prefix lookup workloads live in exactly this regime.

**4. Memory is the trie's real cost.** We allocated 1.78 million nodes to store 200,000 keys — about 8.9 nodes per key. At ~216 bytes per node that's roughly 370 MB, versus a few tens of megabytes for the hash table's bucket array plus the strings. On random inputs with little shared prefix structure, this is the worst case. For natural-language corpora (which share huge amounts of structure at the top levels) the node count per key is much lower, often under 2.

**5. Our trie's point-lookup loss is not an implementation bug.** It's a structural property of pointer-based digital trees on random data. If you need to close that gap, you change the *representation* — a radix/patricia tree, a double-array trie, or a compressed child table — not the algorithm. The chapter's version is honest about the tradeoff: it's slower on point lookups in exchange for being catastrophically faster on prefix queries and for having an especially simple, easy-to-verify implementation.

## Tries vs hash tables vs sorted vectors

| Operation                      | trie                  | `unordered_map<string,int>` | sorted `vector<string>`  |
| ------------------------------ | --------------------- | --------------------------- | ------------------------ |
| Exact lookup                   | O(L), pointer chase   | O(L), one hash + one compare | O(L · log N), binary search |
| Insert                         | O(L), many allocations| O(L) amortized, one alloc   | O(N) (shift)             |
| Erase                          | O(L) + pruning        | O(L) amortized              | O(N)                     |
| Prefix test `starts_with(p)`   | **O(\|p\|)**          | O(N · \|p\|), linear scan   | O(log N) to find range   |
| Prefix enumeration             | **O(\|p\| + \|output\|)** | O(N · \|p\|)            | O(log N + \|output\|)    |
| Ordered iteration              | yes (DFS of tree)     | no                          | yes                      |
| Memory (random strings)        | heavy, O(N · L) nodes | O(N) entries + hash table   | O(total chars)           |
| Memory (natural-language)      | moderate (prefixes shared) | same as random         | tight                    |

A **sorted vector** deserves the third column because it is frequently the best structure for this problem and gets forgotten. If your key set is known up front and rarely changes, dump the keys into a vector, sort once, and use `std::lower_bound` / `std::upper_bound` to find the half-open range for a prefix. Prefix enumeration is then `O(log N + |output|)` with tiny constants and near-zero memory overhead. The sorted vector loses only when you need frequent insertions or erasures.

The summary is: **hash tables for arbitrary exact-lookup, tries for prefix queries on mutable key sets, sorted vectors for prefix queries on immutable key sets.** No one of them dominates the other two across all workloads, which is why all three exist.

## When not to use a trie

- **Small N.** A sorted vector of 100 strings beats a trie on everything except insertion, and even then only by a constant factor that's dwarfed by cache effects.
- **Keys with no prefix structure.** UUIDs, random hashes, numeric IDs — the interior of the tree is never shared, memory blows up, and you get hash-table semantics at trie cost. Use a hash map.
- **Large alphabet.** 26 works, 256 is painful, full Unicode is ruinous. A pointer per possible child gets expensive fast. Switch to a map-of-children or a radix representation.
- **Memory pressure.** The 216-byte-per-node cost of a 26-child pointer trie is a lot. On workloads where memory is the bottleneck and prefix queries are rare, use a hash map with tombstones or a compact radix tree.
- **Point lookups dominate the workload.** If more than ~95% of your queries are exact-key lookups and you don't care about prefixes, the hash table is simply faster (our benchmark puts it at ~4x).
- **You need persistent / immutable variants.** Array-backed structures like hash tables are easier to snapshot or copy-on-write. Persistent tries exist (they're the basis of Clojure's `PersistentHashMap`), but they require far more care than the version in this chapter.

## References

- **Fredkin, E.** (1960). *Trie memory*. Communications of the ACM, 3(9), 490–499. The paper that introduced the structure and coined the word — from *retrieval*, and famously pronounced "tree" by Fredkin and "try" by almost everyone since.
- **Knuth, D. E.** *The Art of Computer Programming*, Vol. 3, §6.3: "Digital Searching". The canonical treatment, including the complexity analysis for sparse and dense tries and the bridge to radix trees.
- **Sedgewick, R. & Wayne, K.** *Algorithms*, 4th ed., §5.2: "Tries". A gentler, visual introduction with both R-way tries (our version, generalized to any alphabet size R) and ternary search tries.
- **Morrison, D. R.** (1968). *PATRICIA — Practical Algorithm To Retrieve Information Coded In Alphanumeric*. Journal of the ACM, 15(4), 514–534. The radix-compression variant: collapse single-child chains into labeled edges. Essential when memory matters.
- **Aoe, J.** (1989). *An efficient digital search algorithm by using a double-array structure*. IEEE Transactions on Software Engineering, 15(9), 1066–1077. The memory-compact alternative that packs the child table into two parallel arrays.
- **Heinz, S., Zobel, J. & Williams, H. E.** (2002). *Burst tries: a fast, efficient data structure for string keys*. ACM TOIS, 20(2). Shows that a hybrid trie-plus-bucket structure often beats both pure tries and hash tables on real text workloads. A humbling read if you think "the textbook data structure is always best."

## Build

```
make         # build test and bench
make test    # run unit tests
make bench   # run benchmark (takes a few seconds)
make clean
```
