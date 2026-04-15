"""Benchmark harness for the dynamic-programming entry.

For each of the four canonical problems (Fibonacci, LCS, knapsack, edit
distance) we measure wall time of three variants:

    * naive recursion (exponential) -- with a cutoff for size
    * top-down memoization (polynomial)
    * bottom-up tabulation (polynomial)

The story the tables must tell:

    1. Naive explodes. Fibonacci is the headline: a few tens of seconds
       at n=35 while memoization finishes in microseconds.
    2. Memoized and tabulated share the same big-O but tabulation is
       faster by a small constant factor in Python, because dict lookups
       and function calls are more expensive than array access.
    3. Scaling is linear (Fibonacci) or quadratic (LCS / knapsack / edit
       distance) in n, visible by doubling the input size and watching
       the runtime grow by the expected factor.

Stdlib only: `time.perf_counter`, `statistics.median`, `sys.setrecursionlimit`.
Run with `make bench` from the entry root.
"""

from __future__ import annotations

import os
import random
import statistics
import sys
import time
from typing import Callable, List, Tuple

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

# Deep recursion for the naive variants (and for large memoized inputs).
sys.setrecursionlimit(50_000)

from fibonacci import (  # noqa: E402
    fib_binet,
    fib_fast_doubling,
    fib_matrix,
    fib_memo,
    fib_naive,
    fib_rolling,
    fib_tab,
)
from lcs import lcs_memo, lcs_naive, lcs_tab  # noqa: E402
from knapsack import (  # noqa: E402
    knapsack_memo,
    knapsack_naive,
    knapsack_tab,
)
from edit_distance import (  # noqa: E402
    edit_distance_memo,
    edit_distance_naive,
    edit_distance_tab,
)


# ---------------------------------------------------------------------------
# Timing helper
# ---------------------------------------------------------------------------

def median_time_ms(fn: Callable[[], object], repeats: int) -> float:
    """Return median wall time of `fn()` in milliseconds over `repeats` runs.

    Median (not min) is the same policy the A* bench uses: it smooths
    over Python GC / OS scheduling without being misleading on long
    runs the way `min` can be.
    """
    times: List[float] = []
    for _ in range(repeats):
        t0 = time.perf_counter()
        fn()
        t1 = time.perf_counter()
        times.append((t1 - t0) * 1000.0)
    return statistics.median(times)


def fmt_ms(ms: float) -> str:
    """Format a wall time nicely at whatever scale is readable."""
    if ms >= 1000.0:
        return f"{ms / 1000.0:>8.3f}s "
    if ms >= 1.0:
        return f"{ms:>8.3f}ms"
    if ms >= 0.001:
        return f"{ms * 1000.0:>8.3f}us"
    return f"{ms * 1_000_000.0:>8.3f}ns"


# ---------------------------------------------------------------------------
# Fibonacci
# ---------------------------------------------------------------------------

def bench_fibonacci() -> None:
    print("\n=== Fibonacci ===")
    print("  variants: fib_naive, fib_memo, fib_tab, fib_rolling")
    print(
        "  fib_naive is exponential (~phi^n); we cut it off past n=35 so "
        "the harness stays under a minute."
    )
    print()

    naive_ns = [10, 20, 25, 30, 35]
    # We stop at 10_000 for the memoized variant because Python recursion
    # depth puts a hard ceiling on `fib_memo(n)` around n ~ 10_000-20_000
    # even with setrecursionlimit bumped, since each frame consumes real
    # C stack space. `fib_tab` and `fib_rolling` have no such limit.
    poly_ns = [100, 1_000, 10_000]

    # Small-n table: includes naive, one run each (naive is deterministic).
    print(f"  {'n':>7} | {'naive':>10} | {'memo':>10} | {'tab':>10} | {'rolling':>10}")
    print("  " + "-" * 62)
    for n in naive_ns:
        t_naive = median_time_ms(lambda: fib_naive(n), repeats=1)
        t_memo = median_time_ms(lambda: fib_memo(n), repeats=5)
        t_tab = median_time_ms(lambda: fib_tab(n), repeats=5)
        t_roll = median_time_ms(lambda: fib_rolling(n), repeats=5)
        print(
            f"  {n:>7d} | {fmt_ms(t_naive):>10} | {fmt_ms(t_memo):>10} | "
            f"{fmt_ms(t_tab):>10} | {fmt_ms(t_roll):>10}"
        )

    # Large-n table: memo / tab / rolling only.
    print()
    print(f"  {'n':>7} | {'naive':>10} | {'memo':>10} | {'tab':>10} | {'rolling':>10}")
    print("  " + "-" * 62)
    for n in poly_ns:
        t_memo = median_time_ms(lambda: fib_memo(n), repeats=5)
        t_tab = median_time_ms(lambda: fib_tab(n), repeats=5)
        t_roll = median_time_ms(lambda: fib_rolling(n), repeats=5)
        print(
            f"  {n:>7d} | {'--':>10} | {fmt_ms(t_memo):>10} | "
            f"{fmt_ms(t_tab):>10} | {fmt_ms(t_roll):>10}"
        )

    # Closed-form and sub-linear variants. This is the "plot twist" in
    # the chapter: once you step outside the DP pattern there are ways to
    # compute F(n) in O(1) arithmetic ops (Binet, but it breaks) or in
    # O(log n) ops (fast doubling and matrix exponentiation, both exact).
    #
    # For this table we run the log-n variants against fib_rolling on
    # inputs where rolling itself is still fast enough to time. The
    # contrast really opens up at n = 10**6, which is past the point
    # where memoization's recursion depth works at all.
    print()
    print("  -- closed-form and sub-linear variants --")
    print(
        f"  {'n':>7} | {'rolling':>10} | {'binet':>10} | "
        f"{'fast_dbl':>10} | {'matrix':>10}"
    )
    print("  " + "-" * 62)
    for n in (10, 50, 100, 1_000, 10_000, 100_000, 1_000_000):
        # fib_binet is dramatically wrong past ~n=75; leave it out of
        # the large-n rows to avoid misreporting a "fast" but incorrect
        # variant as competitive.
        t_roll = median_time_ms(lambda: fib_rolling(n), repeats=3)
        if n <= 70:
            t_binet = median_time_ms(lambda: fib_binet(n), repeats=10)
            binet_str = fmt_ms(t_binet)
        else:
            binet_str = "(wrong)"
        t_fast = median_time_ms(lambda: fib_fast_doubling(n), repeats=5)
        t_mat = median_time_ms(lambda: fib_matrix(n), repeats=5)
        print(
            f"  {n:>7d} | {fmt_ms(t_roll):>10} | {binet_str:>10} | "
            f"{fmt_ms(t_fast):>10} | {fmt_ms(t_mat):>10}"
        )


# ---------------------------------------------------------------------------
# LCS
# ---------------------------------------------------------------------------

def _rand_string(n: int, alphabet: str, rng: random.Random) -> str:
    return "".join(rng.choice(alphabet) for _ in range(n))


def bench_lcs() -> None:
    print("\n=== Longest Common Subsequence ===")
    print("  variants: lcs_naive (exponential), lcs_memo, lcs_tab")
    print("  inputs: two random strings of equal length over a 4-char alphabet")
    print()

    rng = random.Random(0xBADCAFE)

    naive_ns = [4, 8, 12, 16]
    poly_ns = [50, 100, 200, 400, 800]

    print(f"  {'n':>7} | {'naive':>10} | {'memo':>10} | {'tab':>10}")
    print("  " + "-" * 49)
    for n in naive_ns:
        a = _rand_string(n, "abcd", rng)
        b = _rand_string(n, "abcd", rng)
        t_naive = median_time_ms(lambda: lcs_naive(a, b), repeats=1)
        t_memo = median_time_ms(lambda: lcs_memo(a, b), repeats=3)
        t_tab = median_time_ms(lambda: lcs_tab(a, b), repeats=3)
        print(
            f"  {n:>7d} | {fmt_ms(t_naive):>10} | "
            f"{fmt_ms(t_memo):>10} | {fmt_ms(t_tab):>10}"
        )

    print()
    print(f"  {'n':>7} | {'naive':>10} | {'memo':>10} | {'tab':>10}")
    print("  " + "-" * 49)
    for n in poly_ns:
        a = _rand_string(n, "abcd", rng)
        b = _rand_string(n, "abcd", rng)
        t_memo = median_time_ms(lambda: lcs_memo(a, b), repeats=3)
        t_tab = median_time_ms(lambda: lcs_tab(a, b), repeats=3)
        print(
            f"  {n:>7d} | {'--':>10} | {fmt_ms(t_memo):>10} | "
            f"{fmt_ms(t_tab):>10}"
        )


# ---------------------------------------------------------------------------
# Knapsack
# ---------------------------------------------------------------------------

def _rand_items(n: int, w_max: int, v_max: int, rng: random.Random) -> Tuple[List[int], List[int]]:
    w = [rng.randint(1, w_max) for _ in range(n)]
    v = [rng.randint(1, v_max) for _ in range(n)]
    return w, v


def bench_knapsack() -> None:
    print("\n=== 0/1 Knapsack ===")
    print("  variants: knapsack_naive (2^n), knapsack_memo, knapsack_tab")
    print("  note: time is Theta(n*W); doubling W or n should roughly double time.")
    print()

    rng = random.Random(0x5150)

    # Small-n with naive. Use modest capacity so naive doesn't dominate
    # the whole bench.
    naive_configs = [(10, 50), (15, 50), (20, 50), (22, 50)]
    poly_configs = [(100, 500), (200, 500), (200, 1000), (400, 1000), (400, 2000)]

    print(f"  {'n':>5} {'W':>6} | {'naive':>10} | {'memo':>10} | {'tab':>10}")
    print("  " + "-" * 55)
    for n, W in naive_configs:
        w, v = _rand_items(n, 15, 50, rng)
        t_naive = median_time_ms(lambda: knapsack_naive(w, v, W), repeats=1)
        t_memo = median_time_ms(lambda: knapsack_memo(w, v, W), repeats=3)
        t_tab = median_time_ms(lambda: knapsack_tab(w, v, W), repeats=3)
        print(
            f"  {n:>5d} {W:>6d} | {fmt_ms(t_naive):>10} | "
            f"{fmt_ms(t_memo):>10} | {fmt_ms(t_tab):>10}"
        )

    print()
    print(f"  {'n':>5} {'W':>6} | {'naive':>10} | {'memo':>10} | {'tab':>10}")
    print("  " + "-" * 55)
    for n, W in poly_configs:
        w, v = _rand_items(n, 20, 100, rng)
        t_memo = median_time_ms(lambda: knapsack_memo(w, v, W), repeats=3)
        t_tab = median_time_ms(lambda: knapsack_tab(w, v, W), repeats=3)
        print(
            f"  {n:>5d} {W:>6d} | {'--':>10} | "
            f"{fmt_ms(t_memo):>10} | {fmt_ms(t_tab):>10}"
        )


# ---------------------------------------------------------------------------
# Edit distance
# ---------------------------------------------------------------------------

def bench_edit_distance() -> None:
    print("\n=== Edit Distance (Levenshtein) ===")
    print("  variants: edit_distance_naive (3^n), edit_distance_memo, _tab")
    print()

    rng = random.Random(0xFEEDFACE)

    naive_ns = [4, 6, 8, 10]
    poly_ns = [50, 100, 200, 400, 800]

    print(f"  {'n':>7} | {'naive':>10} | {'memo':>10} | {'tab':>10}")
    print("  " + "-" * 49)
    for n in naive_ns:
        a = _rand_string(n, "abcd", rng)
        b = _rand_string(n, "abcd", rng)
        t_naive = median_time_ms(lambda: edit_distance_naive(a, b), repeats=1)
        t_memo = median_time_ms(lambda: edit_distance_memo(a, b), repeats=3)
        t_tab = median_time_ms(lambda: edit_distance_tab(a, b), repeats=3)
        print(
            f"  {n:>7d} | {fmt_ms(t_naive):>10} | "
            f"{fmt_ms(t_memo):>10} | {fmt_ms(t_tab):>10}"
        )

    print()
    print(f"  {'n':>7} | {'naive':>10} | {'memo':>10} | {'tab':>10}")
    print("  " + "-" * 49)
    for n in poly_ns:
        a = _rand_string(n, "abcd", rng)
        b = _rand_string(n, "abcd", rng)
        t_memo = median_time_ms(lambda: edit_distance_memo(a, b), repeats=3)
        t_tab = median_time_ms(lambda: edit_distance_tab(a, b), repeats=3)
        print(
            f"  {n:>7d} | {'--':>10} | {fmt_ms(t_memo):>10} | "
            f"{fmt_ms(t_tab):>10}"
        )


def main() -> None:
    print("Dynamic programming benchmark: naive / memoized / tabulated")
    print("median of N runs, stdlib time.perf_counter()")
    bench_fibonacci()
    bench_lcs()
    bench_knapsack()
    bench_edit_distance()


if __name__ == "__main__":
    main()
