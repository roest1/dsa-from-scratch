"""Scaled dot-product attention and multi-head attention, from scratch in NumPy.

This module is the implementation side of the `self-attention` chapter. The
goal is pedagogical: every matrix is visible, every operation is a few lines
of NumPy, and there is nothing hiding behind a framework. If you have ever
read the Transformer paper and wondered where the `sqrt(d_k)` actually lives
in the code, or why the mask is an additive `-inf` rather than a multiplicative
zero, this file is the answer.

Contents
--------
  * `softmax`                        - numerically stable softmax along an axis.
  * `scaled_dot_product_attention`   - the core op: softmax(Q K^T / sqrt(d_k)) V.
  * `causal_mask`                    - lower-triangular mask for LM / decoder
                                       self-attention.
  * `MultiHeadAttention`             - splits Q/K/V into `h` heads, runs scaled
                                       dot-product attention per head,
                                       concatenates, and projects back.

All functions support an arbitrary number of leading batch dimensions via the
`(..., seq_len, d)` convention and `...` indexing in the masking code. That is,
given inputs of shape `(batch, seq_len, d_k)` everything just works, and given
inputs of shape `(seq_len, d_k)` the leading batch dimension is simply absent.

The only import is `numpy`. No PyTorch, TensorFlow, JAX, or any deep-learning
framework appears anywhere in the entry -- that is the entire pedagogical
point: the reader should finish this chapter able to *re-derive* every
`nn.MultiheadAttention` call they have ever made.
"""

from __future__ import annotations

from typing import List, Optional, Tuple

import numpy as np


# ---------------------------------------------------------------------------
# Numerically stable softmax
# ---------------------------------------------------------------------------

def softmax(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """Numerically stable softmax along `axis`.

    Computes `exp(x_i) / sum_j exp(x_j)` for each slice along `axis`. To avoid
    overflow when `x` contains large values (which is the usual case after a
    dot product in high dimensions), we subtract the per-slice maximum before
    exponentiating. The max subtraction is algebraically identical because
    both numerator and denominator pick up the same `exp(-max)` factor, but it
    keeps every intermediate in the representable range for float32 / float64.

    Parameters
    ----------
    x : ndarray
        Input logits.
    axis : int
        Axis along which to normalize. Defaults to the last axis, which is
        what attention wants (the key dimension of a `(seq_len, seq_len)`
        score matrix).

    Returns
    -------
    ndarray
        Same shape as `x`, each slice along `axis` summing to 1.

    Notes
    -----
    A common bug in from-scratch softmax implementations is to forget the max
    subtraction, which makes the function blow up on inputs with magnitudes
    larger than ~700 (the overflow threshold for `np.exp` in float64). Test
    `test_softmax_invariant_to_additive_constant` catches this.
    """
    x = np.asarray(x, dtype=np.float64)
    x_max = np.max(x, axis=axis, keepdims=True)
    e = np.exp(x - x_max)
    return e / np.sum(e, axis=axis, keepdims=True)


# ---------------------------------------------------------------------------
# Scaled dot-product attention
# ---------------------------------------------------------------------------

def scaled_dot_product_attention(
    Q: np.ndarray,
    K: np.ndarray,
    V: np.ndarray,
    mask: Optional[np.ndarray] = None,
) -> Tuple[np.ndarray, np.ndarray]:
    """Scaled dot-product attention: `softmax(Q K^T / sqrt(d_k)) V`.

    The shapes follow the "leading batch dimensions" convention:

        Q : (..., seq_len_q, d_k)
        K : (..., seq_len_k, d_k)
        V : (..., seq_len_k, d_v)

    In self-attention `seq_len_q == seq_len_k` and `Q`, `K`, `V` all come
    from the same input after three linear projections. In cross-attention
    (decoder attending to encoder) they differ.

    Parameters
    ----------
    Q, K, V : ndarray
        Queries, keys, values. Leading dimensions broadcast.
    mask : optional ndarray
        Either a boolean array of shape `(..., seq_len_q, seq_len_k)` where
        `True` marks positions that are *allowed* to attend, or a float array
        of the same shape that is added directly to the scores before softmax
        (in which case blocked positions should be `-inf` or a very large
        negative number). Both conventions are common; we support both.

    Returns
    -------
    output : ndarray
        Shape `(..., seq_len_q, d_v)`. Each output row is a convex combination
        of the `V` rows, weighted by the (softmaxed, possibly masked) scores.
    attention_weights : ndarray
        Shape `(..., seq_len_q, seq_len_k)`. Each row sums to 1. Useful for
        diagnostics and heatmaps; every row is a probability distribution
        over the keys.

    The sqrt(d_k) factor
    --------------------
    The scores `Q K^T` have per-element variance on the order of `d_k` when
    Q and K are random with unit-variance entries -- this is just the variance
    of a sum of `d_k` independent products. Without scaling, the softmax
    operates on values with standard deviation `sqrt(d_k)`, which pushes it
    into a regime where one entry saturates to 1 and the gradients almost
    everywhere vanish. Dividing by `sqrt(d_k)` normalizes the pre-softmax
    scores to unit variance and keeps the softmax in a "soft" regime. This is
    the single most important detail of the Transformer attention formula and
    is spelled out explicitly in the Vaswani et al. paper.
    """
    Q = np.asarray(Q, dtype=np.float64)
    K = np.asarray(K, dtype=np.float64)
    V = np.asarray(V, dtype=np.float64)

    d_k = Q.shape[-1]
    if K.shape[-1] != d_k:
        raise ValueError(
            f"Q and K must have the same last dimension, got {Q.shape[-1]} vs {K.shape[-1]}"
        )
    if V.shape[-2] != K.shape[-2]:
        raise ValueError(
            f"K and V must have the same seq_len (second-to-last dim), got "
            f"{K.shape[-2]} vs {V.shape[-2]}"
        )

    # K.swapaxes(-1, -2) gives K^T along the last two axes. The matmul
    # broadcasts over any leading dimensions, so this is the only line that
    # changes between the single-sequence case and the batched case.
    scores = np.matmul(Q, K.swapaxes(-1, -2)) / np.sqrt(d_k)

    if mask is not None:
        mask = np.asarray(mask)
        if mask.dtype == np.bool_:
            # Boolean convention: True = keep, False = block. Set the blocked
            # scores to a very large negative number so that softmax drives
            # them to exactly zero. We use -1e30 rather than -np.inf because
            # an all-blocked row with -inf produces 0/0 = nan after softmax,
            # whereas -1e30 yields a uniform distribution (still technically
            # wrong, but at least not nan, and in practice callers never pass
            # an all-blocked row).
            scores = np.where(mask, scores, -1e30)
        else:
            # Additive float mask: add directly. Callers pass 0 for "keep"
            # and -inf (or a very negative number) for "block". This is the
            # convention used in the Vaswani paper and in most framework code.
            scores = scores + mask.astype(np.float64)

    attention_weights = softmax(scores, axis=-1)
    output = np.matmul(attention_weights, V)
    return output, attention_weights


# ---------------------------------------------------------------------------
# Masks
# ---------------------------------------------------------------------------

def causal_mask(seq_len: int) -> np.ndarray:
    """Lower-triangular boolean mask for causal / autoregressive self-attention.

    Returns an array of shape `(seq_len, seq_len)` where entry `[i, j]` is
    `True` iff `j <= i`. Feed this as the `mask` argument of
    `scaled_dot_product_attention` to forbid each position from attending
    to future positions. This is how GPT-style language models enforce
    "predict token `i + 1` using only tokens 0..i".

    The implementation is the one line you would expect -- the interesting
    part is *where* the mask is applied (between the score matmul and the
    softmax, not after), because we need the blocked positions to be exactly
    zero in the weight matrix, not merely zero in the output.
    """
    if seq_len < 0:
        raise ValueError(f"seq_len must be non-negative, got {seq_len}")
    return np.tril(np.ones((seq_len, seq_len), dtype=bool))


# ---------------------------------------------------------------------------
# Multi-head attention
# ---------------------------------------------------------------------------

class MultiHeadAttention:
    """Multi-head self-attention with learned linear projections.

    Given an input `X` of shape `(..., seq_len, d_model)`, this module:

      1. Projects `X` to `Q, K, V` via three learned linear maps of shape
         `(d_model, d_model)`.
      2. Splits each of `Q, K, V` into `num_heads` heads of size
         `d_k = d_model / num_heads`, giving shape `(..., num_heads, seq_len, d_k)`.
      3. Runs scaled dot-product attention independently per head.
      4. Concatenates the per-head outputs back to `(..., seq_len, d_model)`.
      5. Applies a final output projection of shape `(d_model, d_model)`.

    For a from-scratch pedagogical chapter we *initialize* the projections
    with a fixed random seed -- we do not train them. The point is to show
    the mechanics of the forward pass, not to learn anything. In a trained
    model the projection weights are the parameters that let each head
    specialize to a different relationship (syntactic, semantic, positional,
    etc.), and the Vaswani paper's head-attention visualizations are the
    standard way to see that specialization in action.

    Parameters
    ----------
    d_model : int
        Size of the model embedding. Must be divisible by `num_heads`.
    num_heads : int
        Number of attention heads.
    seed : int
        Seed for the weight initialization. Fixing the seed makes the
        module's output reproducible across runs, which the tests rely on.
    """

    def __init__(self, d_model: int, num_heads: int, seed: int = 0) -> None:
        if d_model % num_heads != 0:
            raise ValueError(
                f"d_model ({d_model}) must be divisible by num_heads ({num_heads})"
            )
        self.d_model = d_model
        self.num_heads = num_heads
        self.d_k = d_model // num_heads
        self.seed = seed

        # Xavier-ish initialization: scale by 1/sqrt(d_model) so the projected
        # vectors have roughly unit variance if the input does. This is not
        # strictly necessary for the forward-pass-only demo, but it keeps the
        # output magnitudes in a sane range which makes the test
        # `test_scaled_softmax_stays_sharp_with_large_dk` behave predictably.
        rng = np.random.default_rng(seed)
        scale = 1.0 / np.sqrt(d_model)
        self.W_q = rng.standard_normal((d_model, d_model)) * scale
        self.W_k = rng.standard_normal((d_model, d_model)) * scale
        self.W_v = rng.standard_normal((d_model, d_model)) * scale
        self.W_o = rng.standard_normal((d_model, d_model)) * scale

    def _split_heads(self, x: np.ndarray) -> np.ndarray:
        """Reshape `(..., seq_len, d_model)` to `(..., num_heads, seq_len, d_k)`.

        The trick is the final `swapaxes`: after reshaping, the `num_heads`
        dimension is where `d_model` used to be (third-to-last). We swap it
        with `seq_len` so that the last two axes are `(seq_len, d_k)` -- the
        shape that `scaled_dot_product_attention` expects. Broadcasting then
        handles `num_heads` as "just another leading batch dimension".
        """
        *lead, seq_len, d_model = x.shape
        assert d_model == self.d_model
        x = x.reshape(*lead, seq_len, self.num_heads, self.d_k)
        # Move num_heads in front of seq_len so attention broadcasts per head.
        return np.swapaxes(x, -3, -2)

    def _merge_heads(self, x: np.ndarray) -> np.ndarray:
        """Inverse of `_split_heads`: `(..., num_heads, seq_len, d_k)` -> `(..., seq_len, d_model)`."""
        x = np.swapaxes(x, -3, -2)
        *lead, seq_len, num_heads, d_k = x.shape
        return x.reshape(*lead, seq_len, num_heads * d_k)

    def __call__(
        self,
        X: np.ndarray,
        mask: Optional[np.ndarray] = None,
    ) -> Tuple[np.ndarray, List[np.ndarray]]:
        """Forward pass.

        Parameters
        ----------
        X : ndarray
            Input of shape `(..., seq_len, d_model)`.
        mask : optional ndarray
            Optional attention mask of shape `(seq_len, seq_len)` (or
            broadcast-compatible). Applied identically to every head.

        Returns
        -------
        output : ndarray
            Shape `(..., seq_len, d_model)`.
        per_head_weights : list of ndarray
            Length `num_heads`. Each entry has shape `(..., seq_len, seq_len)`
            and is the attention weight matrix produced by that head. This is
            the useful thing to visualize.
        """
        X = np.asarray(X, dtype=np.float64)
        if X.shape[-1] != self.d_model:
            raise ValueError(
                f"Input last dim ({X.shape[-1]}) must equal d_model ({self.d_model})"
            )

        # Project to Q, K, V. Shapes: (..., seq_len, d_model) for each.
        Q = X @ self.W_q
        K = X @ self.W_k
        V = X @ self.W_v

        # Split into heads. Shapes: (..., num_heads, seq_len, d_k).
        Qh = self._split_heads(Q)
        Kh = self._split_heads(K)
        Vh = self._split_heads(V)

        # If a raw (seq_len, seq_len) mask was passed, broadcast-compatibly
        # promote it so it works with the (..., num_heads, ...) leading dims.
        # NumPy broadcasting handles the rest.
        if mask is not None:
            mask = np.asarray(mask)
            # Insert a "num_heads" axis so the same mask applies to every head.
            if mask.ndim == 2:
                mask = mask[np.newaxis, :, :]

        # Per-head scaled dot-product attention. A single matmul under the
        # hood because the (..., num_heads, ...) dims broadcast.
        out_h, weights_h = scaled_dot_product_attention(Qh, Kh, Vh, mask=mask)

        # Merge heads and apply the final output projection.
        out = self._merge_heads(out_h)
        out = out @ self.W_o

        # Split the per-head weights into a list so callers can easily
        # inspect or visualize one head at a time. Each entry has shape
        # (..., seq_len, seq_len).
        per_head_weights = [weights_h[..., h, :, :] for h in range(self.num_heads)]
        return out, per_head_weights
