"""Tests for `lcs.py`.

Checks:

    1. Length correctness against hand-verified cases.
    2. All four length-only variants agree on small random inputs.
    3. `lcs_reconstruct` returns a *valid* subsequence of both strings
       whose length matches the computed LCS length.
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

from lcs import (  # noqa: E402
    lcs_memo,
    lcs_naive,
    lcs_reconstruct,
    lcs_rolling,
    lcs_tab,
)


def is_subsequence(s: str, t: str) -> bool:
    """Return True iff `s` is a subsequence of `t` (not necessarily contiguous)."""
    it = iter(t)
    return all(ch in it for ch in s)


class TestLCS(unittest.TestCase):
    def test_canonical_length(self) -> None:
        # CLRS-style canonical example: LCS("ABCBDAB", "BDCABA") has length 4.
        a, b = "ABCBDAB", "BDCABA"
        self.assertEqual(lcs_naive(a, b), 4)
        self.assertEqual(lcs_memo(a, b), 4)
        self.assertEqual(lcs_tab(a, b), 4)
        self.assertEqual(lcs_rolling(a, b), 4)

    def test_empty_strings(self) -> None:
        for fn in (lcs_naive, lcs_memo, lcs_tab, lcs_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn("", ""), 0)
                self.assertEqual(fn("abc", ""), 0)
                self.assertEqual(fn("", "abc"), 0)

    def test_identical_strings(self) -> None:
        a = "dynamicprogramming"
        for fn in (lcs_memo, lcs_tab, lcs_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn(a, a), len(a))

    def test_disjoint_alphabets(self) -> None:
        for fn in (lcs_naive, lcs_memo, lcs_tab, lcs_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn("abc", "xyz"), 0)

    def test_variants_agree_random(self) -> None:
        rng = random.Random(0xDEADBEEF)
        alphabet = "abcde"
        for _ in range(50):
            n = rng.randint(0, 8)
            m = rng.randint(0, 8)
            a = "".join(rng.choice(alphabet) for _ in range(n))
            b = "".join(rng.choice(alphabet) for _ in range(m))
            with self.subTest(a=a, b=b):
                v_naive = lcs_naive(a, b)
                v_memo = lcs_memo(a, b)
                v_tab = lcs_tab(a, b)
                v_roll = lcs_rolling(a, b)
                self.assertEqual(v_naive, v_memo)
                self.assertEqual(v_memo, v_tab)
                self.assertEqual(v_tab, v_roll)

    def test_reconstruction_is_valid_subsequence(self) -> None:
        """The reconstructed subsequence must be a subsequence of *both*
        inputs, and its length must equal the LCS length."""
        cases = [
            ("ABCBDAB", "BDCABA"),
            ("AGGTAB", "GXTXAYB"),
            ("kitten", "sitting"),
            ("", ""),
            ("", "abc"),
            ("abc", ""),
            ("abcabc", "abcabc"),
            ("abcdef", "zyxwvu"),
        ]
        for a, b in cases:
            with self.subTest(a=a, b=b):
                length, sub = lcs_reconstruct(a, b)
                self.assertEqual(len(sub), length)
                self.assertTrue(is_subsequence(sub, a))
                self.assertTrue(is_subsequence(sub, b))
                self.assertEqual(length, lcs_tab(a, b))


if __name__ == "__main__":
    unittest.main()
