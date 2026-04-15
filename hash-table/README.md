# Hash Table

A hash table is the closest thing computer science has to a cheat code: key-value lookup in *expected* O(1), no matter how big the table gets. Databases use them for indexes. Compilers use them for symbol tables. Caches use them as their entire reason for existing. They are everywhere because the alternative — search — is an order of magnitude slower in cases where you don't need order.

But "expected O(1)" is doing a lot of work in that sentence. *Expected* under what model? Over which distribution of keys? What happens when the table is 90% full? What happens when an adversary picks the keys? What happens when you delete a lot of stuff and then look up a key that was never inserted?

Those questions have answers, and the answers are different for different implementations. This chapter derives them, then measures them.

## The two variants

There are two dominant ways to resolve the central problem of a hash table — **collisions**, the event where two different keys hash to the same slot.

### Chaining

Each bucket holds a linked list of entries. On collision, you walk the list.

```
buckets  ┌───┐
   0     │ • ├──▶ [apple │ 1] ──▶ [mango │ 3]
         ├───┤
   1     │   │   (empty)
         ├───┤
   2     │ • ├──▶ [pear │ 7]
         ├───┤
   3     │ • ├──▶ [kiwi │ 2] ──▶ [peach │ 5] ──▶ [plum │ 4]
         └───┘
```

Pro: simple, degrades gracefully, deletion is easy. Con: pointer chasing wrecks cache locality, and every entry costs a heap allocation.

### Open addressing (linear probing)

All entries live in the table itself. On collision, you probe forward until you find a free slot.

```
slots    ┌─────────────┐
   0     │ apple  │ 1  │
         ├─────────────┤
   1     │ mango  │ 3  │  ← apple's second choice after hash collision
         ├─────────────┤
   2     │             │  (empty)
         ├─────────────┤
   3     │ pear   │ 7  │
         ├─────────────┤
   4     │ kiwi   │ 2  │
         ├─────────────┤
   5     │ peach  │ 5  │  ← kiwi's second choice
         ├─────────────┤
   6     │ plum   │ 4  │  ← kiwi's third choice
         └─────────────┘
```

Pro: contiguous memory, excellent cache behavior, no per-entry overhead. Con: deletion requires tombstones, clusters form, and the table degrades catastrophically as it approaches full.

Both implementations in [`src/`](src/) use FNV-1a 64-bit hashing and power-of-two capacities (so `hash & (capacity - 1)` replaces modulo).

## Invariants

Tests in [`tests/`](tests/) enforce these, not just the public API.

1. **Findability.** If `put(k, v)` returned success, a subsequent `get(k)` returns `v` — across arbitrary interleavings of `put`, `get`, `del`, and resize.
2. **Uniqueness.** No key appears twice in the table; re-putting overwrites.
3. **Size truth.** `size()` equals the number of live entries, accounting for deletions and overwrites.
4. **Chaining — bounded chain length.** Under the 0.75 resize threshold and a reasonable hash, no chain exceeds a small constant (the test asserts max < 20 for 10k keys).
5. **Open addressing — tombstone correctness.** A deleted entry must not cause lookups of later entries (in the same probe sequence) to miss. Churn cycles verify this by deleting and reinserting under adversarial ordering.
6. **Resize preservation.** A resize copies every live entry into the new table with its value intact.

## Derived complexity

The foundational assumption in every hash table analysis is **simple uniform hashing**: each key independently hashes to each of the `m` slots with probability `1/m`. This is a model, not reality — real hashes have correlations — but a good hash function gets close enough that the theoretical curves match real measurements, as the benchmark section will show.

Let `n` = number of stored entries, `m` = number of slots, `α = n/m` = load factor.

### Chaining — expected probe count

A successful search for key `k` probes the chain at `h(k)`. Under uniform hashing, the *other* `n−1` keys each land in that chain with probability `1/m`, so the expected chain length is `1 + (n−1)/m ≈ 1 + α`. On a successful search, you walk on average half of it (plus the target), so

```
E[probes | successful] = 1 + α/2
```

An unsuccessful search walks the entire chain:

```
E[probes | unsuccessful] = 1 + α
```

Both are **O(1 + α)**, which is **O(1)** as long as we keep `α` bounded via resize. This is the heart of the "expected O(1)" claim: it depends on bounding `α`, not on some magical property of hashing.

A subtlety worth seeing directly: "average chain length over occupied buckets" is **not** `α`. It is

```
E[chain length | bucket occupied] = α / (1 − e^(−α))
```

because bucket occupancy follows an approximately Poisson(α) distribution. At α = 0.75 this gives ≈ 1.421, at α = 0.95 it gives ≈ 1.549 — the measured numbers in [Benchmark](#benchmark) match these to three decimal places.

### Open addressing, linear probing — expected probe count

Knuth's classical result (TAOCP Vol. 3, §6.4) for linear probing under uniform hashing:

```
E[probes | successful]   = (1/2) · (1 + 1/(1−α))
E[probes | unsuccessful] = (1/2) · (1 + 1/(1−α)²)
```

Two things leap out:

1. Both blow up as `α → 1`, but the unsuccessful case blows up **quadratically**. At α = 0.95, successful ≈ 10.5 probes, unsuccessful ≈ 200.5 probes.
2. This is why open addressing must be resized much sooner than chaining. The practical load factor ceiling for linear probing is around 0.5, not 0.75.

### Amortized insert — the doubling argument

Both variants resize by doubling capacity when the load factor crosses a threshold. Resize is O(m). So an individual insert is O(1) expected, but the occasional resize is O(m). The claim is that the *amortized* cost per insert is still O(1).

Proof sketch (accounting method): charge each insert 3 units. One unit pays for the insert itself. The other two units are deposited into an account associated with the inserted entry. When the table doubles from `m` to `2m`, the `m/2` inserts since the last resize have each deposited 2 units, giving `m` units on deposit — exactly enough to pay for the O(m) resize work. The account is empty again after resize. Amortized cost per insert: **3 = O(1)**.

Crucially, the argument depends on **geometric** growth. If you added a constant amount of space per resize instead of doubling, resize would fire every `k` inserts and amortized cost would be O(n/k), not O(1). Rust's `Vec`, Go's map, C++'s `unordered_map`, Python's `dict` — all double (or more). That decision is load-bearing.

## Tradeoffs

| Aspect                   | Chaining                                   | Open Addressing                        |
| ------------------------ | ------------------------------------------ | -------------------------------------- |
| Memory layout            | Pointer-chasing, scattered heap allocs     | Contiguous array of slots              |
| Cache behavior           | Poor — every chain step is a cache miss    | Excellent — probes are sequential      |
| Deletion                 | Trivial: unlink and free                   | Requires tombstones, or backshift      |
| Practical max load       | ~0.75 (can exceed 1 with graceful decay)   | ~0.5 for linear probing                |
| Degradation near full    | Linear in `α`                              | Quadratic — catastrophic past ~0.9     |
| Per-entry overhead       | One heap allocation + next pointer         | None (just the slot state byte)        |
| Robustness to bad hash   | Chains grow, still functions               | Clustering explodes, table unusable    |
| Resizing cost            | Rehash and re-link                         | Rehash and reinsert                    |

Rule of thumb:

- **Small values, tight memory, good hash:** open addressing (with quadratic probing or Robin Hood variants).
- **Large values, unknown workload, graceful failure needed:** chaining.
- **Modern production hash tables** (Google's `absl::flat_hash_map`, Rust's `HashBrown`, Python's `dict`) are all open addressing variants with clever probe strategies and SIMD metadata scans. They can tolerate load factors up to ~0.87 by spending engineering effort on the probe sequence.

## Benchmark

Run yourself with `make bench`. The harness fixes the table capacity at 2²⁰ = 1,048,576 slots, disables auto-resize, and varies `N` to hit each target load factor exactly. Keys are pseudo-random 8–24 character strings from a seeded xorshift64 PRNG, so runs are reproducible.

Measurements on an x86-64 Linux/WSL2 dev machine, gcc 11 `-O2`:

### Chaining

| Load | N       | put (ns) | hit (ns) | miss (ns) | avg chain (meas.) | avg chain (Poisson) |
| ---- | ------- | -------- | -------- | --------- | ----------------- | ------------------- |
| 0.25 | 262144  | 118.7    | 37.0     | 34.1      | 1.130             | 1.130               |
| 0.50 | 524288  | 109.4    | 50.5     | 48.5      | 1.271             | 1.271               |
| 0.75 | 786432  | 101.6    | 58.9     | 74.6      | 1.422             | 1.421               |
| 0.90 | 943718  | 107.4    | 63.1     | 74.4      | 1.517             | 1.517               |
| 0.95 | 996147  | 116.4    | 68.6     | 82.8      | 1.550             | 1.549               |

The measured average chain length over occupied buckets agrees with the Poisson-model prediction `α / (1 − e^(−α))` to three decimal places. This is not a coincidence — it means FNV-1a is behaving like a uniform hash for these keys, and the theoretical curves from the derivation above are directly observable in the data.

Lookup time grows only gently with load. Even at 95% full, a successful lookup costs ~69 ns, well under 2× the 0.25-load cost.

### Open addressing (linear probing)

| Load | N       | put (ns) | hit (ns) | miss (ns) | avg probe (meas.) | avg probe (Knuth) |
| ---- | ------- | -------- | -------- | --------- | ----------------- | ----------------- |
| 0.25 | 262144  | 128.5    | 54.0     | 50.3      | 1.168             | 1.167             |
| 0.50 | 524288  | 79.1     | 67.2     | 77.4      | 1.502             | 1.500             |
| 0.75 | 786432  | 98.5     | 89.4     | 181.2     | 2.498             | 2.500             |
| 0.90 | 943718  | 150.4    | 137.3    | 586.6     | 5.448             | 5.500             |
| 0.95 | 996147  | 188.1    | 173.9    | 1814.2    | 10.421            | 10.500            |

The measured avg probe length matches Knuth's successful-search formula `(1 + 1/(1−α))/2` to within 1% — another direct validation of the theory.

The *miss* column is where the quadratic-in-`(1/(1−α))` behavior of the unsuccessful case becomes vivid. Between load 0.5 and 0.95:

- Chaining miss time: 48.5 ns → 82.8 ns   (1.7× slower)
- OA miss time:      77.4 ns → 1814.2 ns  (**23× slower**)

At 95% full, an OA missed lookup is **22× slower than a chaining missed lookup**. This is exactly why production OA hash tables resize aggressively and why the default load-factor ceiling for linear probing is around 0.5.

### What to take away

1. The theoretical curves are not abstract — you can see them in the measurements. Derivation and instrument agree.
2. At moderate load (≤ 0.5), OA is competitive with chaining and sometimes faster. Cache locality beats the extra chain-walk cost.
3. Near full, OA falls off a cliff while chaining stays graceful. The "right" load factor threshold depends on which side of this tradeoff you're optimizing.
4. The `put` cost is noisy (capacity is fixed and memory allocations dominate early rows). For `put` scaling under realistic resize-driven workloads, see the `heap / priority queue` entry's bench pattern — same idea, measured against the growth curve.

## When not to use a hash table

- **Ordered iteration.** Hash tables give you entries in unspecified order. If you need sorted iteration, range queries, or predecessor/successor lookups, use a balanced BST (AVL, red-black, B-tree) or a skip list.
- **Small N.** For fewer than ~20 entries, a linear scan of an array is usually faster and smaller — the hash computation and indirection aren't amortized.
- **Structured keys.** If keys are integers in a small range, a direct-addressed array (just `arr[key]`) wins. If keys are strings with shared prefixes, a trie may be smaller and faster.
- **Worst-case bounds required.** Hash tables have expected O(1) but worst-case O(n) per op if an adversary picks keys that all collide. For realtime systems, cryptographic contexts, or anywhere Hash DoS is a threat, use balanced trees or randomized/keyed hash functions (SipHash).
- **Persistent / versioned maps.** Hash tables are terrible at structural sharing. Use HAMTs (Clojure's `PersistentHashMap`) or persistent trees (Okasaki).
- **Merging two maps.** Hash tables merge in O(n + m). Some tree structures (finger trees, treaps) merge faster in favorable cases.

## References

- **CLRS** (Cormen, Leiserson, Rivest, Stein), *Introduction to Algorithms*, 3rd/4th ed., Chapter 11: "Hash Tables". The canonical textbook treatment with the uniform-hashing analysis.
- **Knuth**, *The Art of Computer Programming*, Vol. 3, §6.4: "Hashing". The original formal analysis of linear probing and the source of the `(1 + 1/(1−α)²)/2` formula used above.
- **Sedgewick & Wayne**, *Algorithms*, 4th ed., §3.4: "Hash Tables". Gentler but still rigorous.
- **Malte Skarupke**, "I Wrote The Fastest Hashtable" — a blog series on modern open addressing with Robin Hood probing and SIMD metadata. Excellent for understanding how production hash tables reach 0.87 load factors.
- **Google Abseil**, `absl::flat_hash_map` source and design notes.
- **Rust HashBrown**, the SwissTable port powering Rust's `HashMap`.

## Build

```
make         # build tests and bench
make test    # run unit tests
make bench   # run benchmark harness
make clean
```

All from within this directory, or via the top-level `make test` / `make bench` which delegate here.
