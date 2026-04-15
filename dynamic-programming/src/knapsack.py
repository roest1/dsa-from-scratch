"""0/1 Knapsack.

You have `n` items, item `i` has integer weight `w[i]` and value `v[i]`,
and a knapsack of integer capacity `W`. Choose a subset of items whose
total weight is at most `W` that maximizes the total value. Each item
is either taken or left -- "0/1", as opposed to the fractional or
bounded-quantity variants.

Where it shows up
-----------------

* Resource allocation -- discrete capital budgeting, ad bidding with a
  daily budget.
* Cryptography -- the knapsack decision problem is NP-complete; the
  Merkle-Hellman cryptosystem (now broken) was built on the conjectured
  hardness of a subset-sum variant.
* Competitive programming -- one of the handful of genuinely canonical
  DPs, along with LCS and edit distance.

Recurrence
----------

Let `dp[i][c]` = maximum value achievable using any subset of the first
`i` items and a capacity of `c`. Then:

    dp[0][c] = 0                                       (no items)
    dp[i][c] = dp[i-1][c]                              if w[i-1] > c
    dp[i][c] = max(dp[i-1][c],                          (skip item i)
                   dp[i-1][c - w[i-1]] + v[i-1])        (take item i)
              otherwise

The answer is `dp[n][W]`.

Complexity derivation
---------------------

The table has `(n+1) * (W+1)` cells, each filled in O(1). So time and
space are both Theta(n*W).

This looks "polynomial", and for practical instances it *is* fast. But
it is **not polynomial in the input size**: the capacity `W` is a
*number*, which takes O(log W) bits to write down. The algorithm's
running time is therefore O(n * 2^(log W)), i.e. exponential in the
bit-length of `W`. This property -- polynomial in the numeric value of
an input, exponential in its bit-length -- is called
**pseudo-polynomial**, and it is why 0/1 knapsack stays NP-hard even
though this tidy DP exists. The standard reference is CLRS Section 35.5
("The subset-sum problem").

The space-optimized variant uses one row of size W+1, giving O(W) space
and the same O(n*W) time; we can do this because `dp[i][*]` depends only
on `dp[i-1][*]`. The catch is that once we collapse the rows we lose
the ability to reconstruct which items were chosen (the backpointer
trail is gone), so we also keep the 2D version around.

Naive recursion is exponential in `n` (2^n leaves in the decision tree).
"""

from __future__ import annotations

from typing import Dict, List, Sequence, Tuple


def knapsack_naive(weights: Sequence[int], values: Sequence[int], capacity: int) -> int:
    """Naive recursive 0/1 knapsack. O(2^n) time.

    Exists for the benchmark and tests; do not call with n > ~25.
    """
    if capacity < 0:
        raise ValueError("capacity must be non-negative")
    return _knapsack_naive(weights, values, len(weights), capacity)


def _knapsack_naive(
    weights: Sequence[int], values: Sequence[int], i: int, c: int
) -> int:
    if i == 0 or c == 0:
        return 0
    w = weights[i - 1]
    if w > c:
        return _knapsack_naive(weights, values, i - 1, c)
    skip = _knapsack_naive(weights, values, i - 1, c)
    take = _knapsack_naive(weights, values, i - 1, c - w) + values[i - 1]
    return skip if skip >= take else take


def knapsack_memo(weights: Sequence[int], values: Sequence[int], capacity: int) -> int:
    """Top-down memoization. O(n*W) time and O(n*W) space in the worst case.

    Some `(i, c)` pairs may never be visited, so in practice the cache
    can be strictly smaller than the full `n*W` table. That's one of
    the genuine pedagogical advantages of memoization over tabulation.
    """
    if capacity < 0:
        raise ValueError("capacity must be non-negative")
    cache: Dict[Tuple[int, int], int] = {}

    def rec(i: int, c: int) -> int:
        if i == 0 or c == 0:
            return 0
        key = (i, c)
        if key in cache:
            return cache[key]
        w = weights[i - 1]
        if w > c:
            v = rec(i - 1, c)
        else:
            skip = rec(i - 1, c)
            take = rec(i - 1, c - w) + values[i - 1]
            v = skip if skip >= take else take
        cache[key] = v
        return v

    return rec(len(weights), capacity)


def knapsack_tab(
    weights: Sequence[int], values: Sequence[int], capacity: int
) -> int:
    """Bottom-up tabulation, length only. O(n*W) time, O(n*W) space."""
    if capacity < 0:
        raise ValueError("capacity must be non-negative")
    n = len(weights)
    dp = [[0] * (capacity + 1) for _ in range(n + 1)]
    for i in range(1, n + 1):
        w = weights[i - 1]
        v = values[i - 1]
        prev = dp[i - 1]
        row = dp[i]
        for c in range(capacity + 1):
            if w > c:
                row[c] = prev[c]
            else:
                skip = prev[c]
                take = prev[c - w] + v
                row[c] = skip if skip >= take else take
    return dp[n][capacity]


def knapsack_rolling(
    weights: Sequence[int], values: Sequence[int], capacity: int
) -> int:
    """Space-optimized tabulation: O(n*W) time, O(W) space.

    One row, iterating `c` from `capacity` down to `w`. The reverse
    iteration is the classic 0/1-knapsack trick: it guarantees that
    when we read `dp[c - w]` we read the value from the *previous*
    iteration of the outer loop (i.e. `dp[i-1][c - w]`), not from the
    current one (which would correspond to the *unbounded* knapsack,
    a different problem).
    """
    if capacity < 0:
        raise ValueError("capacity must be non-negative")
    n = len(weights)
    dp = [0] * (capacity + 1)
    for i in range(n):
        w = weights[i]
        v = values[i]
        for c in range(capacity, w - 1, -1):
            take = dp[c - w] + v
            if take > dp[c]:
                dp[c] = take
    return dp[capacity]


def knapsack_reconstruct(
    weights: Sequence[int], values: Sequence[int], capacity: int
) -> Tuple[int, List[int]]:
    """Return `(best_value, list_of_chosen_item_indices_in_ascending_order)`.

    Builds the full 2D table so we can walk backwards from `dp[n][W]`
    recovering which items were taken. Ties are broken toward *skipping*
    the item, which gives a canonical (but still optimal) answer.
    """
    if capacity < 0:
        raise ValueError("capacity must be non-negative")
    n = len(weights)
    dp = [[0] * (capacity + 1) for _ in range(n + 1)]
    for i in range(1, n + 1):
        w = weights[i - 1]
        v = values[i - 1]
        for c in range(capacity + 1):
            if w > c:
                dp[i][c] = dp[i - 1][c]
            else:
                skip = dp[i - 1][c]
                take = dp[i - 1][c - w] + v
                dp[i][c] = skip if skip >= take else take

    # Walk the table back: at (i, c), item i-1 was *taken* iff
    # dp[i][c] != dp[i-1][c]. Ties go to "skipped", which is why the
    # condition above uses `skip if skip >= take` for the forward pass.
    chosen: List[int] = []
    c = capacity
    for i in range(n, 0, -1):
        if dp[i][c] != dp[i - 1][c]:
            chosen.append(i - 1)
            c -= weights[i - 1]
    chosen.reverse()
    return dp[n][capacity], chosen
