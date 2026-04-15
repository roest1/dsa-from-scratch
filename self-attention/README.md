# Self-Attention

Self-attention is the mechanism at the core of the **Transformer** architecture — the model introduced in Vaswani et al. (2017), *Attention Is All You Need*, that replaced recurrent networks as the standard for sequence modeling and became the foundation of every modern large language model: GPT, Claude, Llama, Gemini, DeepSeek, Qwen, and more. Before Transformers, sequence models like LSTMs processed one token at a time, carrying information through a fixed-size hidden state that had to be updated sequentially. Attention broke that serialization: every output position can look directly at every input position, in parallel, with weights that depend on learned similarity. The paper is short (15 pages), and the central idea is less than a page of math. This chapter implements that idea from scratch in NumPy.

This entry is a little different from the others in this repository. `hash-table/`, `heap/`, `trie/`, `sorting/`, and `dynamic-programming/` are about **data structures** and about the asymptotic cost of their operations. Self-attention is about a **mathematical operation** — a specific matrix expression. The tie back to the rest of the repo is the same kind of "measured, not claimed" discipline: derive the formula, implement it cleanly, test numerically, and show the weights on a concrete example so the reader can see the thing actually do what the formula says.

The implementation is in [`src/attention.py`](src/attention.py). It depends on one external library: `numpy`. No PyTorch, TensorFlow, JAX, or any deep-learning framework appears anywhere in this entry. The pedagogical point of a from-scratch chapter is to show where every matrix comes from; in PyTorch, `nn.MultiheadAttention` hides all of it behind a single call.

## The formula

Scaled dot-product attention is one line:

```
Attention(Q, K, V) = softmax(Q K^T / sqrt(d_k)) V
```

Given:

- **Queries** `Q` of shape `(seq_len, d_k)` — one row per output position.
- **Keys** `K` of shape `(seq_len, d_k)` — one row per input position.
- **Values** `V` of shape `(seq_len, d_v)` — one row per input position.

The output is another `(seq_len, d_v)` matrix, where each row is a **softmax-weighted sum** of the rows of `V`. The weights come from scaled dot products between the row of `Q` at that output position and every row of `K`. In self-attention, `Q`, `K`, `V` are all linear projections of the same input `X`, so every position attends to every other position including itself.

Let's walk through each piece, because every one of them is load-bearing.

### `Q K^T` — the score matrix

This is a `(seq_len, seq_len)` matrix where entry `(i, j)` is the dot product of query `i` and key `j`. Dot product is a similarity measure — up to normalization it's cosine similarity — so `(Q K^T)[i, j]` is "how relevant is position `j` to the query at position `i`". In self-attention, position `i`'s query asks "what should I pay attention to?", and the keys at every position answer.

### `/ sqrt(d_k)` — the scaling factor

This is the most explained-away-with-a-hand-wave piece of the formula. It's not a typo, and it's not cosmetic. Here's the derivation.

Assume the entries of `Q` and `K` are independent with mean 0 and variance 1. Then each entry of `Q K^T` is a sum of `d_k` independent products `Q[i, k] * K[j, k]`, each of which has mean 0 and variance 1. The variance of a sum of `d_k` independent unit-variance quantities is `d_k`, so:

```
Var( (Q K^T)[i, j] ) = d_k
Std( (Q K^T)[i, j] ) = sqrt(d_k)
```

The scores before softmax have standard deviation `sqrt(d_k)`. With `d_k = 64` (standard Transformer setting) that's ±8 standard deviations *routinely*. Without scaling, the softmax input would have a gigantic max and tiny tails, which drives softmax to saturation: one entry goes to ≈1, the rest to ≈0, and the gradient of softmax — which is `softmax * (1 - softmax)` — goes to zero almost everywhere. Training stalls.

Dividing the scores by `sqrt(d_k)` renormalizes them to unit variance:

```
Var( (Q K^T)[i, j] / sqrt(d_k) ) = d_k / d_k = 1
```

Now softmax operates on values with standard deviation 1, stays in the "soft" regime, and has usable gradients everywhere. Vaswani et al. tested this explicitly (section 3.2.1 of the paper) and showed it mattered.

### `softmax(...)` — convert scores to a probability distribution

Along the last axis, softmax is:

```
softmax(x)_i = exp(x_i) / sum_j exp(x_j)
```

This has three properties we want and that other normalizations don't simultaneously have:

1. **Non-negative** — every weight is ≥ 0, so we never add the value vectors with negative coefficients that would create cancellation we don't want.
2. **Sum to 1** — every output row is a *convex combination* of the value rows, which gives a bunch of nice geometric properties (the output lies in the convex hull of the values, the output is bounded in terms of the values, etc.).
3. **Smooth and differentiable** — softmax has a clean gradient `softmax * (1 - softmax)` on the diagonal and `-softmax_i * softmax_j` off the diagonal, which backprop can go through without trouble.

Alternatives exist — *linear attention* uses a kernel trick to avoid the `O(seq_len²)` cost, *sparse attention* zeros out most entries, and various recent papers propose non-softmax normalizations — but softmax remains the default because it's simple, differentiable, and works.

This implementation uses the **max-subtraction trick** for numerical stability:

```python
def softmax(x, axis=-1):
    x_max = np.max(x, axis=axis, keepdims=True)
    e = np.exp(x - x_max)
    return e / np.sum(e, axis=axis, keepdims=True)
```

The trick is that `softmax(x) == softmax(x + c)` for any constant `c`, because `exp(x + c) / sum(exp(x + c))` = `exp(c) * exp(x) / (exp(c) * sum(exp(x)))` = `exp(x) / sum(exp(x))`. Subtracting the max ensures the largest value we exponentiate is 0, so `exp` never overflows. Test `test_softmax_invariant_to_additive_constant` verifies this by adding `1e6` to the input and checking the output is identical — a naive softmax would produce `inf/inf = nan` on that input.

### Multiplying by `V`

The softmaxed weight matrix is `(seq_len, seq_len)`, each row a probability distribution. Multiplying by `V` takes each output row and computes a weighted sum of the value rows according to its weights. Output position `i` is *"a convex combination of all the value vectors, with the largest weight on the position whose key was most similar to query `i`"*. That's the whole operation.

A clean way to think about it: **attention is content-based addressable memory**. The keys are addresses, the values are contents, and the query is a soft lookup that retrieves a weighted mixture of the contents whose addresses most resembled it.

## Causal masking

In a language model — GPT and its descendants — each token is supposed to be predicted from the tokens *before* it, not the ones after it. If we run plain self-attention on a full sentence, position 3 sees position 4 and the model cheats at training time. The fix is the **causal mask**: add a `(seq_len, seq_len)` mask to the scores before softmax such that future positions are blocked.

```
causal_mask(i, j) = -inf  if j > i
                    0     otherwise
```

Added to the scores, softmax sends the `-inf` positions to zero and renormalizes the rest. The resulting attention weight matrix is **lower-triangular**: position `i` only attends to positions `0..i`. Test `test_causal_mask_zeros_future_positions` verifies this numerically; the demo below shows the triangular pattern visually.

In this implementation we support two conventions for the mask:

- **Boolean**, where `True` means "allowed". This is the convention the `MultiHeadAttention.__call__` path uses internally.
- **Additive float**, where `0` means "allowed" and `-inf` (or any very large negative number) means "blocked". This matches what the Vaswani paper's pseudocode does and what most framework code uses.

Both produce the same weights, as test `test_additive_minus_inf_mask_matches_boolean` confirms. The `scaled_dot_product_attention` function detects which one you passed and handles both.

Causal masks aren't the only kind. **Padding masks** block the padding tokens inside a batched, variable-length sequence. **Sliding-window masks** (Longformer, Mistral) block everything outside a local window. Any `(seq_len, seq_len)` additive bias you add to the scores is a valid mask, and this is the mechanism through which half the architectural variants in modern LLM research happen.

## Multi-head attention

Single-head attention has a problem: each output position gets one softmax-weighted combination of values, which compresses all the different kinds of relationships a position might care about into one distribution. Position `i` might want to attend to:

- The previous word (syntactic context)
- The subject of the sentence (long-range reference)
- Tokens that are part of the same named entity
- Tokens that rhyme, if this is poetry

...but it only has one softmax to spend. Multi-head attention runs `h` parallel attention operations on different learned projections of `Q`, `K`, `V`, each with smaller dimension `d_k = d_model / h`:

```
head_i = Attention(X W^Q_i, X W^K_i, X W^V_i)
MultiHead(X) = Concat(head_1, ..., head_h) W^O
```

So the input `X` of shape `(seq_len, d_model)` is first projected by `h` different `W^Q` matrices, giving `h` different query matrices of shape `(seq_len, d_k)`. Same for `K` and `V`. Each head runs its own `scaled_dot_product_attention`, producing an output of shape `(seq_len, d_v)` and its own attention weight matrix. The per-head outputs are concatenated back to `(seq_len, d_model)` and passed through a final linear projection `W^O`.

With `d_model = 512` and `h = 8` (the Transformer paper settings), each head sees 64-dimensional queries/keys/values, and the total parameter count is roughly the same as a single-headed attention with `d_model = 512`, because `h * (d_k * d_model)` = `d_model * d_model`. But the capacity is richer: each head has its own subspace to specialize in.

In a *trained* model the heads visibly specialize. Figure 3 of the Vaswani paper shows one head attending to long-distance dependencies and another attending to anaphoric references. With *random* initialization — what this chapter does, since we're showing the mechanics and not training anything — the heads produce different attention patterns because their random projection matrices differ, but the specializations aren't meaningful. The demo below shows this: head 0 and head 1 produce clearly different weight matrices, but neither is interpretable. That's a known limitation of a forward-pass-only demo; for the "interpretable specialized heads" story, see Vaswani et al. Figures 3–5.

In the implementation, the trick to make the per-head attention efficient is to compute all projections with a single `(d_model, d_model)` matrix, reshape to `(seq_len, num_heads, d_k)`, swap axes to `(num_heads, seq_len, d_k)`, and let NumPy's matmul broadcasting handle `num_heads` as "just another batch dimension". That's the whole reason `scaled_dot_product_attention` is written with leading-batch-dimension support: it makes multi-head a free reshape instead of a Python loop.

## Complexity: the quadratic bottleneck

Scaled dot-product attention has two expensive matmuls:

1. `Q K^T` — shape `(seq_len, d_k) @ (d_k, seq_len)` → cost `O(seq_len² * d_k)`
2. `softmax(...) V` — shape `(seq_len, seq_len) @ (seq_len, d_v)` → cost `O(seq_len² * d_v)`

Both are `O(seq_len² * d_model)` (substituting `d_k ≈ d_v ≈ d_model / h`), so total:

- **Time: `O(seq_len² · d_model)`**
- **Space: `O(seq_len²)`** for the attention weight matrix itself

This is **the quadratic bottleneck** that defines everything about modern LLM systems engineering. Doubling the context window quadruples the attention compute and memory. At `seq_len = 32k`, the `(seq_len, seq_len)` score matrix alone is 1 billion entries — 4 GB in float32. This is why modern LLMs can't just "use a longer context" without hitting walls.

The counter-measures are an active research area:

- **FlashAttention** (Dao et al. 2022) keeps the `O(seq_len²)` time but shaves the memory to `O(seq_len)` by fusing softmax into the matmul and never materializing the full attention matrix. It's now the default in every major framework and is the reason GPT-4 can handle 128k contexts.
- **Sparse attention** (Sparse Transformer, Longformer) only computes attention weights for a fixed fraction of the `(i, j)` pairs, trading expressivity for `O(seq_len * sqrt(seq_len))` or `O(seq_len)` cost.
- **Sliding-window attention** (Mistral, Llama variants) restricts each position to attend only to the last `w` positions, giving `O(seq_len * w)` cost.
- **Linear attention** uses kernel tricks to avoid computing `Q K^T` entirely, at some loss of expressivity.
- **State-space models** (Mamba, RWKV) replace attention with a different recurrent formulation that is `O(seq_len)` and avoids the bottleneck.

None of these escape the information-theoretic fact that full attention is expressive precisely *because* it pays the quadratic cost. The trade is real and every architecture picks a point on it.

This is exactly the same flavor of "central cost that drives system design" that the [`sorting/` chapter](../sorting/) tells with the `O(n log n)` lower bound: a theoretical limit you can't engineer around, only manage.

## The demo: it actually attends

Run `make bench` and the demo constructs a toy sequence with a hand-crafted 8-dimensional embedding, runs scaled dot-product attention with `Q = K = V = embedding`, and prints the resulting attention matrix. The tokens are

```
["the", "cat", "sat", "on", "the", "mat"]
```

and the two occurrences of "the" are given **identical** embeddings. So are their attention rows, as we'll see.

### Unmasked self-attention

```
Attention weights (softmax-normalized, Q=K=V=embedding):

          the   cat   sat    on   the   mat
the   [  0.47  0.01  0.01  0.01  0.47  0.01 ]
cat   [  0.02  0.73  0.18  0.03  0.02  0.02 ]
sat   [  0.01  0.12  0.71  0.12  0.01  0.02 ]
on    [  0.02  0.02  0.13  0.75  0.02  0.06 ]
the   [  0.47  0.01  0.01  0.01  0.47  0.01 ]
mat   [  0.02  0.02  0.02  0.07  0.02  0.85 ]

Same matrix as a Unicode shaded heatmap:

         the  cat  sat   on  the  mat
the   [  ▒▒▒                 ▒▒▒      ]
cat   [       ▓▓▓  ░░░                ]
sat   [       ...  ▓▓▓  ...           ]
on    [            ...  ▓▓▓       ... ]
the   [  ▒▒▒                 ▒▒▒      ]
mat   [                 ...       ▓▓▓ ]
```

A few things are visible at a glance.

**1. Every row sums to 1.** That's the softmax doing its job. The last line of the demo confirms it numerically (`row sums: [1. 1. 1. 1. 1. 1.]`).

**2. The diagonal dominates.** In self-attention, a position's query is most similar to its own key (it *is* the same vector before the Q/K projections), so every position attends most strongly to itself. Row `"cat"` is 0.73 on the diagonal; row `"mat"` is 0.85. This is the strongest pattern in the plain-embedding case.

**3. Rows 0 and 4 are identical.** Both are `"the"` with the same embedding, so their query vectors are identical, so their softmax rows are identical. Row 0: `[0.47, 0.01, 0.01, 0.01, 0.47, 0.01]`. Row 4: `[0.47, 0.01, 0.01, 0.01, 0.47, 0.01]`. Bit for bit. The attention weight for the two `"the"` positions splits equally between them — **0.47 each** — because their keys are identical, so the softmax can't prefer one over the other. This is the reason the demo picks a sentence with a repeated word: it's the cleanest possible demonstration that self-attention is a function of the *embeddings*, not the positions, and therefore needs positional encoding if you want the model to tell positions apart. That's the subject of section 3.5 of the Vaswani paper, and it's why you'll see "positional embeddings" everywhere in Transformer code.

**4. Neighbors attend to neighbors.** The embeddings were hand-crafted so each token has a small feature overlap with its neighbors (`cat` and `sat` share a +1 in dimension 2; `sat` and `on` share a +1 in dimension 3). You can see the off-diagonal bleed in the `cat`/`sat`/`on` rows: each of them gives ~0.12–0.18 to its physically adjacent tokens. No such structure was ever told to the model — it's an emergent consequence of dot-product similarity on the embeddings.

### Causal-masked self-attention

Same sequence, same embeddings, but with a causal mask added before softmax:

```
Causal-masked attention weights:

          the   cat   sat    on   the   mat
the   [  1.00  0.00  0.00  0.00  0.00  0.00 ]
cat   [  0.03  0.97  0.00  0.00  0.00  0.00 ]
sat   [  0.02  0.14  0.84  0.00  0.00  0.00 ]
on    [  0.02  0.02  0.14  0.82  0.00  0.00 ]
the   [  0.48  0.01  0.01  0.01  0.48  0.00 ]
mat   [  0.02  0.02  0.02  0.07  0.02  0.85 ]

         the  cat  sat   on  the  mat
the   [  ███                          ]
cat   [       ▓▓▓                     ]
sat   [       ...  ▓▓▓                ]
on    [            ...  ▓▓▓           ]
the   [  ▒▒▒                 ▒▒▒      ]
mat   [                 ...       ▓▓▓ ]
```

The upper triangle is **all zero**. Position 0 (`the`) can only attend to itself, so its weight row is the one-hot `[1, 0, 0, 0, 0, 0]`. Position 1 (`cat`) can attend to positions 0–1, and almost all its mass goes to itself (0.97) with a little bit to the previous `the` (0.03). Position 4 (the second `the`) can now see position 0 (the first `the`) and position 4 (itself), and since they have identical keys the softmax splits 0.48/0.48 between them. The last row is unaffected — position 5 can see everything that came before, which is the whole sentence — so `mat` looks identical to the unmasked version.

This is exactly what GPT-style language models are doing on every forward pass. Given a sentence, the causal mask turns each position into "predict the next token given only the earlier ones", and the entire model — billions of parameters, thousands of layers — is trained by asking the loss to match the true next token at every position simultaneously.

The demo asserts `max |weight[i,j]| for j>i = 0.00e+00`, not just "small". That's because the mask drives the blocked scores to `-1e30` before softmax, so after softmax they are literally zero. (If we used `-inf` and a row happened to be all-blocked, softmax would produce `nan`; `-1e30` avoids that edge case.)

### Multi-head

With two heads and random initialization, the demo produces two clearly different attention patterns (see `make bench` for the full output). Head 0's rows are relatively flat — attention spread across several positions — while head 1 has a few sharp peaks. Both are artifacts of the random projections, not learned specializations.

In a *trained* model — which this chapter explicitly is not — each head's projections are optimized so that different heads attend to different relationships. The standard reference for "what do attention heads actually learn" is Figure 3–5 of Vaswani et al. and the follow-up analysis papers like Clark et al. (2019), *What Does BERT Look At?*.

## Tests

Run `make test`. The test suite covers **23 tests** across several classes:

- **`TestSoftmax`** — sums to 1, non-negative, invariant to additive constants (the `1e6` shift test, which is the direct check on the max-subtraction trick), and axis argument correctness.
- **`TestScaledDotProductShape`** — output shape for single sequences, batched inputs, and the cross-attention case where `seq_len_q != seq_len_k`.
- **`TestScaledDotProductWeights`** — rows sum to 1; weights in `[0, 1]`; uniform attention on identical queries and keys (the `1/seq_len` theorem); dominant dot products produce near-one-hot attention; output is in the convex hull of the value rows (a geometric consequence of softmax+multiply).
- **`TestCausalMask`** — the mask shape is lower-triangular; the upper triangle of the weight matrix is literally zero after applying the mask; and the first row is a one-hot at column 0 (position 0 can only attend to itself).
- **`TestMultiHeadAttention`** — shape preservation on single and batched inputs; `d_model % num_heads != 0` raises; different seeds give different outputs; the same seed is reproducible; causal masking also works through the multi-head path.
- **`TestAdditiveMask`** — the boolean and additive-`-inf` conventions produce the same weights.
- **`TestSelfAttentionOnIdenticalTokens`** — a sequence of identical tokens gets uniform attention.

The tests are numerical rather than structural: they check that the weight matrix has the right probabilistic properties and the right shape invariants, and they check a handful of closed-form analytical cases where we know what the correct output should be. If you break the `sqrt(d_k)` scaling, `test_dominant_query_concentrates_attention` should still pass (the scaling is a gradient issue, not an identity issue), but `test_output_is_convex_combination_of_values` and `test_rows_sum_to_one` catch almost every other class of implementation bug. The softmax test, in particular, is the one that catches "forgot the max subtraction" — the single most common mistake in from-scratch softmax code.

## Why this isn't "just the API"

If you've used `torch.nn.MultiheadAttention` or `jax.vmap`-ed a softmax, you've used this operation. But the API hides every decision the Vaswani paper made. A student who knows only the API usually can't answer:

- Why is there a `sqrt(d_k)` and what happens without it? (Softmax saturates; training stalls.)
- Why is the causal mask additive-`-inf` rather than multiplicative-`0`? (Multiplying by zero after softmax doesn't renormalize; you need the zero to be *in* the softmax denominator.)
- Why multiple heads instead of one big head? (Subspace specialization with roughly the same parameter count.)
- Why does training a long-context model cost quadratically more? (It's the `(seq_len, seq_len)` score matrix.)
- Why is FlashAttention a big deal? (It keeps the quadratic time cost but removes the quadratic memory cost by fusing softmax with the matmul, so you can fit a larger `seq_len` on one GPU.)

This chapter's job is to make all five of those answers visible in the code. Once you've written `scaled_dot_product_attention` in five lines of NumPy, none of them are mysterious anymore.

## Connection to the rest of the repo

The attention weight matrix is a **softmax over similarities** — in spirit, it's doing the same thing as a priority queue's "smallest first", but smoothly: instead of picking the single best key, it picks a *distribution* over keys, biased toward the best ones. The softmax construction shows up in a surprising number of places — it is how logistic regression normalizes over classes, how Boltzmann machines sample from energy functions, how reinforcement learning converts Q-values into policies, and (as of ~2017) how Transformers route information between tokens.

The `O(seq_len²)` cost is the same flavor of theoretical limit that the [`sorting/` chapter](../sorting/) discusses with its `O(n log n)` lower bound, or that the [`heap/` chapter](../heap/) makes explicit in its complexity table: a central cost you cannot engineer around, only manage. Most of the last five years of LLM systems research (FlashAttention, sparse attention, sliding-window, state-space models) exists specifically to manage this one quadratic. Understanding where the `O(seq_len²)` comes from — it's *just* the `Q K^T` matmul — is the prerequisite for understanding any of it.

## References

- **Vaswani, A. et al.** (2017). *Attention Is All You Need*. NeurIPS 2017. arXiv:1706.03762. — The foundational paper. 15 pages, dense, and entirely worth reading in the original.
- **Bahdanau, D.; Cho, K.; Bengio, Y.** (2014). *Neural Machine Translation by Jointly Learning to Align and Translate*. ICLR 2015. arXiv:1409.0473. — The pre-Transformer attention paper. Used attention inside an RNN for translation alignment; Vaswani built on this and dropped the RNN.
- **Alammar, J.** *The Illustrated Transformer*. [jalammar.github.io/illustrated-transformer/](https://jalammar.github.io/illustrated-transformer/). — The best visual exposition of Transformer attention on the internet. If this chapter's ASCII heatmaps make sense, Alammar's rendered-in-color version makes even more sense.
- **Weng, L.** (2018). *Attention? Attention!*. [lilianweng.github.io](https://lilianweng.github.io/posts/2018-06-24-attention/). — A thorough written exposition of all the attention variants up to 2018. Good complement to the Vaswani paper.
- **Dao, T.; Fu, D.; Ermon, S.; Rudra, A.; Ré, C.** (2022). *FlashAttention: Fast and Memory-Efficient Exact Attention with IO-Awareness*. NeurIPS 2022. arXiv:2205.14135. — The paper that made `O(seq_len²)` memory stop being a wall. Also a beautiful piece of systems engineering: the speedup comes entirely from reordering memory accesses, not from changing the math.
- **Phuong, M.; Hutter, M.** (2022). *Formal Algorithms for Transformers*. arXiv:2207.09238. — A careful pseudocode specification of every variant of attention in the literature. Useful as a reference when you want to double-check exactly what the "standard" forward pass is.
- **Clark, K.; Khandelwal, U.; Levy, O.; Manning, C. D.** (2019). *What Does BERT Look At? An Analysis of BERT's Attention*. BlackboxNLP 2019. arXiv:1906.04341. — The paper that empirically characterized what trained attention heads specialize in.

## Build

```
make           # run tests (default target)
make test      # run unit tests
make bench     # run the demo (prints the ASCII heatmaps)
make clean
```

All from within this directory. Requires **Python 3.8+** and **NumPy**. The Makefile sanity-checks for NumPy at the top of `make test` and `make bench` and prints a clear install message if it's missing. Install with `pip install numpy` or `python3 -m pip install --user numpy`.
