# Heap / Priority Queue

A priority queue is an abstract data type: insert items with priorities, then repeatedly extract the one with the best priority. The classical implementation is a **heap** — a complete tree, stored in an array, with a simple order invariant that makes `push` and `pop` both O(log n). It shows up in A\* search, Dijkstra's algorithm, scheduling, event simulation, Huffman coding, top-K queries, and half the problems in an algorithms textbook.

This chapter builds a **d-ary min-heap** — a generalization where each node has `d` children instead of 2. Setting `d = 2` gives the classical binary heap from the textbooks. Setting `d = 4` or `d = 8` gives a shallower tree and better cache locality, at the cost of more comparisons per sift-down. The right `d` depends on your workload, and the benchmark section shows the tradeoff curve directly.

The implementation is in [`src/dary_heap.hpp`](src/dary_heap.hpp). It's a single header templated on the element type, the branching factor `D`, and the comparator.

## The priority queue interface

```cpp
template <typename T, std::size_t D = 2, typename Compare = std::less<T>>
class dary_heap {
public:
    dary_heap();
    explicit dary_heap(std::vector<T> init, Compare cmp = {});  // O(n) build

    void  push(const T& value);      // O(log_D n)
    T     pop();                     // O(D · log_D n)
    const T& top() const;            // O(1)
    std::size_t size() const;        // O(1)
    bool empty() const;              // O(1)
};
```

The default is a **min**-heap. Pass `std::greater<T>` as the comparator to get a max-heap. (This is the opposite of `std::priority_queue`, which is max by default — a small footgun the standard library committed to in 1998 and can never take back.)

## Why an array?

A heap is conceptually a complete binary (or d-ary) tree, but it's stored in a flat array with zero pointer overhead. The trick is that a *complete* tree — every level fully filled, last level filled left-to-right — has a bijection between node positions and array indices, so you can compute parent and child positions from the index alone.

For a d-ary heap stored in a zero-indexed array:

```
parent(i)        = (i - 1) / D
first_child(i)   = D · i + 1
k-th child(i)    = D · i + 1 + k    for k in [0, D)
```

Setting `D = 2` recovers the standard binary heap formulas `parent = (i-1)/2`, `left = 2i+1`, `right = 2i+2`.

Contrast this with a pointer-based tree: no pointers, no heap allocations per node, perfect cache behavior for sequential scans. The downside is that arbitrary deletion (decrease-key, delete-node) requires tracking node positions externally — possible, but costly enough that many priority-queue uses (including A\*) just push duplicates and lazily discard the stale ones on pop.

## The operations

### Sift-up (used by `push`)

New items go at the end of the array (the next leaf slot). If the new item is smaller than its parent, the heap invariant is broken. Fix it by swapping with the parent, then checking the new position, and so on — bubbling the item up until it either reaches the root or finds a parent that isn't larger than it.

```
sift_up(i):
    while i > 0:
        p = (i - 1) / D
        if data[i] >= data[p]: break
        swap(data[i], data[p])
        i = p
```

Worst case: the item rises from a leaf to the root, which takes `log_D n` levels. Each level costs **1 comparison** (just with the parent), so the worst-case comparison count is `log_D n`.

### Sift-down (used by `pop`)

Pop removes the root, moves the last array element into the root position, then sifts it down. At each level, we pick the *smallest* of the `D` children and compare against it.

```
sift_down(i):
    loop:
        first = D · i + 1
        if first >= size: return
        best = argmin(data[first .. first+D])
        if data[best] >= data[i]: return
        swap(data[i], data[best])
        i = best
```

Worst case: the item sinks from the root to a leaf, again `log_D n` levels. But each level requires scanning `D` children to find the minimum, costing up to `D` comparisons (really `D - 1` comparisons among siblings plus 1 against the parent). Worst-case comparison count: `D · log_D n`.

### Top

`top()` is just `data[0]`. No work.

### `pop` vs `top`+`pop` separation

Real production heaps often split extract into `top()` (O(1) peek) and `pop()` (O(log n) remove). This matters for algorithms like A\* that need to *look at* the best item, decide what to do, and sometimes `pop` it and sometimes not.

## Invariants

Tested in [`tests/test_dary_heap.cpp`](tests/test_dary_heap.cpp) via `check_invariant()`, which scans the array and verifies every parent/child pair in O(n).

1. **Heap property.** For every `i` and every child `c` of `i`, `cmp(data[c], data[i])` is false. (In a min-heap: parent ≤ children.)
2. **Completeness.** The array has no gaps: indices `0..size-1` are all used. This is a consequence of how we push (append) and pop (swap-last-into-root), so it's structural rather than a post-condition check.
3. **Pop order.** Popping from a heap built from a random permutation produces the elements in sorted order. (This is what heapsort exploits.)
4. **Heapify correctness.** Bulk-building from an arbitrary array yields a heap satisfying (1), which the test verifies by scanning after `check_invariant()`.

Tests run against `D = 2, 4, 8` to guard against D-specific index bugs. Interleaved push/pop tests with random operations confirm the heap stays valid under adversarial sequences.

## Derived complexity

### `push`: O(log_D n)

Sift-up traverses at most `log_D n` levels. Each level does 1 comparison and at most 1 swap. So `push` is `O(log_D n)`.

Larger `D` makes `push` faster because the tree is shallower: `log_16 n ≈ log_2 n / 4`.

### `pop`: O(D · log_D n)

Sift-down traverses at most `log_D n` levels, and each level requires scanning `D` children (cost `D - 1` comparisons among siblings plus 1 against the parent), so:

```
pop_cost(D) = D · log_D n = D · (log₂ n) / (log₂ D) = (D / ln D) · ln n
```

The function `D / ln D` is minimized near `D ≈ e ≈ 2.72`, so the theoretical optimum is `D = 3`. `D = 2` and `D = 4` are tied to within 4%. `D = 8` is ~33% worse. `D = 16` is ~60% worse.

But this is a **comparison count**, not a wall time. In practice, cache locality can favor higher `D` (sibling groups are contiguous), and the `D - 1` sibling comparisons at each level are branch-prediction-friendly, so the measured wall-clock winner sometimes differs from the theoretical one. The benchmark section shows the gap.

### `heapify`: O(n), not O(n log n)

Bulk-building a heap from an arbitrary array is the surprising one. The naive approach — repeatedly `push` each item — costs `O(n log n)`. But Floyd's algorithm does it in `O(n)`:

```
heapify(data):
    for i from (n - 2) / D down to 0:
        sift_down(i)
```

That is: run sift-down on every internal node, starting from the deepest and working up to the root.

**Proof that this is O(n).** Let `h` be the total tree height. Consider an internal node at **depth** `d` from the bottom (so `d = 0` are leaves, `d = h` is the root). At this depth, sift-down descends at most `d` levels, costing at most `c · d` work for some constant `c`. The number of nodes at depth `d` is at most `⌈n / D^(d+1)⌉`.

Total work:

```
T(n) = Σ_{d=0}^{h}  ⌈n / D^(d+1)⌉ · c · d
     ≤ (c · n / D) · Σ_{d=0}^{∞}  d / D^d
```

The sum `Σ d/D^d` converges to `D / (D - 1)²`, a constant that doesn't depend on `n`. So `T(n) = O(n)`.

Intuitively: most nodes are near the bottom of the tree, and they have almost nothing to sift over. Only the few nodes near the root do log-n worth of work, and there aren't many of them. The work is dominated by the leaves, of which there are `n/2` (for D=2) doing zero work each.

Classical result (Floyd 1964, worst case bound): at most `2n − 2` comparisons for binary heapify. The average case is even better — approximately `1.88n` comparisons for uniformly random input. The benchmark confirms this below.

### What's *not* here: decrease-key

For shortest-path algorithms like Dijkstra and A\*, you classically want a `decrease_key(handle, new_priority)` operation to tighten the best known path to a vertex. A binary heap can support it in `O(log n)` per call, but only if you maintain an external map from vertex → array index, and keep that map in sync with every swap — which is mildly painful.

In practice, most modern A\* implementations skip the `decrease_key` path entirely. They just `push` a new entry with the better priority, pop the stale one lazily, and check on pop whether the popped vertex has already been settled. This lazy scheme is O(log n) per push, costs a constant factor more memory, and is simpler to get right. This entry's heap is the building block for that approach — no handles, no indirection, just push and pop.

## The d-ary tradeoff

| Factor              | Low D (d=2)                           | High D (d=8, d=16)                          |
| ------------------- | ------------------------------------- | ------------------------------------------- |
| Tree depth          | Deep (`log₂ n`)                       | Shallow (`log_D n ≈ log₂ n / log₂ D`)       |
| Sift-up comparisons | Many (`log₂ n`)                       | Few (`log_D n`)                             |
| Sift-down work      | Few comparisons per level, more levels| Many comparisons per level, few levels      |
| Total sift-down comps | ~`2 log n`                          | ~`(D/ln D) · ln n`                          |
| Cache behavior      | Siblings small, may fit in one line   | Sibling group may span multiple lines       |
| Best for            | Pop-heavy workloads, small items      | Push-heavy workloads, larger items          |

The "optimal" `D` depends on the ratio of pushes to pops and on the memory behavior of your particular hardware. In a pop-only workload (heapsort), `D = 2` or `D = 3` wins. In a push-heavy workload, higher `D` pulls ahead.

## Benchmark

From `make bench`, measured on x86-64 Linux/WSL2 with g++ 11 `-O2`, 1,000,000 random int keys:

```
   D    push(ns)     pop(ns)  build(ns/item)  push_cmp/op  pop_cmp/op  build_cmp/item
   2        10.9        72.4            6.4          2.28        34.91           1.88
   4         7.0        76.6            4.3          1.55        36.23           1.32
   8         5.4       104.6            3.3          1.30        49.78           1.14
  16         5.0       116.9            3.1          1.17        75.69           1.07

  std::priority_queue (reference, d=2):
      push_ns=11.3  pop_ns=74.0
```

### What the numbers show

**1. Our D=2 matches libstdc++.** Our binary heap pushes in 10.9 ns vs `std::priority_queue`'s 11.3 ns, and pops in 72.4 ns vs 74.0 ns. Within 4% of the standard library's heavily optimized version. This is a sanity check on the implementation and on the benchmark harness — we didn't accidentally optimize something away.

**2. Heapify is empirically O(n).** The `build_cmp/item` column shows **a small constant number of comparisons per item**, independent of `n`:

- D=2: 1.88 comparisons per item — exactly the classical average-case result for Floyd's algorithm.
- D=16: 1.07 comparisons per item.

If heapify were O(n log n), build_cmp/item would grow with n — for n=10⁶ you'd see ~20 comparisons per item. We see 1-2. The theoretical derivation above is directly visible in the data.

**3. Push improves monotonically with D.** Going from D=2 to D=16 cuts push time by more than half (10.9 ns → 5.0 ns) and cuts push comparisons by roughly the same factor (2.28 → 1.17). This is pure tree-depth savings: `log_16 n` is a quarter of `log_2 n`.

**4. Pop has a crossover.** Pop wall time *bottoms out* at D=2 or D=4 and then gets worse. Pop comparisons match the theory closely:

| D  | Measured pop_cmp | Theory `D · log_D n` (n=10⁶) |
| -- | ---------------- | ---------------------------- |
| 2  | 34.91            | 40.0                         |
| 4  | 36.23            | 40.0                         |
| 8  | 49.78            | 53.3                         |
| 16 | 75.69            | 80.0                         |

The measurements run ~5–10% below theory because the last level of the tree is partially filled and sift-down terminates early when a child isn't smaller than the parent. The shape is perfect.

**5. The push/pop tradeoff is real.** A workload dominated by `push` favors D=16 (5.0 ns push, 116.9 ns pop). A workload dominated by `pop` favors D=2 (10.9 ns push, 72.4 ns pop). A balanced workload is roughly tied between D=2 and D=4. There is no single winner — this is exactly the kind of tradeoff you want to know empirically rather than guess at.

## Alternatives to a binary heap

| Structure                   | Push           | Pop            | Decrease-Key    | Notes                                                  |
| --------------------------- | -------------- | -------------- | --------------- | ------------------------------------------------------ |
| Sorted array                | O(n)           | O(1)           | O(n)            | Great for tiny N                                       |
| Unsorted array              | O(1)           | O(n)           | O(1)            | Great for push-heavy, pop-rare                         |
| Binary heap (this entry)    | O(log n)       | O(log n)       | O(log n)*       | The default; simple and fast                          |
| d-ary heap (this entry)     | O(log_D n)     | O(D · log_D n) | O(log_D n)*     | Tune D for workload                                   |
| Binomial heap               | O(log n)       | O(log n)       | O(log n)        | Supports O(log n) meld                                |
| Fibonacci heap              | O(1)           | O(log n) amort.| O(1) amort.     | Theoretically optimal for Dijkstra; slow constants    |
| Pairing heap                | O(1)           | O(log n) amort.| O(log n)        | Simpler than Fibonacci, great in practice             |
| Skew heap                   | O(log n) amort.| O(log n) amort.| —               | Self-adjusting, no explicit balance                   |

\* with external index map

Fibonacci heaps are the theoretical champions for Dijkstra — they give the asymptotically best running time — but the hidden constants are bad enough that binary heaps or pairing heaps usually win in practice. For most workloads, "just use a binary heap" is the right call.

## When not to use a heap

- **You need ordered iteration over all elements.** A heap only cheaply gives you the *top*. Iterating in order requires popping them all (which destroys the heap) or switching to a BST.
- **You need arbitrary lookups.** A heap doesn't support "does this key exist?" or "give me the element with key X" — that's a map's job.
- **You need to merge two priority queues often.** A binary heap merges in O(n + m). For frequent merges, a binomial or pairing heap is much better.
- **You need persistence or rollback.** Array-backed heaps are mutation-in-place; persistent functional variants exist but are slower in practice.
- **N is tiny.** For N < ~20, a sorted array or even an unsorted linear scan beats a heap on constants.

## References

- **Floyd, R. W.** (1964). *Algorithm 245: Treesort*. Communications of the ACM, 7(12), 701. — Original publication of the O(n) heapify algorithm.
- **Williams, J. W. J.** (1964). *Algorithm 232: Heapsort*. Communications of the ACM, 7(6), 347–348. — The original binary-heap invention.
- **CLRS**, 3rd/4th ed., Chapter 6: "Heapsort". The canonical presentation with full proofs.
- **Sedgewick & Wayne**, *Algorithms*, 4th ed., §2.4: "Priority Queues". A gentler treatment with lots of diagrams.
- **Knuth**, *TAOCP*, Vol. 3, §5.2.3: "Sorting by Selection". The d-ary heap analysis and the `D / ln D` result.
- **Fredman & Tarjan** (1987). *Fibonacci heaps and their uses in improved network optimization algorithms*. The theoretical improvement for Dijkstra — the paper that made "Fibonacci heap" famous.
- **Larkin, Sen & Tarjan** (2014). *A back-to-basics empirical study of priority queues*. Shows that in practice, simple pairing heaps often beat theoretically-superior Fibonacci heaps. A humbling read.

## Build

```
make         # build test and bench
make test    # run unit tests
make bench   # run benchmark (takes a few seconds)
make clean
```
