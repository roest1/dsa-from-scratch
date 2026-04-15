"""Fibonacci numbers: seven implementations.

The Fibonacci sequence is the "hello world" of dynamic programming. It is
pedagogically perfect because the naive recursion is *spectacularly* bad
(its running time is itself a Fibonacci number, so it is exponential in
`n`) while the fix is almost embarrassingly small: remember what you have
already computed. That five-line fix turns an exponential algorithm into a
linear one, and a further five-line fix turns the linear algorithm into
one that uses O(1) memory.

But linear isn't the end of the story. Fibonacci has enough *algebraic*
structure that you can do better than `O(n)` — you can compute `F(n)` in
`O(log n)` arithmetic operations, or (with a catch) in `O(1)` operations
via a closed-form expression. The catch matters and is part of the lesson.

We implement seven variants in total so the reader can see the full range:

    DP family (the canonical chapter)
    ---------------------------------
    fib_naive(n)       -- pure recursion, O(phi^n) time, O(n) stack
    fib_memo(n)        -- top-down recursion with a dict cache, O(n)/O(n)
    fib_tab(n)         -- bottom-up table, O(n)/O(n), no recursion
    fib_rolling(n)     -- bottom-up with two scalars, O(n)/O(1)

    Closed-form and sub-linear family (the plot twist)
    --------------------------------------------------
    fib_binet(n)          -- closed form via Binet's formula, O(1) *operations*
                             but breaks around n ~ 70 due to double precision
    fib_fast_doubling(n)  -- divide-and-conquer on the index, O(log n) exact
    fib_matrix(n)         -- matrix exponentiation of [[1,1],[1,0]], O(log n)

All seven agree on the integer Fibonacci sequence within their ranges of
exactness, which the test suite enforces as an invariant. The underlying
recurrence is:

    F(0) = 0
    F(1) = 1
    F(n) = F(n-1) + F(n-2)   for n >= 2

Cost derivation for the naive version
-------------------------------------

Let T(n) be the number of function calls `fib_naive(n)` makes. Then

    T(0) = T(1) = 1
    T(n) = T(n-1) + T(n-2) + 1   (the "+1" is the call to `fib_naive(n)`)

So T(n) itself satisfies (approximately) the Fibonacci recurrence, and
grows like phi^n where phi = (1 + sqrt(5)) / 2 ~ 1.618. Concretely,
T(30) ~ 2.7 million calls; T(35) ~ 30 million; T(40) ~ 330 million.

That is the visceral motivation for caching.

Cost derivation for the closed-form and sub-linear variants
-----------------------------------------------------------

Binet's formula expresses `F(n)` in closed form as

    F(n) = (phi^n - psi^n) / sqrt(5)

where `phi = (1 + sqrt(5)) / 2 ~ 1.618` and `psi = (1 - sqrt(5)) / 2 ~ -0.618`.
This is genuinely O(1) *arithmetic operations*, but it runs through IEEE
754 doubles and therefore only produces the correct integer for `n` small
enough that `phi^n` still fits within the ~16-digit precision of a double.
On this machine the break happens somewhere between n=71 and n=80 — the
test suite pins down the exact breakpoint.

Fast doubling uses the two identities

    F(2k)   = F(k) * (2*F(k+1) - F(k))
    F(2k+1) = F(k)^2 + F(k+1)^2

to compute `(F(n), F(n+1))` from `(F(n/2), F(n/2+1))`. That's one recursion
step per bit of `n`, giving `O(log n)` arithmetic operations, and every
operation is on exact Python `int`s so the answer is always correct.

Matrix exponentiation exploits the identity

    [[1, 1], [1, 0]]^n = [[F(n+1), F(n)], [F(n), F(n-1)]]

and computes `M^n` via repeated squaring, also in `O(log n)` arithmetic
operations. This variant is slightly slower than fast doubling (more
multiplications per step), but it *generalizes* to any linear recurrence
-- `a(n) = c1*a(n-1) + c2*a(n-2) + ... + ck*a(n-k)` can be solved in
`O(k^3 * log n)` by exponentiating the companion matrix. Fast doubling
doesn't generalize that cleanly, so matrix exponentiation earns its
place in the chapter even though it's technically redundant for plain
Fibonacci.

One honest caveat: `O(log n)` counts *arithmetic operations*, not *bit
operations*. When `n` is large, `F(n)` has about `n * log10(phi) ~ 0.21 n`
decimal digits, and multiplying two such integers is no longer constant
time -- Python uses Karatsuba, giving `O(n^1.58)` per multiplication, so
the effective wall-clock cost of `fib_fast_doubling(n)` on huge `n` is
closer to `O(n^1.58 * log n)`. That's still much better than the linear
`O(n)` variants on large integers, where each of the `n` additions pays
the same O(n^1.58) multiplication cost.
"""

from __future__ import annotations

import math
from typing import Dict, Tuple


def fib_naive(n: int) -> int:
    """Textbook recursive Fibonacci. Exponential time, do not use for n > ~35.

    The function call count satisfies T(n) = T(n-1) + T(n-2) + 1, which
    grows as Theta(phi^n). We leave it in the module on purpose: the
    benchmark needs it to produce the "naive explodes" table, and the
    tests need it to check that the three faster variants agree with the
    ground truth on small inputs.
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    if n < 2:
        return n
    return fib_naive(n - 1) + fib_naive(n - 2)


def fib_memo(n: int, _cache: Dict[int, int] | None = None) -> int:
    """Top-down memoization with an explicit dict.

    We use an explicit dict rather than `functools.lru_cache` so the code
    makes the "I am caching subproblem answers" step visible. The cache
    is created on the *outermost* call and threaded through recursive
    calls by the default argument trick, so the amortized cost of one
    lookup plus one insert is O(1) and the total work is O(n).

    Time  : O(n)     -- each subproblem fib(k) for k in [0, n] computed once
    Space : O(n)     -- the cache plus O(n) recursion depth
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    if _cache is None:
        _cache = {}
    if n in _cache:
        return _cache[n]
    if n < 2:
        _cache[n] = n
        return n
    _cache[n] = fib_memo(n - 1, _cache) + fib_memo(n - 2, _cache)
    return _cache[n]


def fib_tab(n: int) -> int:
    """Bottom-up tabulation. No recursion, O(n) time, O(n) space.

    We fill `dp[0..n]` in increasing order. Every entry is written exactly
    once and read at most twice, so the total work is linear in n. The
    `dp` list itself is O(n) space; see `fib_rolling` for the O(1) version.
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    if n < 2:
        return n
    dp = [0] * (n + 1)
    dp[1] = 1
    for i in range(2, n + 1):
        dp[i] = dp[i - 1] + dp[i - 2]
    return dp[n]


def fib_rolling(n: int) -> int:
    """Space-optimized bottom-up: O(n) time, O(1) space.

    The observation is that `fib_tab` only ever reads the *two* most
    recent table entries, so there is no reason to keep the full array
    around. Two scalars suffice. This is the canonical "rolling array"
    trick and we will reuse the idea in LCS and edit distance.
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    if n < 2:
        return n
    prev2, prev1 = 0, 1
    for _ in range(2, n + 1):
        prev2, prev1 = prev1, prev1 + prev2
    return prev1


# ---------------------------------------------------------------------------
# Closed-form and sub-linear family
# ---------------------------------------------------------------------------
#
# These three variants step outside the DP pattern entirely. They exploit
# algebraic structure that DP doesn't see: Binet's formula is the analytical
# closed form, fast doubling is a divide-and-conquer identity on the index,
# and matrix exponentiation is the general pattern for any linear recurrence.
#
# Pedagogically, they exist in this chapter to argue the honest point that
# DP isn't always the right answer -- when a recurrence has enough
# structure, you can do better.
# ---------------------------------------------------------------------------


def fib_binet(n: int) -> int:
    """Closed-form Fibonacci via Binet's formula.

    F(n) = (phi^n - psi^n) / sqrt(5)

    where phi = (1 + sqrt(5)) / 2 and psi = (1 - sqrt(5)) / 2.

    Time  : O(1) *arithmetic operations* on doubles.
    Space : O(1).

    Caveat: this runs through IEEE 754 double-precision floats, which
    store ~53 bits (~16 decimal digits) of mantissa. Once `phi^n`
    exceeds that precision, the rounded integer stops matching the true
    Fibonacci number. In practice the breakpoint is somewhere between
    n=71 and n=80 depending on the libm implementation. For small `n`
    this is the fastest way to compute a Fibonacci number. For any
    serious use, prefer `fib_fast_doubling`.
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    sqrt5 = math.sqrt(5.0)
    phi = (1.0 + sqrt5) / 2.0
    psi = (1.0 - sqrt5) / 2.0
    return round((phi**n - psi**n) / sqrt5)


def fib_fast_doubling(n: int) -> int:
    """Fast-doubling Fibonacci: O(log n) arithmetic operations, exact integers.

    Uses the doubling identities

        F(2k)   = F(k) * (2*F(k+1) - F(k))
        F(2k+1) = F(k)^2 + F(k+1)^2

    to compute (F(n), F(n+1)) from (F(n/2), F(n/2+1)) in one step.
    That's one step per bit of `n`, giving O(log n) operations. Every
    operation is on Python's arbitrary-precision `int`, so the answer is
    always exact.

    The recursion depth is O(log n), which is trivial even for
    astronomically large `n` -- `fib_fast_doubling(10**6)` takes fewer
    than 20 recursive calls.
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    return _fast_doubling_pair(n)[0]


def _fast_doubling_pair(n: int) -> Tuple[int, int]:
    """Return the pair (F(n), F(n+1)) via fast doubling."""
    if n == 0:
        return (0, 1)
    a, b = _fast_doubling_pair(n >> 1)
    # F(2k)   = a * (2b - a)
    # F(2k+1) = a^2 + b^2
    c = a * (2 * b - a)
    d = a * a + b * b
    if n & 1:
        return (d, c + d)
    return (c, d)


def fib_matrix(n: int) -> int:
    """Matrix-exponentiation Fibonacci: O(log n) operations, exact integers.

    Based on the identity

        [[1, 1], [1, 0]]^n = [[F(n+1), F(n)], [F(n), F(n-1)]]

    which you can verify by induction. Computing `M^n` via repeated
    squaring takes O(log n) matrix multiplications, each of which is a
    constant number of integer operations. The answer is in the top-right
    (or bottom-left) cell.

    Matrix exponentiation is slower than `fib_fast_doubling` by a small
    constant factor (more multiplications per step), but it earns its
    place in this chapter because it *generalizes*: the same trick
    solves any linear recurrence `a(n) = c1*a(n-1) + c2*a(n-2) + ... + ck*a(n-k)`
    in O(k^3 * log n) by exponentiating the `k x k` companion matrix.
    Fast doubling doesn't generalize that cleanly.
    """
    if n < 0:
        raise ValueError("n must be non-negative")
    if n == 0:
        return 0
    # M^n where M = [[1,1],[1,0]]; F(n) is the top-right entry.
    result = _mat_pow(((1, 1), (1, 0)), n)
    return result[0][1]


_Matrix = Tuple[Tuple[int, int], Tuple[int, int]]


def _mat_mul(A: _Matrix, B: _Matrix) -> _Matrix:
    (a, b), (c, d) = A
    (e, f), (g, h) = B
    return (
        (a * e + b * g, a * f + b * h),
        (c * e + d * g, c * f + d * h),
    )


def _mat_pow(M: _Matrix, p: int) -> _Matrix:
    result: _Matrix = ((1, 0), (0, 1))  # 2x2 identity
    base = M
    while p > 0:
        if p & 1:
            result = _mat_mul(result, base)
        base = _mat_mul(base, base)
        p >>= 1
    return result
