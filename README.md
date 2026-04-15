# dsa-from-scratch

![ci](https://github.com/roest1/dsa-from-scratch/actions/workflows/ci.yml/badge.svg)

A small, opinionated reference for data structures and algorithms — built from the ground up, with complexity _derived_ rather than asserted and claims _measured_ rather than quoted.

## Why this exists

Most DSA references fall into two buckets: terse API-style cheatsheets that tell you the big-O and move on, or textbook-length treatments that bury the code under proofs. This repo aims for a third thing: every entry is a self-contained chapter that implements one idea cleanly, derives its complexity, benchmarks it to show where the constants actually bite, and says when _not_ to use it.

It is intentionally narrow. One developer cannot cover the field; the point is to go deep on a small number of structures and algorithms that earn their place — the ones that show up everywhere from databases to compilers to modern ML.

## Headline results

Every chapter ends with a measurement that matches the theory it derived. A single line from each, in one table:

| Chapter                                      | The theory                                                         | The measurement                                   |
| -------------------------------------------- | ------------------------------------------------------------------ | ------------------------------------------------- |
| [hash-table](./hash-table)                   | Avg chain at α=0.95 = α / (1 − e^−α) ≈ 1.549                         | **1.550** (N=10⁶)                                  |
| [dynamic-arrays](./dynamic-arrays)           | Geometric doubling gives amortized O(1) push                         | 18 resizes over 10⁶ pushes, **8.1×** vs linked list |
| [heap](./heap)                               | Floyd's heapify: ~1.88 n comparisons (classical average case)        | **1.88** comparisons/item (N=10⁶)                  |
| [trie](./trie)                               | Prefix enum is O(\|prefix\| + \|matches\|), hash is O(N·L)           | **8332×** speedup at long prefixes (N=200k)        |
| [trees](./trees)                             | AVL height ≤ 1.44 · log₂(n+2); BST on sorted = n                     | AVL h=17, BST h=100k, **252× slower lookup**       |
| [graphs](./graphs)                           | Dijkstra O((V+E) log V); log V ratio 1k→100k = 1.67                  | **1.93** — within cache noise                      |
| [sorting](./sorting)                         | Insertion on reversed = (n−1)/2 comparisons per element              | **4999.50** / elem at n=10k — exact                |
| [a-star](./a-star)                           | Manhattan heuristic strictly dominates zero on open grid             | **1.55×** fewer expansions on 500×500              |
| [dynamic-programming](./dynamic-programming) | Fast doubling computes F(n) in O(log n) exact integer operations     | **166×** faster than O(n) rolling at n = 10⁶       |
| [self-attention](./self-attention)           | Identical input rows ⇒ identical attention weight rows (row-by-row)  | Two "the"s attend 0.47/0.47, **bit-for-bit equal** |

These aren't vibes. They're the real numbers that `make bench` prints in each chapter, pasted directly into each README.

## How each entry is organized

Every entry is a directory with the same shape:

```
<entry>/
├── README.md     # the chapter: theory, derivation, tradeoffs, references
├── Makefile      # make / make test / make bench / make clean
├── src/          # implementation(s) — multiple variants when tradeoffs exist
├── tests/        # invariant-level tests, not just API tests
└── bench/        # harness + results that validate the complexity claims
```

Each chapter earns its place by having all six of:

1. A clean, idiomatic, from-scratch implementation with stated invariants
2. **Derived** complexity — the recurrence, the amortization argument, the expectation calculation
3. A benchmark harness that empirically validates the claim and exposes where constants matter
4. A tradeoff table: when to pick this vs. alternatives, with the _real_ reasons
5. Tests that enforce the invariants
6. Citations to canonical sources so readers can go deeper

## Building and running

The top-level Makefile aggregates every entry. From the repo root:

```sh
make test     # run every entry's test suite    (222 tests)
make bench    # run every entry's benchmark
make clean    # remove all build artifacts
```

To work on a single entry, `cd` into it and use its local Makefile. The Python entries need NumPy only for `self-attention` — install with `pip install numpy`.

## Entries

| Entry                                        | Language       | Tests | Status |
| -------------------------------------------- | -------------- | ----- | ------ |
| [hash-table](./hash-table)                   | C              | 12    | done   |
| [dynamic-arrays](./dynamic-arrays)           | C              | 23    | done   |
| [heap](./heap)                               | C++            | 21    | done   |
| [trie](./trie)                               | C++            | 15    | done   |
| [trees](./trees)                             | C++            | 24    | done   |
| [graphs](./graphs)                           | C++            | 27    | done   |
| [sorting](./sorting)                         | C              | 23    | done   |
| [a-star](./a-star)                           | Python         | 21    | done   |
| [dynamic-programming](./dynamic-programming) | Python         | 33    | done   |
| [self-attention](./self-attention)           | Python + NumPy | 23    | done   |

Language is chosen per entry to make the point best: C/C++ where memory layout and cache behavior are the story, Python where the abstraction and the mathematics are.

## Suggested reading order

The chapters are independent — you can read them in any order — but there's a narrative if you want one:

1. **[hash-table](./hash-table)** — the entry that sets the "theory matches measurement" pattern. Derives expected O(1) under uniform hashing, shows the Poisson distribution of chain lengths, validates Knuth's linear-probing formula to 1%. Read this first so you know what the bar is.
2. **[heap](./heap)** — the priority queue underpinning half of classical algorithms. Derives Floyd's surprising O(n) heapify and validates it at ~1.88 comparisons per item. Sets up the next chapter.
3. **[trie](./trie)** — a counterpoint to the hash table. Same abstract interface (associative lookup), radically different tradeoffs. The 8000× prefix-enum speedup is why both exist.
4. **[trees](./trees)** — BSTs with and without self-balancing. The chapter where you _see_ a balancing invariant matter: the same data produces either a 17-deep AVL tree or a 100,000-deep linked list, depending on insertion order. The ASCII visualization makes this visceral.
5. **[graphs](./graphs)** — BFS, DFS, topological sort, connected components, Dijkstra. Uses the heap from chapter 2 as Dijkstra's priority queue.
6. **[a-star](./a-star)** — Dijkstra with a heuristic. Cross-references back to graphs and heap. Proves optimality under admissibility and measures the speedup from heuristic informedness.
7. **[sorting](./sorting)** — the only entry about comparison-based algorithms in isolation. Derives the n log n lower bound from information theory, builds merge and quick sort, measures insertion sort's inversion count _to the decimal_.
8. **[dynamic-programming](./dynamic-programming)** — not a data structure but a technique. Four worked examples, and a bench showing `fib_naive(35) = 682 ms` vs `fib_memo(35) = 3.1 µs`. That's the entire point of the technique in one measurement.
9. **[self-attention](./self-attention)** — the capstone. NumPy-only scaled dot-product and multi-head attention, a toy demo that produces a real attention heatmap, and a walk-through of why there's a `√d_k` scaling and what the `O(seq_len²)` quadratic bottleneck really costs you. Ties the whole repo to modern ML.

## Cross-chapter threads

These entries aren't isolated. A few of the threads that run through the repo:

- **Priority queues everywhere.** `heap` implements it, `a-star` uses it via Python's `heapq`, `graphs/dijkstra` uses it via `std::priority_queue`. All three explicitly cross-link, and all three use the same lazy-pop pattern to sidestep the missing `decrease_key`.
- **Dijkstra is A\* with h=0.** The `graphs` chapter proves this and the `a-star` chapter exploits it — its tests use zero-heuristic A\* as a ground truth against an independent Dijkstra implementation.
- **Lower bounds are real.** `sorting` derives the n log n comparison lower bound from information theory (`log₂(n!)` possible orderings, 1 bit per comparison). `self-attention` has its own lower bound — `O(seq_len²)` — that drives all current LLM systems research (FlashAttention, sparse attention, sliding-window). Different subjects, same kind of argument.
- **Hash vs trie is a real choice, not a preference.** The trie chapter shows hash wins on point lookups by 3–8×, and trie wins on prefix enumeration by 80–8000×. Neither is "better"; they answer different questions.
- **Floyd's O(n) heapify and memoization are both "amortization is sneaky"** — the heap chapter's bottom-up build and the DP chapter's subproblem cache both beat their naive bounds by exploiting structure that isn't visible in the worst-case analysis.

## A taste of what the chapters look like

The **trees** chapter opens `make bench` with a visual contrast. Insert 10..100 in order into both trees:

```
plain BST (sorted insert) — degenerates to a right spine:

10
`-- 20
    `-- 30
        `-- 40
            `-- 50
                `-- 60
                    `-- 70
                        `-- 80
                            `-- 90
                                `-- 100

AVL (same data) — stays balanced:

40
|-- 70
|   |-- 90
|   |   |-- 100
|   |   `-- 80
|   `-- 50
|       `-- 60
`-- 20
    |-- 30
    `-- 10
```

The **self-attention** chapter's demo runs self-attention on `["the", "cat", "sat", "on", "the", "mat"]` with both `the` tokens given the same embedding, and prints the attention weight matrix:

```
          the   cat   sat    on   the   mat
the   [  0.47  0.01  0.01  0.01  0.47  0.01 ]
cat   [  0.02  0.73  0.18  0.03  0.02  0.02 ]
sat   [  0.01  0.12  0.71  0.12  0.01  0.02 ]
on    [  0.02  0.02  0.13  0.75  0.02  0.06 ]
the   [  0.47  0.01  0.01  0.01  0.47  0.01 ]
mat   [  0.02  0.02  0.02  0.07  0.02  0.85 ]
```

Both `the` rows are bit-for-bit identical. That's not a coincidence — it's what self-attention _means_: same input row, same output row, provable from the math. Readers see it directly.

## References

These are the canonical sources cited throughout the chapters. If this repo sparks your curiosity, these are where to go next.

- Cormen, Leiserson, Rivest, Stein. _Introduction to Algorithms_, 3rd/4th ed. (CLRS)
- Sedgewick, Wayne. _Algorithms_, 4th ed.
- Knuth. _The Art of Computer Programming_, Vol. 1 & 3.
- Tarjan. _Data Structures and Network Algorithms_.
- Okasaki. _Purely Functional Data Structures_.
- Kleinberg, Tardos. _Algorithm Design_. (Especially the DP chapter — the best treatment of DP as a problem-solving paradigm I know of.)
- Vaswani et al. (2017). _Attention Is All You Need_. (The founding paper of the self-attention chapter and, by extension, of every modern LLM.)

Each chapter adds its own domain-specific references — see the individual READMEs.

## License

MIT. Use freely. Corrections and issues welcome.
