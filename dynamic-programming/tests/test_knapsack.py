"""Tests for `knapsack.py`.

Checks:

    1. Best value on the canonical CLRS-style example.
    2. All four variants agree on small random instances.
    3. `knapsack_reconstruct` actually returns items whose total weight is
       under the capacity and whose total value matches the DP answer.
"""

from __future__ import annotations

import os
import random
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

from knapsack import (  # noqa: E402
    knapsack_memo,
    knapsack_naive,
    knapsack_reconstruct,
    knapsack_rolling,
    knapsack_tab,
)


class TestKnapsack(unittest.TestCase):
    def test_classical_example(self) -> None:
        # Classical test: weights [2,3,4,5], values [3,4,5,6], capacity 5.
        # Best value is 7 (items [0,1] with weights 2+3=5 and values 3+4=7,
        # or items [1,2] with weights 3+4=7 which exceeds capacity -- so
        # only {0,1} works, and {0,2} gives 2+4=6 weight and 3+5=8 value,
        # which is even better).
        #
        # Wait: {0,2} fits (weight 6) -- no it doesn't, capacity is 5.
        # So the optimum is indeed {0,1} with value 7.
        w = [2, 3, 4, 5]
        v = [3, 4, 5, 6]
        C = 5
        for fn in (knapsack_naive, knapsack_memo, knapsack_tab, knapsack_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn(w, v, C), 7)

    def test_zero_capacity(self) -> None:
        for fn in (knapsack_naive, knapsack_memo, knapsack_tab, knapsack_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn([1, 2, 3], [10, 20, 30], 0), 0)

    def test_empty_items(self) -> None:
        for fn in (knapsack_naive, knapsack_memo, knapsack_tab, knapsack_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn([], [], 10), 0)

    def test_take_everything_fits(self) -> None:
        # Capacity is generous: optimum is sum of all values.
        w = [1, 1, 1, 1]
        v = [2, 3, 5, 7]
        C = 100
        for fn in (knapsack_naive, knapsack_memo, knapsack_tab, knapsack_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn(w, v, C), sum(v))

    def test_variants_agree_random(self) -> None:
        rng = random.Random(0xC0FFEE)
        for _ in range(40):
            n = rng.randint(0, 10)
            C = rng.randint(0, 30)
            w = [rng.randint(1, 10) for _ in range(n)]
            v = [rng.randint(1, 20) for _ in range(n)]
            with self.subTest(w=w, v=v, C=C):
                a = knapsack_naive(w, v, C)
                b = knapsack_memo(w, v, C)
                c = knapsack_tab(w, v, C)
                d = knapsack_rolling(w, v, C)
                self.assertEqual(a, b)
                self.assertEqual(b, c)
                self.assertEqual(c, d)

    def test_reconstruction_is_feasible_and_optimal(self) -> None:
        rng = random.Random(0xBEEF)
        for _ in range(30):
            n = rng.randint(0, 8)
            C = rng.randint(0, 25)
            w = [rng.randint(1, 8) for _ in range(n)]
            v = [rng.randint(1, 15) for _ in range(n)]
            with self.subTest(w=w, v=v, C=C):
                best, chosen = knapsack_reconstruct(w, v, C)
                total_w = sum(w[i] for i in chosen)
                total_v = sum(v[i] for i in chosen)
                self.assertLessEqual(total_w, C, "chosen set exceeds capacity")
                self.assertEqual(total_v, best, "chosen value != DP value")
                # Also check chosen indices are unique and in range.
                self.assertEqual(len(chosen), len(set(chosen)))
                for i in chosen:
                    self.assertTrue(0 <= i < n)


if __name__ == "__main__":
    unittest.main()
