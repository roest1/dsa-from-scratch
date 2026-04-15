"""Tests for `edit_distance.py`.

Checks:

    1. Hand-verified distances.
    2. All four variants agree on small random inputs.
    3. The reconstructed edit script actually transforms `a` into `b`
       and its non-match operation count equals the computed distance.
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

from edit_distance import (  # noqa: E402
    apply_edit_script,
    edit_distance_memo,
    edit_distance_naive,
    edit_distance_reconstruct,
    edit_distance_rolling,
    edit_distance_tab,
)


class TestEditDistance(unittest.TestCase):
    def test_kitten_sitting(self) -> None:
        # The textbook example: edit_distance("kitten", "sitting") = 3
        # (substitute k->s, substitute e->i, insert g).
        for fn in (
            edit_distance_naive,
            edit_distance_memo,
            edit_distance_tab,
            edit_distance_rolling,
        ):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn("kitten", "sitting"), 3)

    def test_empty_strings(self) -> None:
        for fn in (
            edit_distance_naive,
            edit_distance_memo,
            edit_distance_tab,
            edit_distance_rolling,
        ):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn("", ""), 0)
                self.assertEqual(fn("abc", ""), 3)
                self.assertEqual(fn("", "abcd"), 4)

    def test_identical_strings(self) -> None:
        for fn in (edit_distance_memo, edit_distance_tab, edit_distance_rolling):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn("same", "same"), 0)

    def test_completely_different(self) -> None:
        # "abc" -> "xyz": three substitutions.
        for fn in (
            edit_distance_naive,
            edit_distance_memo,
            edit_distance_tab,
            edit_distance_rolling,
        ):
            with self.subTest(fn=fn.__name__):
                self.assertEqual(fn("abc", "xyz"), 3)

    def test_variants_agree_random(self) -> None:
        rng = random.Random(0x5EED)
        alphabet = "abcd"
        for _ in range(50):
            n = rng.randint(0, 6)
            m = rng.randint(0, 6)
            a = "".join(rng.choice(alphabet) for _ in range(n))
            b = "".join(rng.choice(alphabet) for _ in range(m))
            with self.subTest(a=a, b=b):
                v_naive = edit_distance_naive(a, b)
                v_memo = edit_distance_memo(a, b)
                v_tab = edit_distance_tab(a, b)
                v_roll = edit_distance_rolling(a, b)
                self.assertEqual(v_naive, v_memo)
                self.assertEqual(v_memo, v_tab)
                self.assertEqual(v_tab, v_roll)

    def test_script_applies_correctly(self) -> None:
        """Applying the reconstructed edit script to `a` must yield `b`,
        and the number of non-`match` operations must equal the distance."""
        cases = [
            ("kitten", "sitting"),
            ("intention", "execution"),
            ("", ""),
            ("", "abc"),
            ("abc", ""),
            ("same", "same"),
            ("abc", "xyz"),
            ("dynamic", "dynamite"),
        ]
        for a, b in cases:
            with self.subTest(a=a, b=b):
                distance, script = edit_distance_reconstruct(a, b)
                self.assertEqual(apply_edit_script(a, script), b)
                non_match = sum(1 for op in script if not op.startswith("match "))
                self.assertEqual(distance, non_match)
                self.assertEqual(distance, edit_distance_tab(a, b))

    def test_script_applies_random(self) -> None:
        rng = random.Random(0xABC123)
        alphabet = "abcd"
        for _ in range(30):
            n = rng.randint(0, 6)
            m = rng.randint(0, 6)
            a = "".join(rng.choice(alphabet) for _ in range(n))
            b = "".join(rng.choice(alphabet) for _ in range(m))
            with self.subTest(a=a, b=b):
                d, script = edit_distance_reconstruct(a, b)
                self.assertEqual(apply_edit_script(a, script), b)
                non_match = sum(1 for op in script if not op.startswith("match "))
                self.assertEqual(d, non_match)


if __name__ == "__main__":
    unittest.main()
