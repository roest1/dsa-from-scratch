# Dynamic Programming

Dynamic programming is the only entry in this repo that isn't a single algorithm or data structure — it's a **technique**, a way of solving a certain shape of problem. The shape: you have an optimization or counting question whose naive recursive solution wastes enormous effort re-solving the same subproblem over and over again. DP's insight is almost embarrassingly small — *remember the subproblem answers* — and its consequences are enormous: exponential algorithms become polynomial, and a class of problems that look intractable become routine.

This chapter teaches the technique through four canonical problems: Fibonacci (the "hello world" of DP), longest common subsequence (the workhorse of diff and bioinformatics), 0/1 knapsack (the exemplar of pseudo-polynomial algorithms), and edit distance (the classical string metric, used by every spell checker you've ever touched). Each is implemented in [three or four variants](src/) — naive recursion, top-down memoization, bottom-up tabulation, and where it makes sense, a space-optimized rolling-array version — so the reader can see the technique evolve.

The language is Python, chosen because DP is about abstractions and recurrences rather than memory layout. The tests live in [`tests/`](tests/) and use only the standard library. The benchmark in [`bench/bench.py`](bench/bench.py) measures the gap between naive and memoized, and it is dramatic.

## When DP applies — the two conditions

Dynamic programming is not magic. It applies to exactly the problems that have **both** of the following properties:

1. **Overlapping subproblems.** A naive recursive solution re-visits the same subproblem many times. Fibonacci is the canonical example: `fib(5)` calls `fib(4)` and `fib(3)`, `fib(4)` calls `fib(3)` and `fib(2)`, and so on. By the time you reach the bottom, `fib(3)` has been computed three separate times. For `fib(35)`, the number of redundant calls is in the tens of millions.

2. **Optimal substructure.** An optimal solution to the whole problem is composed of optimal solutions to the subproblems. The longest common subsequence of `a` and `b` contains, as a substring, the longest common subsequence of some prefix of `a` and some prefix of `b`. If that were not true — if you could somehow do better by using a *sub*-optimal solution to a subproblem — DP wouldn't work.

If a problem has overlapping subproblems but *no* optimal substructure, DP doesn't help (you'd have to search the full space anyway). If it has optimal substructure but no overlap, you just use divide-and-conquer (merge sort, quicksort, FFT). It's the intersection that DP is for.

A useful contrast: the shortest path between two nodes in a graph has optimal substructure (subpaths of shortest paths are shortest paths), which is why Dijkstra and Bellman-Ford are essentially DP. But the *longest simple path* problem — find the longest path that doesn't repeat vertices — has **no** optimal substructure, because stitching together longest sub-paths can introduce repeated vertices. This is why longest simple path is NP-hard while shortest path is polynomial.

## Memoization vs tabulation

There are two dual ways to implement DP, and the distinction is worth taking seriously.

**Top-down memoization** keeps the naive recursive structure and adds a cache: before recursing into a subproblem, check whether you've already solved it. If you have, return the cached answer. If not, compute it, cache it, and return. This is the minimum possible edit from the naive solution — in Python it can be a single `@functools.lru_cache` decorator — and it only computes the subproblems that are actually needed for the particular input. That's a real advantage when the dependency graph is sparse.

**Bottom-up tabulation** abandons recursion entirely. You allocate a table `dp[...]`, figure out the order in which subproblems can be filled so that each cell's dependencies are already computed when you get to it, and fill the table iteratively. This is typically faster because it avoids Python's function-call overhead and the cost of dict lookups, and it has no recursion depth to blow the stack on large inputs. The cost: you solve every subproblem in the table, whether or not it's needed, and you have to think carefully about the fill order.

Both are DP. Both produce the same answer. Pick the one that's easier to reason about for your specific problem — memoization is usually easier to *derive* from a naive recursion, tabulation is usually faster once you have it.

## The four worked examples

Full derivations and complexity analyses live in the module docstrings of each source file — the comments there are substantial and the chapter assumes you'll read them. This section is the one-screen summary of each.

### 1. Fibonacci — [`src/fibonacci.py`](src/fibonacci.py)

The recurrence is `F(n) = F(n−1) + F(n−2)`. The naive recursion itself has running time that satisfies the Fibonacci recurrence, so it is `Θ(φⁿ)` with `φ ≈ 1.618`. The number of calls for `fib_naive(35)` is around 30 million; for `fib_naive(40)`, around 330 million.

Four variants live in the file:

- `fib_naive` — exponential, included for the benchmark and as ground truth in the tests
- `fib_memo` — top-down with an explicit dict cache, `Θ(n)` time, `Θ(n)` space
- `fib_tab` — bottom-up table, `Θ(n)` time, `Θ(n)` space, no recursion
- `fib_rolling` — the observation that `fib_tab` only reads the two most recent entries of `dp`, so you can throw away the array and keep two scalars: `Θ(n)` time, `Θ(1)` space

That last trick — the **rolling array** — is not specific to Fibonacci. It shows up again in LCS and edit distance below, any time a 2D DP only depends on the previous row.

### 2. Longest Common Subsequence — [`src/lcs.py`](src/lcs.py)

Given two strings, find the longest string that appears as a (non-contiguous) subsequence of both. The recurrence is classical:

```
dp[i][j] = dp[i−1][j−1] + 1                  if a[i−1] == b[j−1]
dp[i][j] = max(dp[i−1][j], dp[i][j−1])       otherwise
```

`Θ(nm)` time, `Θ(nm)` space for the full table, or `Θ(min(n, m))` space for length-only via rolling rows. The naive version branches 1 or 2 ways per call depending on the character comparison, giving worst-case `Θ(2^(n+m))`.

LCS is the engine inside `diff`, `git diff`, and most bioinformatics sequence alignment tools. The module also exposes `lcs_reconstruct`, which builds the full DP table and walks it backwards to recover the actual subsequence — a good illustration of the general "reconstruct the decision from the DP table" technique that appears in almost every non-trivial DP.

### 3. 0/1 Knapsack — [`src/knapsack.py`](src/knapsack.py)

Pick a subset of items with `(weight, value)` to maximize total value subject to a capacity constraint. Recurrence:

```
dp[i][c] = dp[i−1][c]                                     if w[i] > c
dp[i][c] = max(dp[i−1][c],  dp[i−1][c − w[i]] + v[i])    otherwise
```

Time and space are `Θ(n·W)`. The space can be collapsed to `Θ(W)` with a rolling array — **iterating `c` from high to low**, which is the classical trick that distinguishes 0/1 knapsack from the unbounded variant.

The critical pedagogical point — explicitly covered in the module docstring — is that **this isn't polynomial in the input size**. `W` is a number; its size in bits is `Θ(log W)`, so `n·W` is exponential in the bit-length of the input. This property, polynomial in the *numerical value* of the input but exponential in its *bit-length*, is called **pseudo-polynomial**. It is why knapsack is in `P` for small-capacity instances and yet remains NP-hard in general. (It's also why integer factoring isn't trivially in P just because you can write an `O(√n)` algorithm — same bit-length trap.)

### 4. Edit distance / Levenshtein — [`src/edit_distance.py`](src/edit_distance.py)

The minimum number of single-character insertions, deletions, or substitutions that turn one string into another. Recurrence:

```
dp[i][j] = dp[i−1][j−1]                                       if a[i−1] == b[j−1]
dp[i][j] = 1 + min(dp[i−1][j], dp[i][j−1], dp[i−1][j−1])     otherwise
```

`Θ(nm)` time and space, `Θ(min(n,m))` space with a rolling array. Naive recursion branches three ways per call and is `Θ(3^(n+m))` — by far the worst of the four.

The module includes `edit_distance_reconstruct`, which recovers an explicit edit script (`match`, `substitute`, `delete`, `insert`), and `apply_edit_script`, which applies a script to the source string. The test suite uses them together: it generates random strings, computes the edit script, applies it, and asserts the result equals the target. That's a stronger invariant than just checking the distance number — it's verifying that the reconstruction is not only correct in count but actually executable.

## Closed forms and sub-linear algorithms for recurrences

So far this chapter has argued that dynamic programming is the fix for exponential-to-polynomial problems. That's true — but it isn't the whole story. DP treats a recurrence as an opaque thing to be computed step by step; it beats naive recursion by *avoiding wasted work*, not by *restructuring the computation*. When a recurrence has enough algebraic structure, restructuring does better than any amount of caching ever will.

Fibonacci is the textbook case, so [`src/fibonacci.py`](src/fibonacci.py) includes three additional variants that step outside the DP pattern entirely:

### Binet's formula — `O(1)` operations, with a catch

There is a classical closed-form expression for the _n_ th Fibonacci number:

```
F(n) = (φⁿ − ψⁿ) / √5
```

where `φ = (1 + √5) / 2 ≈ 1.618` and `ψ = (1 − √5) / 2 ≈ −0.618`. You can verify it by checking that both `φⁿ` and `ψⁿ` satisfy the Fibonacci recurrence, and that the initial conditions work out. Plugging the numbers in gives an exact integer — in the mathematical sense.

In practice, the catch is precision. The formula runs through IEEE 754 doubles, which store ~53 bits (~16 decimal digits) of mantissa. As `n` grows, `φⁿ` eventually exceeds that precision and the rounded integer stops matching the true Fibonacci number. The test suite empirically pins down the breakpoint: on this machine, Binet is exact for all `n < 72` and starts disagreeing with `fib_rolling` somewhere in the 72–80 range. That's a real pedagogical moment — it's the difference between "`O(1)` in theory" and "`O(1)` on inputs small enough that you also didn't need `O(1)`."

### Fast doubling — `O(log n)` operations, exact integers

From the two identities

```
F(2k)   = F(k) · (2·F(k+1) − F(k))
F(2k+1) = F(k)² + F(k+1)²
```

you can compute `(F(n), F(n+1))` from `(F(n/2), F(n/2+1))` in one step. That's one recursive step per bit of `n`, giving `O(log n)` arithmetic operations. Because every operation is on Python's arbitrary-precision integers, the answer is always exact — no precision caveat.

### Matrix exponentiation — `O(log n)` via linear algebra

Define `M = [[1, 1], [1, 0]]`. A quick induction shows that

```
Mⁿ = [[F(n+1), F(n)], [F(n), F(n−1)]]
```

so computing `F(n)` reduces to computing `Mⁿ`, which you can do in `O(log n)` matrix multiplications via repeated squaring. Slightly slower than fast doubling (a 2×2 matrix multiply is four multiplications and a couple of adds), but it **generalizes**: the same technique solves any linear recurrence of the form `a(n) = c₁·a(n−1) + ⋯ + c_k·a(n−k)` in `O(k³ · log n)` by exponentiating the `k × k` companion matrix. Fast doubling doesn't generalize that cleanly, so matrix exponentiation earns its place even though it's redundant for plain Fibonacci.

### What the numbers actually say

From `make bench`:

| n          | `fib_rolling` | `fib_binet` | `fib_fast_doubling` | `fib_matrix` |
| ---------- | ------------- | ----------- | ------------------- | ------------ |
| 10         | 752 ns        | 256 ns      | 506 ns              | 1.2 µs       |
| 50         | 804 ns        | 241 ns      | 723 ns              | 1.4 µs       |
| 100        | 1.4 µs        | _wrong_     | 766 ns              | 1.8 µs       |
| 1 000      | 19.7 µs       | _wrong_     | 1.5 µs              | 4.5 µs       |
| 10 000     | 629 µs        | _wrong_     | 17.6 µs             | 139 µs       |
| 100 000    | 50 ms         | _wrong_     | 713 µs              | 5.0 ms       |
| **10⁶**    | **4.64 s**    | _wrong_     | **27.9 ms**         | **174 ms**   |

A few things leap out:

1. **Fast doubling is 166× faster than `fib_rolling` at n = 10⁶**, while remaining bit-for-bit exact. That's the payoff of `O(log n)` over `O(n)` when the integers have grown big enough to matter.
2. **Binet is the fastest at small n and silently wrong past ~n=72.** This is the most important lesson of the section: "fastest" and "correct" are not the same column of a table. The benchmark omits Binet past its safe range rather than print a number — because that number would be a lie, and a lie presented in a comparison table is worse than a blank.
3. **Matrix exponentiation is slower than fast doubling by ~6×.** Same asymptotic complexity, more constant-factor work per step. It earns its place by generalizing to any linear recurrence, not by winning the benchmark.
4. **Even at n = 10⁶, the `O(log n)` variants are not instant.** That's Python's big-integer arithmetic at work — `F(10⁶)` has roughly 209 000 decimal digits, and each multiplication of two such integers is no longer constant time. This is the fine print under every "O(log n) operations" claim: the operations themselves aren't free when the operands are enormous. CLRS and Knuth are both explicit about this; the chapter should be too.

### The lesson

DP is the right hammer for recurrences with no exploitable structure. For recurrences that _do_ have structure — linearity, a closed form, a doubling identity — algebra does better. The rule of thumb: if the recurrence is linear with constant coefficients and you care about large `n`, reach for matrix exponentiation or a problem-specific doubling identity before reaching for memoization.

## Invariants (what the tests enforce)

- **Every variant agrees.** For each problem, the naive, memoized, tabulated, and rolling variants must produce the same answer for every test input. This catches transcription bugs in a way that individual correctness tests can miss: if a variant is silently wrong, the equivalence check flags it even without hand-verified ground truth. For Fibonacci the equivalence extends to all _seven_ variants (naive, memo, tab, rolling, binet on small n, fast_doubling, matrix).
- **Reconstructions are executable.** Where a problem reconstructs something (the LCS string, the list of chosen knapsack items, the edit script), the test _applies_ the reconstruction and verifies it produces the claimed answer. A wrong-but-optimal-looking reconstruction is a real failure mode and this check catches it.
- **Naive agrees with memoized on small inputs.** For each problem, the naive (exponential) version is cross-checked against the fast variants on inputs small enough that the naive version still terminates in milliseconds. That anchors the whole family against the ground truth of "what the problem actually asks for."
- **Binet's floating-point breakdown is pinned down empirically.** A dedicated test verifies that `fib_binet` is exact for `n < 60` and finds the first `n` at which it starts disagreeing with `fib_rolling`. The test asserts that this first disagreement lands in the range `[60, 100]`, documenting the fact that "O(1) in theory" has a real, finite, measurable range of validity.

33 unit tests in total across the four modules, all green under `make test`.

## Benchmark — the naive explosion, made visible

The whole pedagogical point of DP is that adding a cache converts exponential to polynomial. The benchmark makes this concrete rather than abstract. Numbers below are median-of-5 runs on Python 3.12, WSL2, captured by `make bench`.

### Fibonacci

| n    | naive       | memo     | tab      | rolling  |
| ---- | ----------- | -------- | -------- | -------- |
| 10   | 5.3 μs      | 1.1 μs   | 615 ns   | 307 ns   |
| 20   | 482 μs      | 1.8 μs   | 556 ns   | 297 ns   |
| 25   | 5.3 ms      | 2.2 μs   | 669 ns   | 349 ns   |
| 30   | 59 ms       | 2.8 μs   | 850 ns   | 436 ns   |
| 35   | **682 ms**  | 3.1 μs   | 940 ns   | 536 ns   |
| 100  | —           | 9.1 μs   | 2.6 μs   | 1.3 μs   |
| 1000 | —           | 170 μs   | 36 μs    | 19 μs    |
| 10000| —           | 2.4 ms   | 854 μs   | 628 μs   |

The headline: `fib_naive(35)` takes **682 ms**. `fib_memo(35)` takes **3.1 μs**. That's a ratio of about **220,000×**, with a single change — the addition of a cache dict. Going further, `fib_rolling(35)` is a further 6× faster than `fib_memo` because it avoids Python function-call overhead, dict lookups, and recursion.

At `n = 10,000`, the naive version would take centuries. The rolling version takes 628 μs.

### Longest Common Subsequence

| n    | naive        | memo      | tab       |
| ---- | ------------ | --------- | --------- |
| 4    | 11 μs        | 3.7 μs    | 2.3 μs    |
| 8    | 108 μs       | 9.4 μs    | 3.6 μs    |
| 12   | 4.4 ms       | 22.6 μs   | 6.5 μs    |
| 16   | **161 ms**   | 50.8 μs   | 10.6 μs   |
| 100  | —            | 2.0 ms    | 337 μs    |
| 800  | —            | 217 ms    | 28 ms     |

At `n = 16`, the naive version is already 160 ms and climbing exponentially; the tabulated version is 10 μs (**15,000× faster**). The memoized version is consistently a few times slower than tabulated, entirely because of Python's dict-lookup and function-call overheads; the asymptotic work is identical.

### 0/1 Knapsack

| n    | W     | naive     | memo      | tab       |
| ---- | ----- | --------- | --------- | --------- |
| 15   | 50    | 1.4 ms    | 80 μs     | 22 μs     |
| 22   | 50    | **28 ms** | 171 μs    | 38 μs     |
| 200  | 500   | —         | 34 ms     | 3.4 ms    |
| 400  | 2000  | —         | 338 ms    | 34 ms     |

Note the pseudo-polynomial signature: doubling `n` or doubling `W` roughly doubles the tabulated time, as predicted by `Θ(n·W)`. The 400×2000 entry fits in 34 ms; increase `W` to 20000 and you'd be at 340 ms; at 2 million you'd be in the tens of seconds. That's *polynomial in the value of W*, which is why this algorithm is "fast in practice" on small capacities and "useless" on large ones.

### Edit Distance

| n    | naive        | memo      | tab      |
| ---- | ------------ | --------- | -------- |
| 8    | 104 μs       | 7.5 μs    | 5.3 μs   |
| 10   | **21 ms**    | 33 μs     | 8.4 μs   |
| 100  | —            | 3.0 ms    | 642 μs   |
| 800  | —            | 979 ms    | 93 ms    |

The naive edit distance is the worst offender of the four — it branches **three** ways per call, giving `Θ(3^(n+m))`. At `n = 10` it's already at 21 ms; at `n = 15` it would be seconds. The tabulated version handles `n = 800` in under 100 ms.

### What the numbers show

1. **Naive recursion is catastrophic even at tiny inputs.** Fibonacci at n=35, LCS at n=16, knapsack at n=22, edit distance at n=10 — each is already hundreds of milliseconds when it shouldn't even be measurable.
2. **Memoization alone closes the gap entirely.** Adding a cache turns exponential into polynomial with no other changes.
3. **Tabulation is consistently 2–10× faster than memoization in Python**, entirely because of interpreter overhead. The asymptotic work is the same; the constants favor the iterative version in any language with expensive function calls.
4. **Rolling arrays give another factor of 2–3×** on top of tabulation by eliminating a large table allocation and improving cache behavior, even in Python where memory management is largely opaque.

## Space optimization patterns

The rolling-array trick applies whenever a 2D DP `dp[i][j]` only reads from row `i−1` (and possibly row `i`, for the *current row's* earlier columns). The full table is replaced by two rows, and every time you finish filling the current row, you swap roles.

- **Fibonacci** — only needs the two most recent values, so two scalars replace the array.
- **LCS (length only)** — needs one previous row, so two rows of size `O(min(n,m))` replace the full `Θ(nm)` table.
- **Knapsack (value only)** — one row of size `O(W)` replaces the `Θ(nW)` table, *provided* you iterate `c` from high to low (otherwise you get the unbounded-knapsack solution).
- **Edit distance (length only)** — same as LCS: two rows.

All four rolling variants live in the source files. In every case, the price of the space saving is losing the ability to reconstruct the solution path — the backpointer trail that lets you recover the actual subsequence or item list is gone. If you need the trail, keep the full table.

## Other DP paradigms (brief tour)

This chapter covers four problems that fit the "linear or 2D table" pattern. There are many other shapes of DP that this chapter does *not* cover:

- **Interval DP** — `dp[i][j]` is "optimal value over the interval `[i, j]`". Matrix chain multiplication, optimal binary search trees, burst balloons.
- **Tree DP** — subproblems indexed by tree nodes, often with a "rerooting" trick to propagate answers from root-pivoted subproblems to any-pivot subproblems in `O(n)` total.
- **Bitmask DP** — state is a subset of a small ground set, represented as a bitmask. Canonical for the traveling salesman problem: `dp[S][v]` = shortest path visiting exactly the vertex set `S` and ending at `v`, `Θ(n²·2ⁿ)` time.
- **DP on DAGs** — shortest and longest paths in a directed acyclic graph are DP in disguise; the topological order gives you the fill order for free.
- **Digit DP** — `dp[position][tight][state]` for counting or constructing numbers in a given range with constraints on their digits. Essential for a certain class of combinatorics problems.
- **Probabilistic / expected-value DP** — state is a probability distribution or expected value, transitions are weighted by probabilities.

Kleinberg & Tardos's *Algorithm Design* chapter 6 is the best single treatment of DP as a problem-solving paradigm across these shapes.

## When NOT to use DP

- **Greedy works.** Interval scheduling, Huffman coding, Kruskal/Prim — problems with a matroid structure admit a greedy solution that beats DP on clarity and constants. The exchange argument tells you whether greedy is valid.
- **Divide-and-conquer is simpler.** Merge sort, quicksort, FFT, Strassen — if subproblems are *disjoint* rather than overlapping, there's nothing to memoize.
- **The state space is too large.** TSP with `n = 30` has `2³⁰ ≈ 10⁹` states, which is borderline. With `n = 40`, `2⁴⁰ ≈ 10¹²`, which is hopeless. At that point you switch to branch-and-bound, approximation algorithms, or metaheuristics.
- **No optimal substructure.** Longest *simple* path, minimum-cost Hamiltonian cycle with negative edges that must alternate — if you can't write a recurrence, DP won't save you.
- **Online / streaming problems.** DP assumes you have the full problem instance. If inputs arrive one at a time and you have to commit to decisions, that's an online problem and calls for different techniques.

## References

- **Bellman, R.** (1957). *Dynamic Programming*. Princeton University Press. The founding text. Bellman coined the name "dynamic programming" partly because the word "dynamic" was unimpeachable to a 1950s research sponsor who would have vetoed "research." Worth knowing.
- **CLRS**, 3rd/4th ed., Chapter 15: *Dynamic Programming*. The canonical textbook treatment with careful proofs and clean derivations.
- **Kleinberg & Tardos**, *Algorithm Design*, Chapter 6: *Dynamic Programming*. In my opinion the single best treatment of DP as a problem-solving paradigm — it teaches you how to *find* the recurrence, not just how to implement one once given.
- **Sedgewick & Wayne**, *Algorithms*, 4th ed., §6.6. A gentler introduction with code.
- **Erickson, J.** *Algorithms*. (Available free online.) Chapter 3 on DP is exceptionally clear; Chapter 2 on recursion is the right prerequisite for it.

## Build

```
make         # (no-op alias for test)
make test    # run all 27 unit tests
make bench   # run the benchmark harness (a few seconds)
make clean
```
