"""Longest Common Subsequence (LCS).

Given two strings `a` and `b`, the LCS is the longest string that appears
as a (not necessarily contiguous) subsequence of both. "ABCBDAB" and
"BDCABA" share the length-4 LCS "BCBA" (or "BDAB", ties are possible).

Where it shows up
-----------------

* `diff` and `git diff` -- a minimal diff is derived from the LCS of the
  two files; the lines *not* in the LCS are the insertions and deletions.
* Bioinformatics -- sequence alignment of DNA / protein strings is
  essentially a weighted LCS with a substitution-cost matrix.
* Fuzzy matching -- LCS length is a crude but effective string similarity
  score, used by many IDE completion rankers.

Recurrence
----------

Let `dp[i][j]` = length of the LCS of `a[:i]` and `b[:j]`. Then:

    dp[0][j] = dp[i][0] = 0                              (empty prefix)
    dp[i][j] = dp[i-1][j-1] + 1           if a[i-1] == b[j-1]
    dp[i][j] = max(dp[i-1][j], dp[i][j-1])  otherwise

The answer is `dp[n][m]` where `n = len(a)`, `m = len(b)`.

Complexity derivation
---------------------

The table has `(n+1) * (m+1)` cells and each cell is O(1) work, so the
total time is Theta(n*m). With the full table stored we pay Theta(n*m)
space. If we only need the *length*, two rows suffice (Theta(min(n,m))
space). If we need the actual subsequence, we need the full table for
the standard backpointer reconstruction -- see `lcs_reconstruct`.

Naive recursion is exponential. Let T(n, m) be its running time. It
splits into either one branch (on a match) or two branches (on a
mismatch), so T(n, m) = O(2^(n+m)) in the worst case. The memoized
version is the fix.
"""

from __future__ import annotations

from typing import Dict, List, Tuple


def lcs_naive(a: str, b: str) -> int:
    """Length of the LCS, computed by pure recursion. Exponential.

    Included so the benchmark can show the naive-vs-memoized blow-up
    and the tests can cross-check the faster variants on small inputs.
    """
    return _lcs_naive(a, b, len(a), len(b))


def _lcs_naive(a: str, b: str, i: int, j: int) -> int:
    if i == 0 or j == 0:
        return 0
    if a[i - 1] == b[j - 1]:
        return _lcs_naive(a, b, i - 1, j - 1) + 1
    return max(_lcs_naive(a, b, i - 1, j), _lcs_naive(a, b, i, j - 1))


def lcs_memo(a: str, b: str) -> int:
    """Top-down memoization. O(n*m) time, O(n*m) space (cache + stack)."""
    cache: Dict[Tuple[int, int], int] = {}

    def rec(i: int, j: int) -> int:
        if i == 0 or j == 0:
            return 0
        key = (i, j)
        if key in cache:
            return cache[key]
        if a[i - 1] == b[j - 1]:
            v = rec(i - 1, j - 1) + 1
        else:
            v = max(rec(i - 1, j), rec(i, j - 1))
        cache[key] = v
        return v

    return rec(len(a), len(b))


def lcs_tab(a: str, b: str) -> int:
    """Bottom-up tabulation. O(n*m) time, O(n*m) space.

    Iterates rows of `dp` in order so every dependency is already
    filled. Returns only the length; for the subsequence itself use
    `lcs_reconstruct`.
    """
    n, m = len(a), len(b)
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(1, n + 1):
        ai = a[i - 1]
        row = dp[i]
        prev = dp[i - 1]
        for j in range(1, m + 1):
            if ai == b[j - 1]:
                row[j] = prev[j - 1] + 1
            else:
                u, l = prev[j], row[j - 1]
                row[j] = u if u >= l else l
    return dp[n][m]


def lcs_rolling(a: str, b: str) -> int:
    """Space-optimized length-only LCS. O(n*m) time, O(min(n,m)) space.

    We only ever need the previous row of the DP table, so we can
    collapse storage to two rows. If `len(b) > len(a)` we also swap
    arguments so the inner loop is over the shorter string, keeping
    memory at `O(min(n,m))`.
    """
    if len(b) > len(a):
        a, b = b, a
    n, m = len(a), len(b)
    prev = [0] * (m + 1)
    curr = [0] * (m + 1)
    for i in range(1, n + 1):
        ai = a[i - 1]
        for j in range(1, m + 1):
            if ai == b[j - 1]:
                curr[j] = prev[j - 1] + 1
            else:
                u, l = prev[j], curr[j - 1]
                curr[j] = u if u >= l else l
        prev, curr = curr, prev
        # `curr` is going to be overwritten; no need to clear, the
        # inner loop assigns `curr[j]` unconditionally for every j >= 1.
    return prev[m]


def lcs_reconstruct(a: str, b: str) -> Tuple[int, str]:
    """Return `(length, subsequence_string)`.

    We build the full DP table and then walk backwards from `(n, m)`
    reconstructing the subsequence character-by-character. The walk
    takes O(n+m) time.
    """
    n, m = len(a), len(b)
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(1, n + 1):
        ai = a[i - 1]
        for j in range(1, m + 1):
            if ai == b[j - 1]:
                dp[i][j] = dp[i - 1][j - 1] + 1
            else:
                dp[i][j] = max(dp[i - 1][j], dp[i][j - 1])

    # Walk back from dp[n][m] to dp[0][0], collecting characters.
    i, j = n, m
    out: List[str] = []
    while i > 0 and j > 0:
        if a[i - 1] == b[j - 1]:
            out.append(a[i - 1])
            i -= 1
            j -= 1
        elif dp[i - 1][j] >= dp[i][j - 1]:
            i -= 1
        else:
            j -= 1
    out.reverse()
    return dp[n][m], "".join(out)
