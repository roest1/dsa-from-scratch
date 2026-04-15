"""Edit distance (Levenshtein).

Given strings `a` and `b`, compute the minimum number of single-character
operations needed to turn `a` into `b`. The allowed operations are:

    insert  -- insert a character into `a`
    delete  -- delete a character from `a`
    substitute -- replace one character of `a` with another
    match   -- free, used when the two current characters already agree

Vladimir Levenshtein introduced it in 1965. It is the classical metric
for "how different are these two strings", and it is genuinely a metric
in the mathematical sense (non-negative, symmetric, zero iff equal,
triangle inequality).

Where it shows up
-----------------

* Spell checkers -- "did you mean 'receive'?" is a nearest-neighbor
  query under Levenshtein distance over a dictionary.
* Fuzzy file/text search -- ripgrep, fzf, most modern IDEs rank matches
  by an edit-distance-like score.
* Bioinformatics -- the classical sequence-alignment algorithms
  (Needleman-Wunsch, Smith-Waterman) generalize edit distance to
  arbitrary substitution and gap cost matrices.
* Diffs -- a minimal edit script between two files is a reconstruction
  from the edit-distance DP table (closely related to the LCS diff).

Recurrence
----------

Let `dp[i][j]` = edit distance between `a[:i]` and `b[:j]`. Then:

    dp[0][j] = j       (turn empty into b[:j] by j inserts)
    dp[i][0] = i       (turn a[:i] into empty by i deletes)
    dp[i][j] = dp[i-1][j-1]                     if a[i-1] == b[j-1]
    dp[i][j] = 1 + min( dp[i-1][j],             (delete a[i-1])
                        dp[i][j-1],             (insert b[j-1])
                        dp[i-1][j-1] )          (substitute)
              otherwise

The answer is `dp[n][m]`.

Complexity: Theta(n*m) time, Theta(n*m) space for the full table or
Theta(min(n,m)) space for length-only. Naive recursion is exponential
(three branches per call, Theta(3^(n+m)) worst case).
"""

from __future__ import annotations

from typing import Dict, List, Sequence, Tuple


def edit_distance_naive(a: str, b: str) -> int:
    """Naive recursive Levenshtein. Exponential. Do not use for long strings."""
    return _ed_naive(a, b, len(a), len(b))


def _ed_naive(a: str, b: str, i: int, j: int) -> int:
    if i == 0:
        return j
    if j == 0:
        return i
    if a[i - 1] == b[j - 1]:
        return _ed_naive(a, b, i - 1, j - 1)
    return 1 + min(
        _ed_naive(a, b, i - 1, j),
        _ed_naive(a, b, i, j - 1),
        _ed_naive(a, b, i - 1, j - 1),
    )


def edit_distance_memo(a: str, b: str) -> int:
    """Top-down memoized Levenshtein. O(n*m) time, O(n*m) space."""
    cache: Dict[Tuple[int, int], int] = {}

    def rec(i: int, j: int) -> int:
        if i == 0:
            return j
        if j == 0:
            return i
        key = (i, j)
        if key in cache:
            return cache[key]
        if a[i - 1] == b[j - 1]:
            v = rec(i - 1, j - 1)
        else:
            v = 1 + min(rec(i - 1, j), rec(i, j - 1), rec(i - 1, j - 1))
        cache[key] = v
        return v

    return rec(len(a), len(b))


def edit_distance_tab(a: str, b: str) -> int:
    """Bottom-up tabulation. O(n*m) time, O(n*m) space.

    The outer loop fills rows in order; each row depends only on the
    previous row and the current row's left neighbor, so everything is
    already computed when we need it.
    """
    n, m = len(a), len(b)
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for j in range(m + 1):
        dp[0][j] = j
    for i in range(1, n + 1):
        dp[i][0] = i
        ai = a[i - 1]
        prev = dp[i - 1]
        row = dp[i]
        for j in range(1, m + 1):
            if ai == b[j - 1]:
                row[j] = prev[j - 1]
            else:
                row[j] = 1 + min(prev[j], row[j - 1], prev[j - 1])
    return dp[n][m]


def edit_distance_rolling(a: str, b: str) -> int:
    """Space-optimized tabulation. O(n*m) time, O(min(n,m)) space.

    Like `lcs_rolling`: only the previous row is ever read, so two
    rows suffice. We also swap to put the shorter string on the inner
    axis.
    """
    if len(b) > len(a):
        a, b = b, a
    n, m = len(a), len(b)
    prev = list(range(m + 1))
    curr = [0] * (m + 1)
    for i in range(1, n + 1):
        curr[0] = i
        ai = a[i - 1]
        for j in range(1, m + 1):
            if ai == b[j - 1]:
                curr[j] = prev[j - 1]
            else:
                curr[j] = 1 + min(prev[j], curr[j - 1], prev[j - 1])
        prev, curr = curr, prev
    return prev[m]


def edit_distance_reconstruct(a: str, b: str) -> Tuple[int, List[str]]:
    """Return `(distance, script)` where `script` is the list of operations
    that turn `a` into `b`.

    Each operation is one of the strings:

        "match X"          -- a[i-1] == b[j-1] == X, free, advance both
        "substitute X->Y"  -- replace a[i-1]=X with b[j-1]=Y, cost 1
        "delete X"         -- delete a[i-1]=X from a, cost 1
        "insert Y"         -- insert b[j-1]=Y into a, cost 1

    Applied in order, the script turns `a` into `b`. The test suite
    enforces this by actually applying the script.
    """
    n, m = len(a), len(b)
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for j in range(m + 1):
        dp[0][j] = j
    for i in range(1, n + 1):
        dp[i][0] = i
        ai = a[i - 1]
        for j in range(1, m + 1):
            if ai == b[j - 1]:
                dp[i][j] = dp[i - 1][j - 1]
            else:
                dp[i][j] = 1 + min(dp[i - 1][j], dp[i][j - 1], dp[i - 1][j - 1])

    # Walk back through the DP table, preferring match > substitute >
    # delete > insert on ties. The tiebreak doesn't affect total cost.
    i, j = n, m
    ops: List[str] = []
    while i > 0 or j > 0:
        if i > 0 and j > 0 and a[i - 1] == b[j - 1]:
            ops.append(f"match {a[i - 1]}")
            i -= 1
            j -= 1
        elif i > 0 and j > 0 and dp[i][j] == dp[i - 1][j - 1] + 1:
            ops.append(f"substitute {a[i - 1]}->{b[j - 1]}")
            i -= 1
            j -= 1
        elif i > 0 and dp[i][j] == dp[i - 1][j] + 1:
            ops.append(f"delete {a[i - 1]}")
            i -= 1
        else:
            # j > 0 and dp[i][j] == dp[i][j-1] + 1
            ops.append(f"insert {b[j - 1]}")
            j -= 1
    ops.reverse()
    return dp[n][m], ops


def apply_edit_script(a: str, script: Sequence[str]) -> str:
    """Apply an edit script produced by `edit_distance_reconstruct` to `a`
    and return the resulting string.

    Used by the test suite: if `(d, script) = edit_distance_reconstruct(a, b)`
    then `apply_edit_script(a, script) == b` must hold and
    `d == number_of_non-match_ops`.
    """
    out: List[str] = []
    i = 0
    for op in script:
        if op.startswith("match "):
            # match X -- consume one char of a, emit it.
            ch = op[len("match ") :]
            if i >= len(a) or a[i] != ch:
                raise ValueError(f"bad script: {op!r} at i={i}, a={a!r}")
            out.append(ch)
            i += 1
        elif op.startswith("substitute "):
            # substitute X->Y
            body = op[len("substitute ") :]
            x, _, y = body.partition("->")
            if i >= len(a) or a[i] != x:
                raise ValueError(f"bad script: {op!r} at i={i}, a={a!r}")
            out.append(y)
            i += 1
        elif op.startswith("delete "):
            ch = op[len("delete ") :]
            if i >= len(a) or a[i] != ch:
                raise ValueError(f"bad script: {op!r} at i={i}, a={a!r}")
            i += 1
        elif op.startswith("insert "):
            ch = op[len("insert ") :]
            out.append(ch)
        else:
            raise ValueError(f"unknown op: {op!r}")
    if i != len(a):
        raise ValueError(f"script did not consume all of a: i={i}, len(a)={len(a)}")
    return "".join(out)
