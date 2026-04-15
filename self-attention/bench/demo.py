"""Self-attention demo: show the mechanism actually working on a toy sequence.

This is the "benchmark" for the self-attention chapter, in the same spirit
as a-star/bench/bench.py but with a different shape of output: instead of
timing numbers, we print the *attention weight matrix* as an ASCII heatmap,
so the reader can see that scaled dot-product attention does what the
formula says it does.

The sequence is a hand-crafted toy: six string tokens, each mapped to a
small 8-dimensional integer vector. We then run self-attention with
`Q = K = V = embeddings` and print the resulting (6, 6) weight matrix. The
demo also shows the causal-masked version (upper triangle zero), and a
2-head multi-head attention run.

Everything is numpy + stdlib. Output is pure ASCII (with a tiny Unicode
block-character variant for extra visual punch). Run with `make bench`.
"""

from __future__ import annotations

import os
import sys

import numpy as np

# Put `<entry>/src` on sys.path so `import attention` works from the bench/
# subdirectory without any package install.
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, os.pardir, "src"))
if SRC not in sys.path:
    sys.path.insert(0, SRC)

from attention import (  # noqa: E402
    MultiHeadAttention,
    causal_mask,
    scaled_dot_product_attention,
)


# ---------------------------------------------------------------------------
# Toy sequence and embeddings
# ---------------------------------------------------------------------------

TOKENS = ["the", "cat", "sat", "on", "the", "mat"]

# Hand-crafted 8-dim "embeddings". These are not learned -- they are just
# small integer vectors chosen so that the attention pattern is visibly
# non-uniform (and so that the two occurrences of "the" have *identical*
# embeddings, which then produces identical rows in the weight matrix -- a
# good pedagogical moment to point at in the README).
#
# Ordering rationale: each token gets a distinct "primary" feature in a
# dedicated dimension, plus a small amount of overlap with its neighbors so
# that the off-diagonal attention weights are non-zero.
EMBEDDINGS = {
    "the": np.array([3.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0]),
    "cat": np.array([0.0, 3.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0]),
    "sat": np.array([0.0, 1.0, 3.0, 1.0, 0.0, 0.0, 0.0, 0.0]),
    "on":  np.array([0.0, 0.0, 1.0, 3.0, 0.0, 0.0, 0.0, 1.0]),
    "mat": np.array([0.0, 0.0, 0.0, 1.0, 0.0, 3.0, 0.0, 1.0]),
}

D_MODEL = 8


def build_embeddings(tokens):
    """Stack the per-token embeddings into a `(seq_len, d_model)` matrix."""
    return np.stack([EMBEDDINGS[t] for t in tokens], axis=0)


# ---------------------------------------------------------------------------
# Pretty-printers
# ---------------------------------------------------------------------------

def print_numeric_heatmap(weights: np.ndarray, tokens, title: str) -> None:
    """Print a table of attention weights with token row/column labels.

    Weights are formatted to two decimal places. The output looks like

             the   cat   sat   on    the   mat
        the [0.31 0.12 0.09 0.05 0.31 0.12]
        cat [0.10 0.45 0.18 0.08 0.10 0.09]
        ...
    """
    print(title)
    print()
    n = len(tokens)
    label_width = max(4, max(len(t) for t in tokens))
    col_width = 6

    # Column header.
    header = " " * (label_width + 3)
    for t in tokens:
        header += f"{t:>{col_width}}"
    print(header)

    # Rows.
    for i in range(n):
        row = f"{tokens[i]:<{label_width}}  ["
        for j in range(n):
            row += f"{weights[i, j]:>{col_width}.2f}"
        row += " ]"
        print(row)
    print()


def print_block_heatmap(weights: np.ndarray, tokens, title: str) -> None:
    """Print a Unicode-block-character heatmap.

    Each cell is bucketed into one of { ' ', '.', ':', 'o', '#' } style
    blocks depending on its magnitude. We use the block characters
    ``[' ', '.', '░', '▒', '▓', '█']`` for a five-level shading.
    """
    print(title)
    print()
    # Buckets: [0, 0.05, 0.15, 0.30, 0.55, 1.0]
    levels = [0.0, 0.05, 0.15, 0.30, 0.55, 1.0]
    chars = [" ", ".", "\u2591", "\u2592", "\u2593", "\u2588"]  # ' ', '.', ░, ▒, ▓, █

    def shade(v: float) -> str:
        for i in range(len(levels) - 1, -1, -1):
            if v >= levels[i]:
                return chars[i] * 3
        return chars[0] * 3

    n = len(tokens)
    label_width = max(4, max(len(t) for t in tokens))

    header = " " * (label_width + 3)
    for t in tokens:
        header += f"{t:>5}"
    print(header)

    for i in range(n):
        row = f"{tokens[i]:<{label_width}}  ["
        for j in range(n):
            row += f"  {shade(weights[i, j])}"
        row += " ]"
        print(row)
    print()


# ---------------------------------------------------------------------------
# Demo sections
# ---------------------------------------------------------------------------

def demo_basic_self_attention():
    print("=" * 70)
    print("1. Basic self-attention (Q = K = V = embeddings)")
    print("=" * 70)
    print()
    print(f"Tokens: {TOKENS}")
    print(f"d_model = {D_MODEL}, seq_len = {len(TOKENS)}")
    print()

    X = build_embeddings(TOKENS)
    out, weights = scaled_dot_product_attention(X, X, X)

    print_numeric_heatmap(
        weights, TOKENS,
        title="Attention weights (softmax-normalized, Q=K=V=embedding):",
    )
    print_block_heatmap(
        weights, TOKENS,
        title="Same matrix as a Unicode shaded heatmap:",
    )

    # Sanity: the two `the` rows (positions 0 and 4) must be identical,
    # because they have identical embeddings. Same for the two `the` columns.
    if np.allclose(weights[0], weights[4]):
        print("[observed] rows for the two 'the' tokens are identical -- "
              "same embedding -> same attention distribution.")
    if np.allclose(weights[:, 0], weights[:, 4]):
        print("[observed] columns for the two 'the' tokens are identical too.")
    print()

    # Row sums should be ~1.
    rowsums = weights.sum(axis=-1)
    print(f"row sums (should all be ~1.0): {np.array2string(rowsums, precision=4)}")
    print()


def demo_causal_masked_self_attention():
    print("=" * 70)
    print("2. Causal-masked self-attention (GPT-style)")
    print("=" * 70)
    print()
    print("The causal mask blocks each position from attending to future")
    print("positions. Visually: the upper-right triangle should be all zero,")
    print("which is how autoregressive language models enforce that token i")
    print("only predicts token i+1 from tokens 0..i.")
    print()

    X = build_embeddings(TOKENS)
    mask = causal_mask(len(TOKENS))
    out, weights = scaled_dot_product_attention(X, X, X, mask=mask)

    print_numeric_heatmap(
        weights, TOKENS,
        title="Causal-masked attention weights:",
    )
    print_block_heatmap(
        weights, TOKENS,
        title="Same matrix as a Unicode shaded heatmap (note the triangle):",
    )

    # Verify the upper triangle really is zero.
    upper = np.triu(weights, k=1)
    max_upper = np.max(np.abs(upper))
    print(f"max |weight[i,j]| for j>i: {max_upper:.2e}  (must be ~0)")
    rowsums = weights.sum(axis=-1)
    print(f"row sums (still ~1.0): {np.array2string(rowsums, precision=4)}")
    print()


def demo_multi_head_attention():
    print("=" * 70)
    print("3. Multi-head attention (2 heads, random init)")
    print("=" * 70)
    print()
    print("Multi-head attention projects Q/K/V through `num_heads` different")
    print("learned linear maps, runs attention per head, and concatenates.")
    print("With *random* (unlearned) projections the two heads won't have")
    print("meaningfully different specializations -- but the *mechanism* is")
    print("visible: each head produces its own attention weight matrix.")
    print("In a trained model, the heads learn to attend to different")
    print("relationships (see Vaswani et al. 2017, Figure 3 et seq.).")
    print()

    X = build_embeddings(TOKENS)
    mha = MultiHeadAttention(d_model=D_MODEL, num_heads=2, seed=42)
    out, per_head_weights = mha(X)
    print(f"Output shape: {out.shape} (expected ({len(TOKENS)}, {D_MODEL}))")
    print(f"Number of heads: {len(per_head_weights)}")
    print()

    for h, w in enumerate(per_head_weights):
        print_numeric_heatmap(
            w, TOKENS,
            title=f"Head {h} attention weights:",
        )


def main():
    print()
    print("self-attention demo -- scaled dot-product + multi-head, from NumPy")
    print()
    demo_basic_self_attention()
    demo_causal_masked_self_attention()
    demo_multi_head_attention()


if __name__ == "__main__":
    main()
