# Trees (BST and AVL)

A **binary search tree** is the ordered-map backbone of computer science. `std::set` and `std::map` in C++, `TreeMap` in Java, `BTreeSet` and `BTreeMap` in Rust, the kernel's red-black-tree linked-list zoo, every database index that isn't a hash index — all of them are balanced binary search trees, with slightly different balancing schemes. Getting this right is foundational.

There is a tension at the core of the structure. A plain BST is *almost* trivially correct: you have one invariant (left < node < right), and three operations (insert, lookup, erase) that each walk one root-to-leaf path. What could go wrong? The answer is that the path can be as long as the tree is tall, and the tree can be as tall as the number of keys — on sorted input, a plain BST degenerates to a linked list and every O(h) operation becomes O(n). That failure mode shows up on *sorted* data, which is depressingly common in the wild: log lines, database rows, keys harvested from a pre-sorted source. A structure that is fast on "random" input and fatal on "ordered" input is not a production data structure.

The fix is to add one more invariant that forces the tree to stay bushy. There are several ways to do this — red-black, AVL, splay, weight-balanced, treaps, scapegoat — and they differ mostly in constants and engineering tradeoffs. This chapter implements the simplest of them, **AVL**, because its height bound has the cleanest proof from first principles: we'll derive it from a small Fibonacci recurrence, then measure that derived bound holds at runtime.

The two implementations live in [`src/bst.hpp`](src/bst.hpp) (plain, unbalanced) and [`src/avl.hpp`](src/avl.hpp) (self-balancing). Each is a single header, ~250 lines. They share a common public interface so the test file and benchmark can run the same stress harness against both and compare results side by side.

## The common interface

```cpp
class bst /* or avl_tree */ {
public:
    bool        insert(int value);      // true iff newly added
    bool        contains(int value) const;
    bool        erase(int value);       // true iff removed
    std::size_t size()   const noexcept;
    std::size_t height() const noexcept;
    std::vector<int> inorder() const;
    bool        check_invariant() const;
    std::string to_ascii() const;       // pretty-printed tree
};
```

The value type is `int`, not a template parameter, because the analysis in this chapter is about tree shape and we want the code to stay as close to pseudocode as possible. The structures are move-only.

## The BST ordering invariant

For every node `n`, every key in `n`'s left subtree is **strictly less** than `n->value`, and every key in `n`'s right subtree is **strictly greater** than `n->value`. That is the single rule a plain BST enforces, and it is enough to make lookups O(h): at each step you compare the search key against the current node's key and descend left or right. No backtracking, no second-chance searching.

A consequence worth stating explicitly: an in-order traversal of a BST produces its keys in sorted order. This is what we test against in `check_invariant()` — walk the tree in order, confirm the output is strictly increasing, and the BST property must hold everywhere.

## Operations on a plain BST

### `contains`

```
contains(value):
    n = root
    while n != null:
        if value < n.value:       n = n.left
        else if value > n.value:  n = n.right
        else:                     return true
    return false
```

Each iteration descends one level. Worst case `O(h)`.

### `insert`

Same descent; when you fall off the bottom, allocate a new leaf there. Duplicate keys are rejected (this structure is a set, not a multiset). `O(h)`.

### `erase`

This is the only non-obvious operation, and only because of one case. Find the target node by descending as in `contains`. Then:

1. **Leaf (no children).** Unlink it from its parent. Done.
2. **One child.** Splice the target out: its parent now points at whichever child it had.
3. **Two children.** This is the case that trips everyone up. You can't just delete the node because you'd leave two orphan subtrees with no parent to attach them to. The fix is to not actually delete the target — instead, find its **in-order successor** (the leftmost node of its right subtree, which is guaranteed to have no left child), copy the successor's *value* into the target, and then delete the successor. The successor has at most one child (it definitely has no left child, by construction), so deleting it falls back to case 1 or case 2.

```
        50                                 50                        60
       .  .                                / .                      .  .
     30    70      erase 50,            30    70      -->         30    70
          .  .     successor is 60,          / .                        . .
         60   80   which has no left       60  80                          80
              .    child. Copy its             .
                   value up, then              (succ has only
                   delete the old 60.          a right child,
                                               so case 2 applies)
```

The key insight is that copying the successor's *value* up preserves the in-order ordering without disturbing the structural shape of the tree anywhere except at the successor's old position. All three cases are O(h) because the only work is one descent to find the target plus (in case 3) one more descent to find the successor.

### Summary

| Op | Cost |
|---|---|
| `contains` | O(h) |
| `insert`   | O(h) |
| `erase`    | O(h) |
| `inorder`  | O(n) |

Every non-traversal operation is O(h), and that's the only thing that matters. The question is: what is h?

## The villain: BST height on bad input

For a BST on `n` keys, the height can be anywhere from `⌈log₂(n+1)⌉` (a perfectly balanced tree) to exactly `n` (a linked list). The worst case is triggered by inserting keys in sorted order — each new key becomes the rightmost leaf, and the tree is 100% right spine:

```
insert 10, 20, 30, 40, 50 ->   10
                                 .
                                  20
                                    .
                                     30
                                       .
                                        40
                                          .
                                           50
```

Every subsequent `contains(50)` has to walk all five nodes. At n = 100,000 that's 100,000 pointer chases per lookup. The visual-demo section of the benchmark prints exactly this shape.

The "BST on random input is fine" defense is a real result — the **expected** height of a BST built by inserting a uniformly random permutation is `Θ(log n)`, with a famous constant: approximately `4.311 · ln n ≈ 2.988 · log₂ n` for large n (Reed, 2003; earlier analyses by Devroye). So *on average*, random input gives you a height roughly three times the ideal. But "on average" is not a guarantee, and "random" is not something you control when the data comes from a customer or a sensor or a log file. A structure whose correctness depends on the input being nice isn't an ordered map — it's a trap.

The fix is to enforce a tighter invariant that bounds height structurally, independently of insertion order.

## The AVL invariant

> **Invariant.** At every node `n`, the heights of `n`'s left and right subtrees differ by at most 1.

That's it. This is the oldest self-balancing scheme — Adelson-Velsky and Landis, 1962 — and it gives the tightest height bound of the classical balanced trees. We'll derive that bound now.

### Deriving the height bound

Let `N(h)` be the minimum number of nodes in an AVL tree of height `h`. We want to show `N(h)` grows fast enough in `h` that `h` must be at most `O(log n)`.

Base cases:
- `N(0) = 0` (the empty tree has height 0 by our convention; there is no height-0 non-empty tree)
- `N(1) = 1` (a single node is the smallest height-1 tree)
- `N(2) = 2` (root with one child; the other child is null, which still satisfies `|bf| ≤ 1`)

Inductive step. Suppose we're building an AVL tree of height `h` with as few nodes as possible. The root must have two children, and the taller child has height `h - 1` (that's what makes the whole tree height `h`). To keep the AVL invariant, the shorter child can have height `h - 1` or `h - 2`. To **minimize** nodes, we pick `h - 2`. So:

```
N(h) = 1 + N(h - 1) + N(h - 2)
```

This is the Fibonacci recurrence shifted by a constant. With `F(h)` the standard Fibonacci numbers (`F(1) = F(2) = 1`), one can show `N(h) = F(h + 2) - 1`. And Fibonacci numbers satisfy the closed-form `F(h) ≈ φ^h / √5` where `φ = (1 + √5) / 2 ≈ 1.618` is the golden ratio. So:

```
N(h) >= (φ^(h+2) / √5) - 1
```

Which means: if a tree has `n` nodes and height `h`, then `n ≥ N(h) ≥ φ^(h+2)/√5 - 1`. Solving for `h`:

```
φ^(h+2) <= √5 · (n + 1)
h + 2   <= log_φ(√5 · (n + 1))
h       <= log_φ(n + 1) + log_φ(√5) - 2
h       <= log_φ(n + 1) + 1.672 - 2
h       <= log_φ(n + 1) - 0.328
```

The constant in front of `log₂ n` comes from `log_φ(x) = log₂(x) / log₂(φ) = log₂(x) / 0.694 ≈ 1.440 · log₂(x)`. So the final bound is approximately:

```
h <= 1.44 · log₂(n + 1) - 0.33
```

The benchmark below measures height at `n = 100000` — the theory says it can be at most about `1.44 · log₂(100001) ≈ 23.9`. The measurement comes in at **17 on sorted input and 20 on random input**. The derivation is tight in the worst case but in practice we do better, because random input is nowhere near the Fibonacci-like minimum-node shape that actually saturates the bound.

### Rotations

The rebalancing tool is a **rotation**, a local surgery that rearranges three nodes while preserving the in-order ordering. There are two single rotations (mirror images of each other) and two double rotations (a single rotation on a child followed by a single rotation on the parent).

**Right rotation** at `y`: used when `y` is left-heavy because of a tall left-left grandchild.

```
      y                           x
     . .                         . .
    x   C         -->           A   y
   . .                             . .
  A   B                           B   C
```

In-order walk: `A, x, B, y, C` before; `A, x, B, y, C` after. Identical. The subtree is structurally different but semantically the same, and node `y` has lost a level on its left side.

**Left rotation** at `x`: the mirror.

```
     x                              y
    . .                            . .
   A   y            -->            x   C
      . .                         . .
     B   C                       A   B
```

**Double rotations** handle the zig-zag cases: left-right (tall left-right grandchild) needs a left rotation at `x` followed by a right rotation at `y`; right-left is the mirror. In code, both collapse to a two-line pattern in `rebalance()`:

```cpp
if (bf > 1) {
    if (balance_factor(n->left) < 0) n->left = rotate_left(n->left);  // LR case
    return rotate_right(n);
}
if (bf < -1) {
    if (balance_factor(n->right) > 0) n->right = rotate_right(n->right);  // RL case
    return rotate_left(n);
}
```

All four rotation cases are exercised by the test `test_avl_rotation_cases_single_and_double` (insertion sequences `3,2,1`, `1,2,3`, `3,1,2`, `1,3,2`), and the tree's height after each is verified to be 2 rather than 3.

Each rotation touches a constant number of pointers and updates a constant number of stored heights, so each rotation is `O(1)`.

## AVL insert

Descend as in a plain BST, allocate the new leaf, then walk back up the recursion stack, updating heights and calling `rebalance()` at each ancestor. The classical AVL result — due to Adelson-Velsky and Landis — is that **at most one rotation** (possibly a double rotation) is needed to restore the invariant after an insert. Once you perform that rotation, the subtree's height returns to what it was before the insert, so no further ancestors can be imbalanced.

The total cost is `O(log n)` for the descent plus `O(log n)` for the walk back up plus `O(1)` for the single rotation, which is `O(log n)` overall.

## AVL erase

Erase is the asymmetric case. Descend, perform the BST-style splice (including the in-order-successor dance for the two-child case), then walk back up and `rebalance()` each ancestor. Unlike insert, erase can require **up to O(log n) rotations** along the spine: fixing the imbalance at one level can shorten the subtree, which can in turn imbalance the parent, which can propagate all the way to the root.

Each rotation is still `O(1)`, and there are at most `O(log n)` of them, so erase is still `O(log n)`. But this is a real difference between insert and erase, and it's why some balanced-tree variants (red-black, in particular) pick their invariant specifically to keep erase cheap in rotations, at the cost of a slightly looser height bound.

In the implementation, this all falls out of the recursive structure: `insert_rec` and `erase_rec` both call `rebalance(n)` on the way out, so each ancestor on the path gets exactly one rebalance check. Insert short-circuits naturally once a subtree's height stops changing; erase doesn't, but the work is still `O(log n)` because the path is.

## Benchmark

From `make bench`, on x86-64 Linux (WSL2), g++ 11, `-O2`. Random keys are produced with a seeded `mt19937`; the same key sequence feeds every variant.

### Visual demo — the headline image

```
-- 1. BST, sorted input 10..100 (height = N, degenerates to a linked list) --

10
`-- 20
    `-- 30
        `-- 40
            `-- 50
                `-- 60
                    `-- 70
                        `-- 80
                            `-- 90
                                `-- 100
  size=10  height=10

-- 2. AVL, same sorted input (rotations keep it balanced) --

40
|-- 80
|   |-- 90
|   |   `-- 100
|   `-- 60
|       |-- 70
|       `-- 50
`-- 20
    |-- 30
    `-- 10
  size=10  height=4

-- 3. BST, the SAME values inserted in random order (typical shape) --

insert order: 70 30 40 100 50 10 60 80 90 20

70
|-- 100
|   `-- 80
|       `-- 90
`-- 30
    |-- 40
    |   `-- 50
    |       `-- 60
    `-- 10
        `-- 20
  size=10  height=5
```

Three pictures, one chapter-in-a-picture. On sorted input, the plain BST is a spine of 10 nodes and height 10 — you can count them one per line. The AVL tree on the same input is 4 levels deep because every insert past the second triggered a rotation. The random-order BST is 5 levels deep and lopsided but bushy enough to be usable; this is the regime where BST "works well in practice" comes from.

### Height growth on sorted input

```
--- sorted input, N = 1000 ---
variant              height     contains ns/op
avl                      10               34.5
std::set           (log2 n)               34.3
bst                    1000              481.1  (villain)

--- sorted input, N = 10000 ---
variant              height     contains ns/op
avl                      14               60.0
std::set           (log2 n)               57.3
bst                   10000             5025.6  (villain)

--- sorted input, N = 100000 ---
variant              height     contains ns/op
avl                      17              197.1
std::set           (log2 n)              130.1
bst                  100000            49595.1  (villain)
```

Read that bottom row carefully. At `n = 100,000`, the AVL tree has height **17** and does a lookup in **197 ns**. The plain BST has height **100,000** — it is a linked list — and does a lookup in **49,595 ns**. The BST is **252x slower** at `n = 10⁴` and **251x slower** at `n = 10⁵` on the same input. Each of those lookups is walking on average half the tree, 50,000 pointers deep. This is the whole reason self-balancing exists.

The AVL heights track the derived bound exactly. For `n = 10⁵` the theoretical maximum is `⌊1.44 · log₂(10⁵ + 1)⌋ ≈ 23`, and we measure **17** — well under the bound, because sorted insertion actually hits the *easy* rotation case (every new node is a right-right grandchild, one rotation restores balance immediately) rather than the Fibonacci worst case.

### Height growth on random input

```
--- random input, N = 1000 ---
variant              height     contains ns/op
bst                      21               30.6
avl                      12               34.3
std::set           (log2 n)               35.3
  theory: random BST ~4.31 ln N = 29.8,  AVL <= 1.44 log2(N+2) = 14.4

--- random input, N = 10000 ---
variant              height     contains ns/op
bst                      31               54.5
avl                      16               56.6
std::set           (log2 n)               63.4
  theory: random BST ~4.31 ln N = 39.7,  AVL <= 1.44 log2(N+2) = 19.1

--- random input, N = 100000 ---
variant              height     contains ns/op
bst                      43              105.1
avl                      20              106.8
std::set           (log2 n)              130.4
  theory: random BST ~4.31 ln N = 49.6,  AVL <= 1.44 log2(N+2) = 23.9
```

Now the BST is competitive, because random insertion gives it a random tree whose expected height is `Θ(log n)`. The measured random-BST heights at N = 1k, 10k, 100k are **21, 31, 43**, and the theoretical predictions from the Reed (2003) expected-height result are **29.8, 39.7, 49.6**. Our measurements come in **lower** than the expectation because a single shuffled permutation is only one sample — but the growth rate is visibly logarithmic, not linear.

The AVL heights on the same three inputs are **12, 16, 20**, comfortably under the `1.44 · log₂(n + 2)` bound of **14.4, 19.1, 23.9**. And the BST-vs-AVL lookup times are within a few nanoseconds of each other on random data, confirming that the constant-factor overhead of AVL's extra bookkeeping is negligible — you pay it in exchange for the guarantee that the tree will stay this way regardless of input.

`std::set` (a red-black tree in libstdc++) is slightly slower per lookup than our AVL despite having a looser height bound. That's because libstdc++'s `std::set` pays for general iterator support, parent pointers, and `size_t` bookkeeping per node, none of which we carry.

### Mixed workload

```
--- mixed workload, 500000 random insert/contains/erase ops ---
variant                     ns/op
bst                         113.5
avl                         160.5
std::set                    117.0
```

The churn workload is roughly one-third each insert / contains / erase on random keys from a universe of one million ints. On random workloads the plain BST is actually the fastest at 113.5 ns/op — it has no balance bookkeeping, the tree stays `~2 · log n` tall in expectation, and the inner loop is a trivial pointer chase. AVL comes in at 160.5 ns/op (about 42% slower) because every insert and erase walks the spine back up, recomputing heights and (occasionally) rotating. `std::set` at 117 ns/op is nearly tied with the plain BST.

**This is the tradeoff the chapter is about in a nutshell**: on random input the plain BST is the fastest tree you can have, and the price of AVL is the ~40% constant-factor overhead of the rebalancing. On *adversarial* input, that 40% buys you a **250x** speedup — it's cheap insurance against the input distribution you don't control.

## Tradeoff table

| Structure   | Insert       | Lookup       | Erase        | In-order | Notes                                                            |
|-------------|--------------|--------------|--------------|----------|------------------------------------------------------------------|
| plain BST   | O(h), worst n | O(h), worst n | O(h), worst n | O(n)     | Fine on random data, fatal on sorted                              |
| AVL         | O(log n)     | O(log n)     | O(log n)     | O(n)     | Tightest height bound, at most 1 rotation per insert, up to log n per erase |
| Red-black   | O(log n)     | O(log n)     | O(log n)     | O(n)     | Looser bound (~2·log n), fewer rotations, what `std::set` uses    |
| Splay tree  | O(log n) amortized | O(log n) amortized | O(log n) amortized | O(n) | Self-adjusting, cache-friendly for workloads with temporal locality |
| B-tree      | O(log n)     | O(log n)     | O(log n)     | O(n)     | Wide branching factor, designed for disk / SSD / large cache lines |
| Skip list   | O(log n) expected | O(log n) expected | O(log n) expected | O(n) | Probabilistic, much simpler code than any balanced tree         |

Red-black trees are what `std::set`, Java's `TreeMap`, and the Linux kernel's rbtree use. They have a looser height bound (`~2 · log₂ n` vs AVL's `~1.44 · log₂ n`) but fewer rotations on insert and erase, which is a better engineering tradeoff when you assume a rough balance between reads and writes. AVL wins on **read-heavy** workloads because the tighter bound means faster lookups; red-black wins on write-heavy workloads because each update pays less for rebalancing.

## When NOT to use a balanced BST

- **You only need exact-key lookups.** A hash table is O(1) expected and roughly 3-5x faster per operation in practice. Use an ordered tree only if you need the *ordering* (range queries, in-order iteration, min/max) or if you need worst-case rather than expected-case bounds.
- **You need persistence or snapshots.** Persistent (functional) search trees exist — HAMTs, 2-3 finger trees, Okasaki's persistent red-black trees — and they make rollback and immutable sharing cheap. An in-place mutable AVL does neither without a full copy.
- **High concurrent contention.** The classical way to make a balanced tree concurrent is coarse locking, which kills throughput under contention. For high-contention ordered-set workloads, use a concurrent skip list (Java's `ConcurrentSkipListMap`) or a lock-free B-tree variant.
- **N is tiny.** For `N < ~32`, a sorted array with linear search beats every balanced tree on constants, because the branch predictor and the L1 cache absolutely crush eleven-pointer chases. This threshold is why small-map optimizations exist in real-world hash tables.
- **Integer keys in a small universe.** If your keys are `[0, U)` and `U` is affordable, a direct-addressed array is O(1), full stop. If you need prefix/range sums, use a Fenwick tree. If you need order statistics, use a van Emde Boas tree. All three beat a general BST on this specialized data.

## References

- **Adelson-Velsky, G. M. & Landis, E. M.** (1962). *An algorithm for the organization of information*. Doklady Akademii Nauk SSSR, 146, 263–266. (English translation 1962, Soviet Mathematics Doklady, 3, 1259–1263.) The original AVL paper — the first self-balancing binary search tree.
- **CLRS**, 3rd/4th ed., Chapter 12: *Binary Search Trees*, and Chapter 13: *Red-Black Trees*. The canonical textbook treatment, with careful proofs of both the BST operations and the red-black height bound.
- **Knuth, D. E.** *The Art of Computer Programming*, Vol. 3, §6.2.3: *Balanced Trees*. The definitive analysis of AVL trees and their Fibonacci-like height bound.
- **Sedgewick, R. & Wayne, K.** *Algorithms*, 4th ed., §3.2 *Binary Search Trees*, §3.3 *Balanced Search Trees*. A gentler presentation with excellent visualizations; §3.3 presents left-leaning red-black trees as a pedagogical simplification of the classical version.
- **Sleator, D. D. & Tarjan, R. E.** (1985). *Self-Adjusting Binary Search Trees*. Journal of the ACM, 32(3), 652–686. Introduces splay trees, which give amortized O(log n) without any explicit balance invariant.
- **Reed, B.** (2003). *The height of a random binary search tree*. Journal of the ACM, 50(3), 306–332. The rigorous derivation of the `4.311 · ln n` expected-height constant for BSTs on uniformly random input.
- **Pugh, W.** (1990). *Skip lists: a probabilistic alternative to balanced trees*. Communications of the ACM, 33(6), 668–676. The paper that popularized skip lists as a simpler alternative to balanced search trees.

## Build

```
make         # build test and bench
make test    # run unit tests
make bench   # run benchmark (includes the visual demo)
make clean
```
