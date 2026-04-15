"""Unit tests for the `attention` module.

Everything here uses Python's stdlib `unittest` -- no pytest, no external
deps beyond numpy (which is the one external dep for the whole entry).
Run from the entry root with `make test` or
`python3 -m unittest discover -s tests -v`.

The tests are organized around *numerical invariants* rather than
implementation details, so they also serve as documentation of what
scaled dot-product attention is supposed to guarantee:

  * softmax rows sum to 1
  * attention weights are in [0, 1]
  * identical queries produce uniform attention
  * dominant dot-products produce near-peaked attention
  * causal masks zero out the upper triangle
  * multi-head shape preservation and seed reproducibility
  * the softmax implementation is invariant to additive constants
"""

from __future__ import annotations

import os
import sys
import unittest

import numpy as np

# Put `<entry>/src` on sys.path so `import attention` works without a package
# install. This mirrors the setup in `a-star/tests/test_astar.py`.
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

import attention  # noqa: E402
from attention import (  # noqa: E402
    MultiHeadAttention,
    causal_mask,
    scaled_dot_product_attention,
    softmax,
)


TOL = 1e-9


class TestSoftmax(unittest.TestCase):
    def test_softmax_sums_to_one(self):
        rng = np.random.default_rng(0)
        x = rng.standard_normal((5, 7))
        p = softmax(x, axis=-1)
        self.assertTrue(np.allclose(p.sum(axis=-1), 1.0, atol=TOL))

    def test_softmax_nonnegative(self):
        rng = np.random.default_rng(1)
        x = rng.standard_normal((3, 4, 5))
        p = softmax(x, axis=-1)
        self.assertTrue((p >= 0).all())
        self.assertTrue((p <= 1).all())

    def test_softmax_invariant_to_additive_constant(self):
        """The classical max-subtraction trick: softmax(x) == softmax(x + c)
        for any scalar c, because both the numerator and denominator gain
        exp(c) and it cancels. A naive implementation that forgets to subtract
        the per-slice max will overflow on inputs like x + 1e6. This test
        exercises the numerical stability directly."""
        rng = np.random.default_rng(2)
        x = rng.standard_normal((4, 8))
        p_plain = softmax(x, axis=-1)
        p_shifted = softmax(x + 1e6, axis=-1)
        self.assertTrue(np.allclose(p_plain, p_shifted, atol=TOL))

    def test_softmax_axis_argument(self):
        x = np.array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]])
        p0 = softmax(x, axis=0)  # normalize down columns
        p1 = softmax(x, axis=1)  # normalize across rows
        self.assertTrue(np.allclose(p0.sum(axis=0), 1.0, atol=TOL))
        self.assertTrue(np.allclose(p1.sum(axis=1), 1.0, atol=TOL))


class TestScaledDotProductShape(unittest.TestCase):
    def test_output_shape_single_sequence(self):
        rng = np.random.default_rng(3)
        seq_len, d_k, d_v = 6, 4, 8
        Q = rng.standard_normal((seq_len, d_k))
        K = rng.standard_normal((seq_len, d_k))
        V = rng.standard_normal((seq_len, d_v))
        out, w = scaled_dot_product_attention(Q, K, V)
        self.assertEqual(out.shape, (seq_len, d_v))
        self.assertEqual(w.shape, (seq_len, seq_len))

    def test_output_shape_batched(self):
        rng = np.random.default_rng(4)
        batch, seq_len, d_k, d_v = 3, 5, 4, 7
        Q = rng.standard_normal((batch, seq_len, d_k))
        K = rng.standard_normal((batch, seq_len, d_k))
        V = rng.standard_normal((batch, seq_len, d_v))
        out, w = scaled_dot_product_attention(Q, K, V)
        self.assertEqual(out.shape, (batch, seq_len, d_v))
        self.assertEqual(w.shape, (batch, seq_len, seq_len))

    def test_different_seq_len_for_kv(self):
        # Cross-attention style: query and key/value sequences have different
        # lengths. The output should be shape (seq_len_q, d_v).
        rng = np.random.default_rng(5)
        seq_q, seq_k, d_k, d_v = 3, 5, 4, 6
        Q = rng.standard_normal((seq_q, d_k))
        K = rng.standard_normal((seq_k, d_k))
        V = rng.standard_normal((seq_k, d_v))
        out, w = scaled_dot_product_attention(Q, K, V)
        self.assertEqual(out.shape, (seq_q, d_v))
        self.assertEqual(w.shape, (seq_q, seq_k))


class TestScaledDotProductWeights(unittest.TestCase):
    def test_rows_sum_to_one(self):
        rng = np.random.default_rng(6)
        Q = rng.standard_normal((4, 5))
        K = rng.standard_normal((4, 5))
        V = rng.standard_normal((4, 7))
        _, w = scaled_dot_product_attention(Q, K, V)
        self.assertTrue(np.allclose(w.sum(axis=-1), 1.0, atol=TOL))

    def test_weights_in_unit_interval(self):
        rng = np.random.default_rng(7)
        Q = rng.standard_normal((4, 5))
        K = rng.standard_normal((4, 5))
        V = rng.standard_normal((4, 7))
        _, w = scaled_dot_product_attention(Q, K, V)
        self.assertTrue((w >= 0).all())
        self.assertTrue((w <= 1).all())

    def test_uniform_attention_on_identical_queries_and_keys(self):
        """If every Q row is the same and every K row is the same, then every
        Q @ K^T entry is the same scalar, softmax produces the uniform
        distribution 1/seq_len, and every row of the weight matrix is
        identically 1/seq_len. A classical sanity check."""
        seq_len, d_k, d_v = 8, 4, 6
        q_row = np.array([0.3, -0.2, 0.1, 0.5])
        k_row = np.array([1.0, 0.0, -0.5, 0.8])
        Q = np.tile(q_row, (seq_len, 1))
        K = np.tile(k_row, (seq_len, 1))
        V = np.arange(seq_len * d_v, dtype=np.float64).reshape(seq_len, d_v)
        _, w = scaled_dot_product_attention(Q, K, V)
        expected = np.full((seq_len, seq_len), 1.0 / seq_len)
        self.assertTrue(np.allclose(w, expected, atol=TOL))

    def test_dominant_query_concentrates_attention(self):
        """If one query has a much larger dot product with one particular key
        than with any other, the corresponding attention weight should go to
        ~1 and the others to ~0. The sqrt(d_k) scaling should not flatten
        this signal -- a 100x larger score survives the division."""
        seq_len, d_k = 5, 4
        # Build Q, K so that query 0 aligns strongly with key 0 and weakly
        # with all other keys. All other queries are orthogonal to every key.
        Q = np.zeros((seq_len, d_k))
        K = np.zeros((seq_len, d_k))
        Q[0] = np.array([100.0, 0, 0, 0])  # huge magnitude in dimension 0
        K[0] = np.array([100.0, 0, 0, 0])
        V = np.eye(seq_len)  # so output[0] lets us read off which key won
        _, w = scaled_dot_product_attention(Q, K, V)
        # Row 0 should be (~1, ~0, ~0, ~0, ~0).
        self.assertAlmostEqual(w[0, 0], 1.0, places=6)
        for j in range(1, seq_len):
            self.assertAlmostEqual(w[0, j], 0.0, places=6)

    def test_output_is_convex_combination_of_values(self):
        """Every output row is a weighted sum of the V rows with nonneg
        weights that sum to 1. Therefore every output row lies inside the
        convex hull of the V rows: coordinate-wise, the output is between
        the min and max of the corresponding V column."""
        rng = np.random.default_rng(8)
        seq_len, d_k, d_v = 7, 4, 5
        Q = rng.standard_normal((seq_len, d_k))
        K = rng.standard_normal((seq_len, d_k))
        V = rng.standard_normal((seq_len, d_v))
        out, _ = scaled_dot_product_attention(Q, K, V)
        v_min = V.min(axis=0)
        v_max = V.max(axis=0)
        self.assertTrue((out >= v_min - TOL).all())
        self.assertTrue((out <= v_max + TOL).all())


class TestCausalMask(unittest.TestCase):
    def test_causal_mask_shape_and_pattern(self):
        m = causal_mask(4)
        self.assertEqual(m.shape, (4, 4))
        self.assertEqual(m.dtype, np.bool_)
        # True iff j <= i.
        for i in range(4):
            for j in range(4):
                self.assertEqual(bool(m[i, j]), j <= i)

    def test_causal_mask_zeros_future_positions(self):
        rng = np.random.default_rng(9)
        seq_len, d_k, d_v = 6, 4, 5
        Q = rng.standard_normal((seq_len, d_k))
        K = rng.standard_normal((seq_len, d_k))
        V = rng.standard_normal((seq_len, d_v))
        m = causal_mask(seq_len)
        _, w = scaled_dot_product_attention(Q, K, V, mask=m)
        # Upper triangle (strictly above the diagonal) must be ~0.
        for i in range(seq_len):
            for j in range(i + 1, seq_len):
                self.assertLess(abs(w[i, j]), 1e-10)
        # Each row still sums to 1 over the unmasked positions.
        self.assertTrue(np.allclose(w.sum(axis=-1), 1.0, atol=TOL))

    def test_causal_first_row_only_attends_to_self(self):
        """Position 0 in a causal mask can only attend to position 0, so
        row 0 of the weight matrix must be a one-hot at column 0."""
        rng = np.random.default_rng(10)
        seq_len, d_k, d_v = 5, 4, 4
        Q = rng.standard_normal((seq_len, d_k))
        K = rng.standard_normal((seq_len, d_k))
        V = rng.standard_normal((seq_len, d_v))
        _, w = scaled_dot_product_attention(Q, K, V, mask=causal_mask(seq_len))
        self.assertAlmostEqual(w[0, 0], 1.0, places=9)
        for j in range(1, seq_len):
            self.assertAlmostEqual(w[0, j], 0.0, places=9)


class TestMultiHeadAttention(unittest.TestCase):
    def test_shape_preservation(self):
        d_model, num_heads = 16, 4
        seq_len = 7
        mha = MultiHeadAttention(d_model, num_heads, seed=0)
        rng = np.random.default_rng(11)
        X = rng.standard_normal((seq_len, d_model))
        out, weights = mha(X)
        self.assertEqual(out.shape, (seq_len, d_model))
        self.assertEqual(len(weights), num_heads)
        for w in weights:
            self.assertEqual(w.shape, (seq_len, seq_len))
            self.assertTrue(np.allclose(w.sum(axis=-1), 1.0, atol=TOL))

    def test_shape_preservation_batched(self):
        d_model, num_heads = 12, 3
        batch, seq_len = 2, 5
        mha = MultiHeadAttention(d_model, num_heads, seed=1)
        rng = np.random.default_rng(12)
        X = rng.standard_normal((batch, seq_len, d_model))
        out, weights = mha(X)
        self.assertEqual(out.shape, (batch, seq_len, d_model))
        self.assertEqual(len(weights), num_heads)
        for w in weights:
            self.assertEqual(w.shape, (batch, seq_len, seq_len))

    def test_different_seeds_give_different_outputs(self):
        d_model, num_heads = 8, 2
        seq_len = 4
        mha_a = MultiHeadAttention(d_model, num_heads, seed=0)
        mha_b = MultiHeadAttention(d_model, num_heads, seed=1)
        X = np.arange(seq_len * d_model, dtype=np.float64).reshape(seq_len, d_model)
        out_a, _ = mha_a(X)
        out_b, _ = mha_b(X)
        # Very unlikely to collide -- 32 floats match to machine precision.
        self.assertFalse(np.allclose(out_a, out_b, atol=1e-6))

    def test_reproducibility_same_seed(self):
        d_model, num_heads = 8, 2
        seq_len = 4
        X = np.arange(seq_len * d_model, dtype=np.float64).reshape(seq_len, d_model)
        out_1, _ = MultiHeadAttention(d_model, num_heads, seed=42)(X)
        out_2, _ = MultiHeadAttention(d_model, num_heads, seed=42)(X)
        self.assertTrue(np.allclose(out_1, out_2, atol=TOL))

    def test_d_model_must_divide_num_heads(self):
        with self.assertRaises(ValueError):
            MultiHeadAttention(d_model=10, num_heads=3)

    def test_mha_causal_mask_zeros_future(self):
        d_model, num_heads = 8, 2
        seq_len = 5
        mha = MultiHeadAttention(d_model, num_heads, seed=7)
        rng = np.random.default_rng(13)
        X = rng.standard_normal((seq_len, d_model))
        m = causal_mask(seq_len)
        _, weights = mha(X, mask=m)
        for h, w in enumerate(weights):
            for i in range(seq_len):
                for j in range(i + 1, seq_len):
                    self.assertLess(abs(w[i, j]), 1e-10, f"head {h} leaked at ({i},{j})")


class TestAdditiveMask(unittest.TestCase):
    def test_additive_minus_inf_mask_matches_boolean(self):
        """The two mask conventions -- boolean True=keep vs additive -inf for
        blocked -- should produce the same weight matrix."""
        rng = np.random.default_rng(14)
        seq_len, d_k, d_v = 4, 3, 3
        Q = rng.standard_normal((seq_len, d_k))
        K = rng.standard_normal((seq_len, d_k))
        V = rng.standard_normal((seq_len, d_v))

        bool_mask = causal_mask(seq_len)
        add_mask = np.where(bool_mask, 0.0, -1e30)

        _, w_bool = scaled_dot_product_attention(Q, K, V, mask=bool_mask)
        _, w_add = scaled_dot_product_attention(Q, K, V, mask=add_mask)
        self.assertTrue(np.allclose(w_bool, w_add, atol=TOL))


class TestSelfAttentionOnIdenticalTokens(unittest.TestCase):
    def test_identical_embeddings_give_uniform_self_attention(self):
        """If every row of the input is the same vector (say, a sequence of
        `seq_len` copies of the same token's embedding), then Q, K, V rows
        are all identical, and self-attention must produce the uniform
        distribution in every row."""
        seq_len, d = 5, 6
        row = np.array([0.4, -0.1, 0.3, 0.2, -0.5, 0.1])
        X = np.tile(row, (seq_len, 1))
        _, w = scaled_dot_product_attention(X, X, X)
        expected = np.full((seq_len, seq_len), 1.0 / seq_len)
        self.assertTrue(np.allclose(w, expected, atol=TOL))


if __name__ == "__main__":
    unittest.main()
