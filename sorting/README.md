# Sorting

Sorting is the most-studied algorithm in computer science, and for good reason: almost every other algorithm either assumes its input is sorted, produces sorted output, or uses sorting as a subroutine. Databases sort. Compilers sort. Graphics pipelines sort. Your shell sorts. Binary search needs sorted input. Sweep-line algorithms need sorted events. The fastest way to compute a set intersection is to sort both sides and walk them in parallel. Sorting is load-bearing.

It splits into two fundamentally different camps. **Comparison-based sorts** make decisions by asking "is `a` smaller than `b`?" and nothing else. They're universal — they work on any totally-ordered type, with any comparator — and they have a hard lower bound of `Theta(n log n)` that no amount of cleverness can beat. **Distribution-based sorts** (counting sort, radix sort, bucket sort) step outside the comparison model and exploit structural properties of the keys (like "they're all 32-bit integers") to get `Theta(n)`. This chapter is about the comparison-based kings. The distribution sorts get a one-paragraph mention at the end.

Three algorithms live in [`src/`](src/):

1. **Insertion sort** — `O(n^2)` worst and average, `O(n)` best. The baseline. Tiny constants make it the fastest sort for small N and nearly-sorted input, which is exactly why every modern library uses it as a subroutine for small subarrays.
2. **Merge sort** — `Theta(n log n)` in all cases, `O(n)` extra space, stable. The algorithm you reach for when you need a predictable worst case and stable output.
3. **Quick sort** — `Theta(n log n)` expected, `Theta(n^2)` worst (engineered away here), in-place, not stable, and usually the fastest in practice on random data because of cache locality and a tiny constant factor.

All three share a common comparison-counter hook in [`src/sort_common.h`](src/sort_common.h) so the benchmark can count every `LESS(a, b)` and compare it against theory.

## The three algorithms

### Insertion sort

```
for i in 1..n-1:
    x = arr[i]
    j = i
    while j > 0 and arr[j-1] > x:
        arr[j] = arr[j-1]
        j = j - 1
    arr[j] = x
```

At the start of iteration `i`, the prefix `arr[0..i-1]` is sorted. The inner loop slides `arr[i]` leftward until its predecessor is no longer greater. Equal keys never cross, which is what makes insertion sort stable.

Worked example on `[5, 2, 4, 6, 1, 3]`:

```
    [5, 2, 4, 6, 1, 3]    i=1: slide 2 past 5
 -> [2, 5, 4, 6, 1, 3]    i=2: slide 4 past 5
 -> [2, 4, 5, 6, 1, 3]    i=3: 6 already in place (one compare)
 -> [2, 4, 5, 6, 1, 3]    i=4: slide 1 past 6, 5, 4, 2
 -> [1, 2, 4, 5, 6, 3]    i=5: slide 3 past 6, 5, 4
 -> [1, 2, 3, 4, 5, 6]
```

### Merge sort

```
merge_sort(arr[lo..hi)):
    if hi - lo < 2: return
    mid = lo + (hi - lo) / 2
    merge_sort(arr[lo..mid))
    merge_sort(arr[mid..hi))
    merge arr[lo..mid) and arr[mid..hi) into arr[lo..hi)
```

The merge step walks both halves in parallel, writing the smaller head to an auxiliary buffer, and on ties **takes from the left** — that's the stability clause.

Worked example — merge two sorted halves `[2, 4, 5]` and `[1, 3, 6]`:

```
L: [2 4 5]   R: [1 3 6]   out: []
L[0]=2 vs R[0]=1   ->   out: [1]
L[0]=2 vs R[1]=3   ->   out: [1 2]
L[1]=4 vs R[1]=3   ->   out: [1 2 3]
L[1]=4 vs R[2]=6   ->   out: [1 2 3 4]
L[2]=5 vs R[2]=6   ->   out: [1 2 3 4 5]
drain R            ->   out: [1 2 3 4 5 6]
```

One short-cut in [`merge_sort.c`](src/merge_sort.c): if `arr[mid-1] <= arr[mid]` after the two recursive calls, the halves are already in order and the merge is a no-op. This is what makes merge sort's "sorted" column in the benchmark almost free — one comparison per element.

### Quick sort

```
quick_sort(arr[lo..hi)):
    if hi - lo <= CUTOFF: return                 # leave for final pass
    pivot = median_of_three(arr, lo, hi)
    p = hoare_partition(arr, lo, hi, pivot)
    quick_sort(arr[lo..p+1))                     # recurse smaller side
    quick_sort(arr[p+1..hi))                     # tail-call larger side

# at the very end, one insertion sort pass over the whole array
```

Three engineering decisions make this survive adversarial input:

1. **Hoare partition** — two cursors `i, j` converge from both ends. Whenever they stop, they swap, then step. On all-equal input, both sides trade places, the pivot ends mid-array, and the recursion splits roughly in half. (Lomuto partitioning, the variant in most textbooks, degenerates to `O(n^2)` on all-equal input because every element goes to the same side.)
2. **Median-of-three pivot** — pivot = median of `arr[lo]`, `arr[mid]`, `arr[hi-1]`. Eliminates the `O(n^2)` collapse on sorted and reverse-sorted input. After sorting those three in place, `arr[lo]` and `arr[hi-1]` act as sentinels, so the Hoare inner `while` loops don't need bounds checks.
3. **Insertion-sort cutoff** — for subarrays smaller than 16, quicksort leaves them alone and a single insertion-sort pass at the end finishes the job. Insertion sort on an array where every element is within 16 slots of its final position is `O(n)` with tiny constants, so the total cleanup cost is roughly free. This is the same trick `std::sort` uses.

Quicksort is not stable. The partition swap happily reorders equal keys, and nothing in the recursion puts them back.

## Invariants

The tests in [`tests/test_sorts.c`](tests/test_sorts.c) enforce, for every sort:

1. **Output is sorted.** `arr[i-1] <= arr[i]` for all `i > 0`.
2. **Output is a permutation of the input.** Not just "sorted" — also "contains exactly the same multiset of values." This is the load-bearing check: a sort that silently drops or duplicates elements produces a sorted-but-wrong result that the first check can't see. We verify by running `qsort` on a copy of the original input and comparing the two sorted sequences byte for byte.
3. **Merge sort is stable.** Sort a `struct { int key; int tag; }` array where many keys collide, with `tag` set to the original index. After sorting by key, entries that share a key must appear with `tag` strictly increasing. The test uses `merge_sort_generic` (a comparator-accepting variant declared in `merge_sort.h`, written specifically to make this testable) and checks 5000 entries drawn from 50 distinct keys.
4. **Quick sort survives adversarial input.** Running on sorted, reverse-sorted, and all-equal arrays of 200k elements must finish in under a second. Naive quicksort would spend minutes on these. The `assert(t < 1.0)` is a loose bound, but the real sort finishes each in a handful of milliseconds — the test fires when a broken partition turns up.

Cases covered for each sort: empty array, single element, two elements (sorted and reversed), already-sorted input, reverse-sorted input, all-equal input, random input at multiple sizes, and a 10k-element multi-seed stress test.

## Derived complexity

### Merge sort — the master theorem

Merge sort splits at the midpoint and does a linear-time merge, so its recurrence is

```
T(n) = 2 T(n/2) + Theta(n)
```

The master theorem (CLRS, Chapter 4) covers this directly. For `T(n) = a T(n/b) + f(n)` with `a = 2`, `b = 2`, `f(n) = Theta(n) = Theta(n^{log_b a})`, we're in Case 2: `T(n) = Theta(n^{log_b a} log n) = Theta(n log n)`. Worst, average, and best are all `Theta(n log n)`.

We can also derive the exact comparison count. Let `C(n)` be the number of comparisons in merge sort on `n` elements. The merge of two sorted runs of size `n/2` requires at most `n - 1` comparisons (the last element to be copied needs no comparison since the other side is drained). So

```
C(n) <= 2 C(n/2) + n - 1
```

Unrolling gives `C(n) <= n log2(n) - n + 1`, so at `n = 10^6`, `C(n) <= ~18.9 * 10^6`, or ~18.9 comparisons per element. **The benchmark below reports 19.34 — within 3% of the bound.**

### Quicksort — the expected recurrence

With a random pivot (or, for realistic data, median-of-three), the expected number of comparisons in quicksort on `n` elements satisfies

```
C(n) = (n - 1) + (1/n) Sum_{i=0}^{n-1} [C(i) + C(n-1-i)]
```

The `n - 1` is the cost of partitioning against the pivot. The sum averages over the random pivot's rank. Solving this (the standard textbook derivation; Knuth TAOCP Vol. 3 §5.2.2 does it in full) gives

```
C(n) ~ 2n ln n = (2/ln 2) * n log2 n ~ 1.386 * n log2 n
```

The constant `2/ln 2 ~ 1.386` is why quicksort does roughly 39% more comparisons than the merge-sort information-theoretic lower bound. **But it still beats merge sort in wall time**, because those extra comparisons happen inside a tight in-place loop with perfect cache locality, while merge sort's `Theta(n log n)` comparisons come with `Theta(n log n)` copies through an auxiliary buffer that constantly spills cache lines.

The worst case is when the pivot is always the smallest or largest element, giving `T(n) = T(n-1) + Theta(n) = Theta(n^2)`. With a uniformly random pivot this happens with probability `~2/n!` — ignorable. With a fixed "always pivot on arr[0]" choice, sorted input triggers it every time. **Median-of-three fixes this**: an adversary would need to control three positions at once to force a bad split, and even then the recursion recovers on the next level.

Our implementation also bounds recursion depth to `O(log n)` **regardless of pivot quality**, by always recursing on the smaller side and iterating (`while`) on the larger one. So even a pathological input can't blow the stack — it would just take `O(n^2)` time.

### Insertion sort — the inversion argument

An **inversion** in `arr` is a pair `(i, j)` with `i < j` and `arr[i] > arr[j]`. Insertion sort does exactly one swap per inversion (it slides each out-of-order element past every element it's smaller than), so

```
comparisons = inversions(arr) + (n - 1)
```

On a uniformly random permutation of `n` distinct elements, the expected number of inversions is `n(n-1)/4` — each pair `(i, j)` is inverted with probability `1/2`. That gives an expected `n^2 / 4` comparisons on random data, hence `Theta(n^2)` average case. **The benchmark reports ~2488 cmp/elem at n=10000, exactly matching `n/4 = 2500`.**

On reverse-sorted input, every pair is an inversion, giving `n(n-1)/2` comparisons — the measured 4999.50 cmp/elem at n=10000 matches `(n-1)/2 = 4999.5` to the decimal. On already-sorted input there are zero inversions and the inner loop exits on the first comparison, giving `n - 1` comparisons total — measured 1.00 cmp/elem.

### The `n log n` lower bound — information theory

Why can't any comparison sort do better than `Theta(n log n)`? This is not a quirk of the algorithms above — it's a hard floor.

A comparison sort, run on an unknown permutation of `n` distinct elements, must be able to distinguish any of the `n!` possible inputs from each other. It has exactly one tool for gathering information: asking "is `a < b`?" — a question with two possible answers, so at most **one bit of information per comparison**.

Distinguishing `n!` possibilities requires at least `log2(n!)` bits:

```
log2(n!) = Sum_{k=1}^{n} log2(k)
        ~ n log2(n) - n log2(e)   (Stirling's approximation)
        ~ n log2(n) - 1.443 n
```

So any comparison sort, on any input of size `n`, must do at least `log2(n!) ~ n log2(n) - 1.443 n` comparisons *in the worst case*. That's `Theta(n log n)`, full stop. Every comparison sort — present, past, or future — hits this floor.

Merge sort's worst case is `n log2(n) - n + 1` comparisons, which is within `0.443 n` of the bound. It is, in the precise theoretical sense, close to optimal. Quicksort does `1.386 n log2(n)` on average, 39% more than the bound, and still usually beats merge sort in practice because those comparisons execute faster — the constant factor wins over the comparison count.

This lower bound is also the reason why radix sort can beat `n log n`: radix sort doesn't do comparisons. It reads bits directly. It lives outside the comparison model, so the bound doesn't apply — at the cost of only working on keys with known bit structure.

## Quicksort's constant advantage

Both quick and merge are `Theta(n log n)`, but the benchmark below shows quick is ~25% faster at n=10^6 random on this machine. The reasons, in rough order of importance:

1. **In-place** — quicksort never allocates. Merge sort allocates an `n`-element auxiliary buffer at the top level. For large `n` that buffer spills out of cache and every merge touches main memory.
2. **Cache locality** — quicksort's partitions are contiguous slices of the same array. Once a partition is in L1, it stays there through the recursion. Merge sort bounces between the input array and the aux buffer, defeating cache reuse.
3. **Lower comparison count per useful work** — quicksort's `1.39 n log2 n` comparisons all happen in a branch-prediction-friendly inner loop with two register cursors, no pointers, no allocation. Merge sort's `n log2 n` comparisons come wrapped in array indexing across two source arrays and a destination buffer, which is harder for the hardware.
4. **No copies** — every merge sort merge copies `Theta(n)` bytes back from the aux buffer into place. Quick sort's partition moves elements exactly once per partition level. The total byte movement at n=10^6 is a few times higher for merge sort.

Quicksort's comparison count is *larger*, but its time-per-comparison is *smaller*, and the product goes to quicksort. Cache and predictability beat algorithmic count.

## Why every real library uses introsort

`std::sort` in C++ (libstdc++ and libc++), Rust's `slice::sort_unstable`, Java's `Arrays.sort(int[])`, Go's `sort.Slice`, and .NET's `Array.Sort` all use variants of **introsort** (Musser 1997): quicksort for the bulk, with two engineered safety nets.

- **Heapsort fallback.** If the quicksort recursion depth exceeds `2 log2 n`, the implementation bails out and finishes the current subarray with heapsort. Heapsort is `O(n log n)` worst-case, so this bounds the total wall time even if an adversary constructs input that beats the pivot heuristic. The algorithm is guaranteed `O(n log n)` worst-case without sacrificing quicksort's average case.
- **Insertion sort cutoff.** Subarrays below ~16 elements are handed to insertion sort, because its constants are smaller than quicksort's recursion overhead for tiny N.

Our [`quick_sort`](src/quick_sort.c) has the insertion cutoff but *not* the heapsort fallback, so it's a partial introsort. On realistic data the median-of-three makes the worst case vanishingly unlikely — the benchmark below shows it finishing reverse-sorted 10^6 in about 5 ns/elem, which is faster than it does random data. But an adversary who knows the code could still construct pathological input. Adding heapsort is ~40 lines; we skipped it because the chapter is already long enough, and the README is honest about what's missing.

## Benchmark

Run with `make bench`. Measurements on x86-64 Linux/WSL2, gcc 11, `-O2`, splitmix64 seed `0xC0FFEE`. Comparison counts are **instrumented** — every `LESS(a, b)` in the code increments a counter, and we divide by `n` to get comparisons per element. `qsort` is stdlib, uncounted.

### Random input — the typical case

| sort      | N       | ns/elem | cmp/elem | ns/(n log2 n) |
|-----------|--------:|--------:|---------:|--------------:|
| insertion | 1 000   |   82.98 |   242.90 |         8.327 |
| insertion | 10 000  |  787.95 |  2488.35 |        59.299 |
| merge     | 1 000   |   39.76 |     9.39 |         3.990 |
| merge     | 10 000  |   41.67 |    12.72 |         3.136 |
| merge     | 100 000 |   52.10 |    16.06 |         3.137 |
| merge     | 1 000 000 | 63.30 |    19.34 |         3.176 |
| quick     | 1 000   |   25.57 |    11.42 |         2.565 |
| quick     | 10 000  |   33.24 |    15.13 |         2.502 |
| quick     | 100 000 |   38.26 |    19.47 |         2.304 |
| quick     | 1 000 000 | 48.00 |    23.10 |         2.408 |
| qsort     | 1 000 000 | 87.08 |      n/a |         4.369 |

**Theory vs measurement moment:**

- Merge sort theory at n=10^6: `n log2 n - n + 1` comparisons gives `~18.9 * 10^6`, so **18.9 cmp/elem**. Measured: **19.34**. Gap: 2.3%.
- Insertion sort theory at n=10^4: `n^2/4` gives `~2500 cmp/elem`. Measured: **2488.35**. Gap: 0.5%.
- Quicksort theory at n=10^6: `1.386 log2 n = 1.386 * 19.93 = 27.63 cmp/elem` for a *pure* random-pivot quicksort. Measured: **23.10** — noticeably *below* theory. The median-of-three pivot trims the expected constant because three samples give a better-than-random estimate of the true median, and the insertion-cutoff tail means the last `log2(16) ~ 4` levels of quicksort are replaced by an `O(n)` insertion pass that makes fewer comparisons than three full partition passes would.

The `ns/(n log2 n)` column — the per-compare nanosecond cost — is nearly constant across N for merge and quick, confirming the `Theta(n log n)` shape. Quick hovers around 2.4 ns, merge around 3.1 ns — the ~30% gap is precisely the cache-locality advantage described above. Insertion's column climbs with N because it's `Theta(n^2)`, not `Theta(n log n)`.

### Sorted input — the adversarial case, defeated

| sort      | N         | ns/elem | cmp/elem |
|-----------|----------:|--------:|---------:|
| insertion | 1 000 000 |  n/a *  |     1.00 |
| merge     | 1 000 000 |    2.58 |     1.00 |
| quick     | 1 000 000 |    4.88 |    17.38 |
| qsort     | 1 000 000 |   19.40 |      n/a |

\* insertion-sort skipped at n > 20k in the harness; measured at 10k at 1.55 ns/elem — **faster than any other sort on sorted input**, because the inner loop exits on the first comparison every time. This is also why it's the cutoff subroutine in real libraries.

Merge sort detects the already-sorted halves via the `arr[mid-1] <= arr[mid]` short-cut and reports exactly 1 comparison per element. Quicksort — critically — does **not** collapse to `O(n^2)`. Median-of-three picks a genuine median pivot on sorted input and the comparison count stays near `log2(n)` per element. A naive pivot-the-first-element quicksort would be ~500,000 ns/elem here.

Note that our hand-written quicksort at 4.88 ns/elem is ~4x faster than libc `qsort` at 19.40 ns/elem on this input. That's not because libc's quicksort is bad — it's because `qsort` takes a runtime comparator function pointer, defeating inlining. Every comparison is an indirect call. Our `LESS` macro inlines the comparison into the tight loop.

### Reverse-sorted input

| sort      | N         | ns/elem | cmp/elem |
|-----------|----------:|--------:|---------:|
| insertion | 10 000    | 1587.20 |  4999.50 |
| merge     | 1 000 000 |   12.63 |    11.07 |
| quick     | 1 000 000 |    5.01 |    17.38 |
| qsort     | 1 000 000 |   23.85 |      n/a |

Insertion sort hits its theoretical worst case of `n(n-1)/2` inversions — measured 4999.50 cmp/elem at n=10000, theoretical 4999.5. Exact. Quick sort on reversed input is actually *faster* than on random, because median-of-three gives an exactly-balanced split and the partition loop has perfect branch prediction.

### All-equal input — the Lomuto killer

| sort      | N         | ns/elem | cmp/elem |
|-----------|----------:|--------:|---------:|
| insertion | 10 000    |    1.55 |     1.00 |
| merge     | 1 000 000 |    2.40 |     1.00 |
| quick     | 1 000 000 |    6.06 |    17.29 |
| qsort     | 1 000 000 |   19.42 |      n/a |

This is the case that kills Lomuto partitioning — every element equal to the pivot goes to the same side, producing a pivot of rank 0 or `n`, then `n-1`, and so on, for `Theta(n^2)` total. Hoare partitioning doesn't care: when `arr[i] == arr[j] == pivot`, both sentinels trigger, we swap, and both cursors advance, so the pivot rank stays near `n/2`. The measured `~6 ns/elem` is within ~20% of random input. Merge sort's short-cut also kicks in here (`arr[mid-1] == arr[mid]` on the equal array).

### Few-unique values — 8 distinct keys

| sort  | N         | ns/elem | cmp/elem |
|-------|----------:|--------:|---------:|
| merge | 1 000 000 |   28.67 |    18.35 |
| quick | 1 000 000 |   14.56 |    18.17 |
| qsort | 1 000 000 |   48.04 |      n/a |

Both `Theta(n log n)` sorts handle this gracefully. Our quicksort is 2x faster than merge sort here because the partition loop on few-unique data has extreme branch predictability — each cursor does long runs of "keep going" before the first swap — while merge sort still has to do the full `n log n` worth of merges.

### What to take away

1. **Theory is directly visible in the measurements**, at every size, for every sort. Insertion at exactly `n/4` compares on random, exactly `n(n-1)/2` on reversed, `n-1` on sorted. Merge at `n log2 n - n + 1` on worst case. Quicksort at `1.39 n log2 n` with a discount from median-of-three + insertion cleanup. If a measurement had drifted 20% from theory, the implementation would have a bug.
2. **Quicksort wins on random data**, by ~30% over merge sort and ~45% over libc `qsort`, and the gap is entirely attributable to cache locality and inlining.
3. **Quicksort survives all adversarial shapes** — sorted, reversed, all-equal — thanks to median-of-three + Hoare. The naive pivot-first version would be `O(n^2)` on each of these.
4. **Insertion sort is the king of small N and nearly-sorted data**, which is why every production sort uses it as a cleanup subroutine. 1.55 ns/elem on sorted input at n=10000 is a bar neither merge nor quick can clear.

## Tradeoffs

| Sort                   | Worst case           | Average      | Space       | Stable | Notes                                                 |
|------------------------|----------------------|--------------|-------------|:------:|-------------------------------------------------------|
| Insertion              | `O(n^2)`             | `O(n^2)`     | `O(1)`      | yes    | Tiny constants; best for small N or nearly-sorted     |
| Merge                  | `O(n log n)`         | `O(n log n)` | `O(n)`      | yes    | Stable, predictable, good for linked lists            |
| Quick (this impl)      | `~O(n log n)` practice, `O(n^2)` adversarial | `O(n log n)` | `O(log n)` stack | no | Fastest on random, in-place                           |
| Heapsort               | `O(n log n)`         | `O(n log n)` | `O(1)`      | no     | Guaranteed worst case; no cache locality              |
| Introsort (libstdc++)  | `O(n log n)`         | `O(n log n)` | `O(log n)`  | no     | Quicksort + heapsort fallback + insertion cutoff      |
| Timsort (Python, Java) | `O(n log n)`         | `O(n log n)` | `O(n)`      | yes    | Adaptive merge sort, exploits existing runs           |

Rule of thumb:

- **Random data, don't need stability:** quicksort (or introsort in production).
- **Need stability:** merge sort — or Timsort if you want adaptivity on top.
- **Need guaranteed worst-case `O(n log n)`:** heapsort, or introsort.
- **Tiny N or mostly-sorted:** insertion sort.
- **Linked list:** merge sort (no random access needed, no extra space).
- **Priority queue:** not a sort at all — use a heap. See [`../heap/`](../heap/).

## When NOT to use a comparison sort

If the data is structurally constrained, you can beat `n log n` by stepping outside the comparison model.

- **Bounded integers in `[0, k]` with `k = O(n)`:** counting sort is `O(n + k) = O(n)`. Tiny and stupidly fast for small `k`.
- **Fixed-width integers or strings:** radix sort is `O(n * w)` where `w` is the key width in digits/bits. For 32-bit integers that's `O(32 n) = O(n)`, which beats `n log n` once `log n > 32`, i.e., for `n > 4 * 10^9`. For 64-bit integers the crossover is even further out, but radix sort still wins in practice at `n = 10^6` on memory-bandwidth-limited hardware.
- **Strings with shared prefixes:** a burst sort or MSD radix sort handles prefix comparison efficiently in a way quicksort can't.

These aren't faster because they're cleverer — they're faster because they're *solving a different problem*. The `n log n` comparison lower bound still holds for anything that only asks "is `a < b`?". You beat it by asking more structured questions.

## References

- **CLRS** (Cormen, Leiserson, Rivest, Stein), *Introduction to Algorithms*, 3rd/4th ed., Chapter 2 (Insertion sort, Merge sort) and Chapter 7 (Quicksort). Canonical presentation with the master theorem, the randomized-quicksort analysis, and the `n log n` information-theoretic lower bound.
- **Knuth**, *The Art of Computer Programming*, Vol. 3, *Sorting and Searching*, §5.2.1 (Insertion), §5.2.4 (Merge sort), §5.2.2 (Quicksort analysis). The deep reference. Knuth's quicksort analysis derives the `2n ln n` average comparison count from first principles.
- **Sedgewick**, *Quicksort* (PhD thesis, Stanford, 1975). The definitive analysis: every optimization you've heard of (median-of-three, insertion cutoff, three-way partition) traces to this paper.
- **Musser, D. R.** (1997), *Introspective Sorting and Selection Algorithms*, Software — Practice and Experience, 27(8). The introsort paper: quicksort with a heapsort fallback at deep recursion, guaranteeing worst-case `O(n log n)`.
- **Bentley, J. L. and McIlroy, M. D.** (1993), *Engineering a Sort Function*, Software — Practice and Experience, 23(11). The real-world story of how libc's `qsort` got its pivot rule, its partition logic, and its cutoff, with a catalogue of every pathological input that broke earlier versions. Essential reading.
- **Floyd, R. W.** (1964), *Algorithm 245: Treesort*. CACM 7(12). The `O(n)` heapify that underlies heapsort (relevant because introsort's fallback uses it).

## Build

```
make         # build test and bench
make test    # run unit tests
make bench   # run benchmark harness
make clean
```

All from within this directory.
