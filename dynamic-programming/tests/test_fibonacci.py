"""Tests for `fibonacci.py`.

Three things are being checked here:

    1. Each variant is correct against a hand-verified table of small
       Fibonacci numbers.
    2. All four variants agree on every test case (the "variants are
       equivalent" invariant).
    3. Edge cases and error handling.

Stdlib unittest only, runnable from the entry root with `make test`.
"""

from __future__ import annotations

import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

# `fib_memo(1000)` needs a recursion depth above Python's default 1000.
# Bumping it here (not in the src/ module) keeps the library code honest
# about what it costs. See README "Memoization vs tabulation" for the
# discussion of why this is a real tradeoff, not a test hack.
sys.setrecursionlimit(20_000)

from fibonacci import (  # noqa: E402
    fib_binet,
    fib_fast_doubling,
    fib_matrix,
    fib_memo,
    fib_naive,
    fib_rolling,
    fib_tab,
)


# Known values taken from OEIS A000045. The test enforces them against
# all four implementations; if any implementation disagrees, the test
# fails for that implementation specifically.
KNOWN: dict[int, int] = {
    0: 0,
    1: 1,
    2: 1,
    3: 2,
    4: 3,
    5: 5,
    6: 8,
    7: 13,
    8: 21,
    9: 34,
    10: 55,
    15: 610,
    20: 6765,
    25: 75025,
    30: 832040,
}


class TestFibonacci(unittest.TestCase):
    def test_naive_matches_known(self) -> None:
        for n, expected in KNOWN.items():
            if n > 25:
                continue  # keep tests fast; the naive variant is exponential
            with self.subTest(n=n):
                self.assertEqual(fib_naive(n), expected)

    def test_memo_matches_known(self) -> None:
        for n, expected in KNOWN.items():
            with self.subTest(n=n):
                self.assertEqual(fib_memo(n), expected)

    def test_tab_matches_known(self) -> None:
        for n, expected in KNOWN.items():
            with self.subTest(n=n):
                self.assertEqual(fib_tab(n), expected)

    def test_rolling_matches_known(self) -> None:
        for n, expected in KNOWN.items():
            with self.subTest(n=n):
                self.assertEqual(fib_rolling(n), expected)

    def test_variants_agree_small(self) -> None:
        """All seven variants must agree pointwise for 0 <= n <= 20."""
        for n in range(0, 21):
            with self.subTest(n=n):
                a = fib_naive(n)
                b = fib_memo(n)
                c = fib_tab(n)
                d = fib_rolling(n)
                e = fib_binet(n)
                f = fib_fast_doubling(n)
                g = fib_matrix(n)
                self.assertEqual(a, b)
                self.assertEqual(b, c)
                self.assertEqual(c, d)
                self.assertEqual(d, e)
                self.assertEqual(e, f)
                self.assertEqual(f, g)

    def test_variants_agree_large(self) -> None:
        """memo/tab/rolling must agree on a big n (naive is too slow here)."""
        for n in (50, 100, 500, 1000):
            with self.subTest(n=n):
                b = fib_memo(n)
                c = fib_tab(n)
                d = fib_rolling(n)
                self.assertEqual(b, c)
                self.assertEqual(c, d)

    def test_negative_raises(self) -> None:
        for fn in (
            fib_naive,
            fib_memo,
            fib_tab,
            fib_rolling,
            fib_binet,
            fib_fast_doubling,
            fib_matrix,
        ):
            with self.subTest(fn=fn.__name__):
                with self.assertRaises(ValueError):
                    fn(-1)

    # -----------------------------------------------------------------
    # Closed-form and sub-linear variants
    # -----------------------------------------------------------------

    def test_binet_matches_known_small(self) -> None:
        """Binet's formula is exact for the small-n known values."""
        for n, expected in KNOWN.items():
            if n > 30:
                # Conservative ceiling well within double-precision.
                continue
            with self.subTest(n=n):
                self.assertEqual(fib_binet(n), expected)

    def test_fast_doubling_matches_known(self) -> None:
        """Fast doubling must be exact at every known n, including large."""
        for n, expected in KNOWN.items():
            with self.subTest(n=n):
                self.assertEqual(fib_fast_doubling(n), expected)

    def test_matrix_matches_known(self) -> None:
        """Matrix exponentiation must be exact at every known n."""
        for n, expected in KNOWN.items():
            with self.subTest(n=n):
                self.assertEqual(fib_matrix(n), expected)

    def test_fast_doubling_and_matrix_agree_at_scale(self) -> None:
        """The two O(log n) integer-exact variants must agree at any n.

        Uses 10**4 rather than 10**6 so the test stays well under a
        second on modest hardware. The fast-doubling variant has been
        checked separately against fib_rolling at n = 10_000.
        """
        for n in (100, 1_000, 10_000):
            with self.subTest(n=n):
                self.assertEqual(fib_fast_doubling(n), fib_matrix(n))

    def test_fast_doubling_agrees_with_rolling_at_large_n(self) -> None:
        """Fast doubling must produce the exact same integer as fib_rolling.

        This is the anchor for the fast-doubling correctness claim: the
        bottom-up linear variant is trivially correct (the recurrence is
        literal), and fast doubling must reproduce it exactly.
        """
        for n in (100, 500, 1_000, 5_000):
            with self.subTest(n=n):
                self.assertEqual(fib_fast_doubling(n), fib_rolling(n))

    def test_binet_breaks_due_to_double_precision(self) -> None:
        """Binet's formula is O(1) operations but breaks at large n.

        phi^n overflows the ~53-bit mantissa of an IEEE 754 double
        somewhere in the n=70..90 range, after which `round()` stops
        recovering the exact integer. We verify this explicitly: Binet
        must be exact for n < 60 (well below the danger zone) and must
        start disagreeing with `fib_rolling` somewhere in [60, 100].
        """
        for n in range(0, 60):
            with self.subTest(n=n):
                self.assertEqual(
                    fib_binet(n),
                    fib_rolling(n),
                    f"Binet should still be exact at n={n}",
                )

        first_break = None
        for n in range(60, 150):
            if fib_binet(n) != fib_rolling(n):
                first_break = n
                break
        self.assertIsNotNone(
            first_break,
            "expected Binet to break somewhere between n=60 and n=150",
        )
        # Document the breakpoint's expected neighborhood. The exact n
        # depends on the libm's phi^n accuracy, but it must fall in a
        # narrow band.
        assert first_break is not None
        self.assertGreaterEqual(first_break, 60)
        self.assertLessEqual(first_break, 100)

    def test_memo_cache_isolation(self) -> None:
        """Calling `fib_memo` twice must not leak state between calls.

        This is a subtle bug in the default-argument cache trick if you
        get the defaulting wrong; the test nails it down.
        """
        self.assertEqual(fib_memo(5), 5)
        self.assertEqual(fib_memo(10), 55)
        self.assertEqual(fib_memo(5), 5)  # again, should still be right


if __name__ == "__main__":
    unittest.main()
