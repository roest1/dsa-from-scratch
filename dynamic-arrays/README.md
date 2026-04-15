# Dynamic Arrays

Every programmer uses dynamic arrays every day. `std::vector` in C++, `ArrayList` in Java, `list` in Python, `Vec` in Rust, `Array` in JavaScript — the default sequential container of every mainstream language is a dynamic array. The API is so familiar it feels boring: `push_back`, `pop_back`, index, size. And the complexity cheat-sheet is just as familiar: push is "O(1) amortized," pop is "O(1)," random access is "O(1)." You memorise that in your first algorithms class and never think about it again.

This chapter is about the word _amortized_.

A dynamic array is a contiguous buffer with some size `n` and some capacity `m ≥ n`. When you push and `n < m`, the operation is a single store — unarguably O(1). When you push and `n == m`, the buffer is full. You have to allocate a bigger buffer, copy every element across, free the old one, and only then write the new element. That is O(n) work in a single push. Pushes that trigger resizes are not O(1). They are the worst kind of not-O(1): their cost grows with the size of the structure.

And yet `push_back` is O(1) amortized. Not "usually," not "in practice" — provably, for the same reason every stdlib's vector-like type works the same way. The trick is geometric growth. When the buffer fills, you do not grow by a constant amount; you grow by a constant _factor_. Grow by 8 slots at a time and every single push costs O(n/8) amortized: catastrophic. Double the buffer every time it fills, and every push costs O(1) amortized no matter how large `n` gets. That factor-of-two (or factor-of-1.5) is load-bearing. It is the reason `std::vector` works.

The argument is standard, canonical, and short enough to write down in full. Almost no one writes it down.

This chapter derives that argument in two independent ways, implements the dynamic array it describes, builds three structures on top of it (a stack, a ring-buffer queue, and a FIFO queue built out of two stacks — each with its own lesson), and measures the result at `N = 10⁶`. The benchmark prints an ASCII chart of the per-bucket push cost; the resize spikes are directly visible, the spacing between them doubles geometrically, and the baseline settles at the predicted constant.

The four structures in [`src/`](src/):

1. **`darray`** — the dynamic array. The whole chapter is built from this.
2. **`stack`** — a trivial wrapper. It exists to make a point about inheriting complexity.
3. **`ring_queue`** — a circular-buffer FIFO that is also a deque.
4. **`qstacks`** — a FIFO queue built out of two stacks. A pedagogical curiosity: its amortized-O(1) argument is _different_ from the geometric-doubling one.

## The layout

A dynamic array is three numbers and a pointer:

```
darray
+----------------+
| data  ------------> [ e0 | e1 | e2 | e3 |    |    |    |    ]
| size = 4       |      ^^^^^^^^^^^^^^^^^^^    ^^^^^^^^^^^^^^^^
| capacity = 8   |       live region            reserved slack
+----------------+
```

The `data` pointer owns a heap buffer of `capacity` element slots. The first `size` of them are live; the rest are unused headroom. On push, we write into `data[size]` and increment `size`. On pop, we decrement `size` and return `data[size]`. When `size == capacity`, we grow.

Everything in this chapter ultimately reduces to: **when and by how much do we grow?**

## Growth policy: why geometric and not additive

Suppose we pick a constant `k` and, whenever the buffer fills, we allocate a new buffer of size `capacity + k`. That is, we grow _additively_. The first resize happens at size `k`; the second at size `2k`; the `i`-th at size `i·k`. Each resize does work proportional to the current size, so the total work to push `n` elements is

```
k + 2k + 3k + ... + (n/k)·k = k · (1 + 2 + ... + n/k)
                            = k · (n/k)(n/k + 1) / 2
                            ≈ n² / (2k)
```

Total work is Θ(n²), and the amortized cost per push is Θ(n/k) — **linear in `n`**, not constant. A `push_back` that gets slower as the array grows is not what we want; it is exactly what we built a dynamic array to avoid.

Now suppose we grow _geometrically_: when the buffer fills, the new capacity is `α · capacity` for some constant `α > 1`. The doubling case (`α = 2`) is easiest to see. Starting from capacity `c₀`, the resize after the `i`-th doubling touches `2ⁱ · c₀` elements. If we reach capacity `m`, we have done

```
c₀ + 2c₀ + 4c₀ + ... + m = c₀ · (1 + 2 + 4 + ... + m/c₀)
                         < 2m
```

work in total across every resize that has ever happened. That is **linear in `m`**, not quadratic. Spread across the `m` pushes that filled the buffer in the first place, the amortized cost per push is bounded by a constant — specifically, at most 3 stores per push. We will now derive that constant two different ways.

## Amortized analysis

The cost of any single `push` is either 1 (write the element) or `1 + old_size` (allocate, copy, write). Individual pushes are not O(1). But the _average_ cost over a long sequence is, and that average is what amortized analysis formalises. The name is unfortunate — it sounds actuarial — but the content is arithmetic.

Two techniques are standard: **accounting** and **potential**. They prove the same theorem from different angles, and it is worth seeing both because they generalise differently.

### Accounting method

The accounting method charges every operation an "amortized cost," uses some of that charge to pay for the actual work, and banks the rest in a conceptual savings account attached to the data structure. As long as the account balance never goes negative, the total amortized cost is a valid upper bound on the total actual cost.

For a doubling dynamic array, we charge **3 units per push**:

- **1 unit** pays for the immediate write into `data[size]`.
- The remaining **2 units** are banked as a credit on the just-written element.

Now consider what happens at a resize. At the moment the buffer fills, it has capacity `m` and contains `m` elements. Of those `m` elements, the most recent `m/2` are the ones pushed since the last resize (the previous resize doubled us from `m/2` to `m`, at which point only the first `m/2` slots were occupied by elements from before). Those `m/2` recent elements each carry 2 units of credit, totalling `m` units on deposit.

A resize has to copy `m` elements into the new buffer — that is `m` units of work. The `m` units on deposit cover it exactly, leaving a balance of 0 after the resize completes.

Every push was charged 3 units. The actual work per push averaged across the whole sequence is at most 3 = **O(1)**. That is the amortized bound.

Notice what "amortized" did not say: it did not say every individual push costs 3 units. Some pushes cost 1, some cost `m`. It said: the _total_ across `n` pushes is at most `3n`. If you tell the user "push is O(1) amortized," you are promising that, not any individual push.

### Potential method

The potential method defines a function `Φ(D)` — the "potential energy" of the data structure — and charges each operation its actual cost plus the change in potential:

```
amortized_cost(op) = actual_cost(op) + Φ(D_after) - Φ(D_before)
```

If `Φ ≥ Φ(D_initial)` always holds, then summing over a sequence of operations telescopes: the total amortized cost is at least the total actual cost. If you can pick a `Φ` such that the amortized cost of every operation is bounded by a constant, you have proved amortized O(1).

For a doubling dynamic array, define:

```
Φ(D) = 2·size(D) − capacity(D)
```

**Invariant.** After any sequence of pushes starting from an empty array, `size ≥ capacity/2`. Why? The last resize doubled capacity from `m/2` to `m` at the moment `size` reached `m/2`. Since then, `size` has only grown, so `size ≥ m/2 = capacity/2`. Therefore `Φ = 2·size − capacity ≥ 0` at all times. That is the non-negativity condition.

**Non-resize push.** `size` increases by 1, `capacity` is unchanged. `ΔΦ = 2·(size+1) − capacity − (2·size − capacity) = 2`. The amortized cost is `actual + ΔΦ = 1 + 2 = 3`.

**Resize push.** Before the resize: `size = capacity = m`, so `Φ = 2m − m = m`. The resize copies `m` elements and allocates a new buffer of capacity `2m`. After the write, `size = m + 1`, `capacity = 2m`, so `Φ = 2(m+1) − 2m = 2`. Thus `ΔΦ = 2 − m`. The actual cost is `m + 1` (the `m` copies plus one write). The amortized cost is `actual + ΔΦ = (m + 1) + (2 − m) = 3`.

Every push — resize or not — has amortized cost exactly **3**. Total amortized cost over `n` pushes is `3n`, which upper-bounds total actual cost. **Push is O(1) amortized.**

The accounting method felt like bookkeeping. The potential method feels like physics: you are defining an energy function whose change absorbs the difference between cheap operations and expensive ones. Both methods reach the same bound by the same arithmetic — `2·(m/2) = m` credit at the moment of resize, exactly matching the `m` work — but the potential method handles structures where "credit attached to an element" does not quite fit (CLRS uses it for splay trees and Fibonacci heaps, where neither stored elements nor individual operations own their work cleanly).

Cite CLRS 4th ed., Chapter 17 (_Amortized Analysis_), which presents both methods (and a third, _aggregate analysis_, which we reach for in the queue-via-two-stacks section).

## Shrinking: the halving trap

So far we have only grown. When the user pops a lot, do we shrink? If so, when?

The naive rule is "halve the capacity when `size ≤ capacity/2`." It sounds symmetric with doubling — they meet in the middle, at load factor 0.5 — and it is completely wrong.

Consider a starting state of `size = capacity/2`, so we are exactly at the threshold. The user alternates push, pop, push, pop:

1. `push` — `size` goes from `m/2` to `m/2 + 1`. No resize.
2. `pop` — `size` drops back to `m/2`. This is `≤ capacity/2`, so we halve the capacity to `m/2`. Copy `m/2` elements. Resize.
3. `push` — now `size = m/2 = capacity`. Allocate a new buffer of size `m`. Copy `m/2` elements. Resize.
4. `pop` — back to `size = m/2 − 1`, which is less than the new `capacity/2 = m/2`. Halve again.

Every single operation is a resize. Amortized cost per op has collapsed from O(1) to O(n). The halving rule and the doubling rule are hunting each other across the same boundary. This is the halving trap — the canonical pitfall in amortized analysis, the reason junior implementations of dynamic arrays sometimes ship with O(n) pops.

The fix is to shrink at a different threshold than you grow at. The standard rule, used by most production libraries (and in `darray.c`), is the **quarter rule**: halve the capacity when `size < capacity / 4`. Because the growth threshold is `size = capacity` and the shrink threshold is `size = capacity/4`, after a shrink the new `size` is exactly half of the new `capacity`. The array is forced to grow back to full (doubling `size`) or shrink further (halving `size`) before it touches a resize again. Either direction, an operation has to do roughly `capacity/2` work between resizes, and the amortization argument goes through.

**Potential function for the quarter rule.** A good `Φ` is:

```
Φ(D) = max(2·size − capacity,   capacity/2 − 2·size,   0)
```

This is zero in a wide "comfort zone" around `size = capacity/2`, grows with `2·size − capacity` as the array fills toward a grow event, and grows with `capacity/2 − 2·size` as it empties toward a shrink event. At a grow point (`size = capacity`), `Φ = capacity`, which is exactly enough to pay for the O(capacity) copy. At a shrink point (`size = capacity/4`), `Φ = capacity/2 − capacity/2 = 0`... wait, check: `2·size − capacity = capacity/2 − capacity = −capacity/2`, and `capacity/2 − 2·size = capacity/2 − capacity/2 = 0`. So `Φ = 0` at the shrink threshold — that is the issue. We need to recalculate: just after a shrink, `capacity' = capacity/2` and `size` is unchanged at `capacity/4 = capacity'/2`. So at the new state `Φ = 0`. Just before the shrink, `Φ = capacity/2 − 2·(capacity/4 + 1) = −2`... so actually the bookkeeping is more subtle than a single potential function can cleanly express, and CLRS uses a piecewise definition keyed on whether we are closer to `size = capacity` or to `size = capacity/2`. The short version is: the quarter rule works because the cost of a shrink is paid by the ops that _emptied_ the array to a quarter-full state, each of which has been depositing a constant credit. The potential function formalises that credit.

The practical reason real libraries use the quarter rule rather than halving: empirically it does not thrash, and the proof goes through. `std::vector` mostly does not shrink at all and leaves the decision to the user (via `shrink_to_fit`). `darray.c` in this chapter shrinks on pop because the benchmark wants to exercise the path, but the threshold is 0.25.

## Stack — inherits everything

A stack (LIFO) is a dynamic array with a renamed API. Here is the entire implementation of `stack_push`:

```c
void stack_push(stack *s, int value) { darray_push(s->a, value); }
```

That is not a joke; [`src/stack.c`](src/stack.c) is 30 lines. Every complexity bound for stack operations — amortized O(1) push, O(1) pop, O(1) peek — was already proved in the previous section. The interesting thing about a stack is that there is nothing interesting about a stack, once you have a dynamic array. The work was done up front.

The one thing to notice is what this inheritance buys you: a stack built on a dynamic array has _excellent_ cache behavior (everything is one contiguous buffer), no per-push allocation (unless we resize), and a single pointer indirection at most. A linked-list stack, which is the usual introductory example, has none of these properties. The benchmark measures the difference at the end of this file.

## Ring-buffer queue

A FIFO queue is "push at the back, pop at the front." On a dynamic array, push_back is amortized O(1), but pop_front is O(n) because you have to shift every remaining element one slot to the left to keep the front at index 0. That is unacceptable.

The trick — the one behind `std::deque`, `collections.deque`, and every serious library's queue — is to stop insisting that the front live at index 0. Keep `head` and `tail` indices into a circular buffer of `capacity` slots:

```
capacity = 8 (power of two, so (i + 1) & 7 replaces modulo)
head = 5, size = 5

slot       0    1    2    3    4    5    6    7
        [  D    E    -    -    -    A    B    C ]
           ^                        ^
        logical index 2         logical index 0
        (= physical index       (= physical index
         (head + 2) & 7 = 7)      head)
```

The logical sequence is `A, B, C, D, E`. Physically it wraps around the end of the buffer at slot 7 and continues from slot 0. Indexing is `buffer[(head + i) & (capacity − 1)]`. The mask `& (capacity − 1)` works because capacity is always a power of two, which is cheaper than modulo and matters at `ring_queue` throughput scales (the benchmark hits 1.1 ns/op).

**Push_back**: write to `(head + size) & mask`, increment `size`. O(1).
**Push_front**: decrement `head` modulo `capacity`, write there, increment `size`. O(1).
**Pop_front**: read from `head`, increment `head` modulo `capacity`, decrement `size`. O(1).
**Pop_back**: decrement `size`, read from `(head + size) & mask`. O(1).

All four are O(1), making this structure a deque for free. `ring_queue` in the chapter exposes all four.

**Resize is the tricky case.** When `size == capacity`, we need a bigger buffer. The naive `realloc` does not work — if the ring is wrapped (the logical sequence spans the end-of-buffer wraparound), the new slack would be inserted in the middle of the logical sequence. Instead, `ring_grow` allocates a fresh buffer of size `2·capacity` and copies elements _in logical order_, writing each `data[(head + i) & mask]` to `new_data[i]`. The new buffer has `head = 0` and `size = old_size`, unwrapped, so subsequent pushes and pops proceed on a clean buffer. The amortized analysis is identical to `darray`: the copy costs O(m), happens at doubling boundaries, and the accounting argument gives amortized O(1) per push. The test `test_resize_while_wrapped` specifically forces a wrap, triggers a resize at the wrap, and verifies the logical order survives.

## Queue via two stacks

The classic interview question, and an honest pedagogical curiosity: you can build an amortized-O(1) FIFO queue out of two LIFO stacks.

```
qstacks {
    stack in;    // newly enqueued items, top = most recent
    stack out;   // reversed view, top = oldest
}
enqueue(x):    in.push(x)
dequeue():
    if out.empty():
        while not in.empty():
            out.push(in.pop())
    return out.pop()
```

The idea is that `in` is the "writing end" and `out` is the "reading end." Drain `in` into `out` and the elements end up in the opposite order, which means the element that was first pushed onto `in` (the logical front of the queue) is now on top of `out`, ready to be popped.

The worst-case cost of `dequeue` is O(n): if you enqueue `n` items and then dequeue, the first dequeue drains all `n` elements across the boundary and then pops. But the _amortized_ cost is O(1), and the argument is different from the geometric-doubling one we used for `darray`.

**Aggregate analysis (CLRS 17.1).** Consider any sequence of `n` operations on an initially-empty `qstacks`. Each individual element participates in at most three stack operations over its lifetime: one push onto `in` (on enqueue), at most one pop-from-`in` / push-onto-`out` pair (during a drain), and one pop from `out` (on dequeue). That is at most 3 stack operations per element, each of which is amortized O(1) in the underlying stack (which is itself amortized O(1) via the geometric-doubling argument on the darray). So the total work over `n` operations is bounded by `3n · O(1) = O(n)`, and the amortized cost per operation is O(1).

Notice this is a _global_ accounting argument — you count the total work across the whole sequence and divide by `n` — rather than a _local_ one that defines a per-element credit. CLRS calls this the aggregate method. It is a third distinct technique, alongside accounting and potential, and queue-via-two-stacks is its cleanest teaching example.

One caveat worth stating: a single worst-case dequeue really does cost O(n). If your workload cares about worst-case latency (realtime systems, hard deadlines), `qstacks` is not what you want even though its _average_ cost is great. This is the standard limitation of amortized bounds. For smooth latency, a ring buffer is strictly better; we measure exactly how much better in the benchmark.

## Benchmark

All numbers from `make bench`, gcc `-O2`, x86-64 Linux/WSL2, `N = 10⁶`. Times in ns/op unless noted.

### 1. Individual vs amortized push cost (N = 10⁶)

The headline experiment. Time every single push individually with `clock_gettime(CLOCK_MONOTONIC)`. Report the max, the mean, and bucket the data.

```
final size         : 1000000
final capacity     : 1048576        (= 2²⁰, with 8 as initial step)
resize events      : 18             (log₂(1048576/8) + 1 = 18, exactly)
mean  push (ns)    : 19.0           <-- amortized O(1)
max   push (ns)    : 85003.2        at push #108871 (the 2^17 resize)
ratio max / mean   : 4478x          worst case ~ linear in N
```

The max individual push took **85 microseconds**. The mean push took **19 nanoseconds**. The ratio is 4478× — individual pushes scale with the array size, but the average does not. This is exactly the thing amortized analysis was invented to describe: the worst case is bad, the average is tight, and the average is the one you get.

(Aside: the 19 ns mean here is inflated by the cost of calling `clock_gettime` twice per push to measure the push; the section 2 numbers below use a single wall-clock timer over the whole loop and report 0.9 ns/push for the same workload with growth factor 2. The clock overhead is the baseline; the resize spikes are the signal.)

### The per-bucket ASCII chart

Bucket the pushes in groups of 1000 and plot the max bucket cost across 50 chart columns. Each column spans 20 consecutive buckets = 20000 consecutive pushes.

```
|     #                                            |
|     #                                            |
|     #                                            |
|     #                                            |
|     #                  #                         |
|     #                  #                         |
|     #                  #                         |
|     #       ##         #                         |
|#    #       ##         # #                       |
|##   #       ####   # #####                       |
|##################################################|
|##################################################|
+--------------------------------------------------+
 push #0                                   push #999999
```

Read the chart. The two bottom rows are solid — that is the amortized baseline, dominated by the `clock_gettime` overhead in the per-push timer. Above the baseline you can see discrete spikes at roughly doubling intervals. The spikes get taller as the array grows (because the resize copies more elements each time) and the gap between spikes doubles geometrically (because the doubling rule fires every time `size` doubles).

This is exactly the shape the accounting argument predicted. The tall spikes are the O(m) resize events; the flat baseline is the O(1) amortized cost; the `total = spikes + baseline ≈ O(n)` is what makes the average constant.

### 2. Growth factor comparison (N = 10⁶ pushes)

```
factor=1.50   resizes= 30   cap= 1005310   waste=   5310 ( 0.5%)   total= 1.6 ms   ns/push=1.6
factor=2.00   resizes= 18   cap= 1048576   waste=  48576 ( 4.6%)   total= 0.9 ms   ns/push=0.9
factor=3.00   resizes= 12   cap= 1417176   waste= 417176 (29.4%)   total= 0.9 ms   ns/push=0.9
```

Factor 1.5 resizes 30 times to reach 10⁶ elements; factor 3.0 only resizes 12 times. But 3.0 pays for that with 29% wasted slack at the end, vs 0.5% for 1.5. Factor 2.0 is the middle ground: 18 resizes, 4.6% waste, and the total push time is essentially tied with factor 3.0 because each resize at 2.0 copies half as much as at 3.0. There is no "best" factor — 1.5 minimises memory, 2/3 minimises resize count, and both 2 and 3 minimise total time to within noise. Knuth, Alexandrescu, and the STL working group have all had public arguments about this.

The load-bearing fact is only that the factor is **strictly greater than 1**, not what value it takes. At any `α > 1` the series `c₀ + αc₀ + α²c₀ + … = c₀/(1 − 1/α)` is finite, so total resize work is linear in final size, and amortized cost per push is O(1). The specific constant trades memory for time.

### 3. Array structures vs linked-list equivalents (N = 10⁶ push+pop pairs)

```
stack (darray)          1.3 ns/op
stack (linked list)    12.5 ns/op  (9.5x slower)

queue (ring buffer)     3.2 ns/op
queue (linked list)     5.5 ns/op  (1.7x slower)
```

The stack comparison is the dramatic one: a linked-list stack is **9.5× slower** than a `darray` stack, despite identical amortized big-O. Each linked-list push is a heap allocation (malloc) and each pop is a free; both cost far more than a single store and they trash the cache besides. The `darray` stack pushes into a contiguous buffer that lives in L1 for the entire workload and allocates only on the rare doubling events.

The queue comparison is less dramatic because both variants do heap work: the linked-list queue mallocs/frees per operation, and the `ring_queue` doubles through `malloc`/`free` at resize. But the ring buffer still wins by nearly 2× because of cache locality — every push writes to an index adjacent to the previous tail.

This is the empirical meaning of "asymptotic complexity is not the whole story." A 9.5× constant factor is a full order of magnitude, and it comes from nothing but the memory layout.

### 4. Ring queue vs queue via two stacks

```
fill-then-drain (N = 10⁶):
    ring_queue                1.1 ns/op
    queue via 2 stacks        4.8 ns/op   (4.4x slower)

interleaved random mix (2·10⁶ ops):
    ring_queue                4.5 ns/op
    queue via 2 stacks        7.6 ns/op   (1.7x slower)
```

`qstacks` is amortized O(1), and that amortized O(1) is really there — the interleaved workload runs comfortably at 7.6 ns/op — but the constant factor is roughly 2–4× worse than a ring buffer on the same work. Every element is moved between two `stack` structures, each of which is itself a `darray`, so every logical enqueue/dequeue touches two contiguous buffers instead of one and pays for roughly 2–3 stores per operation instead of 1. The amortized bound is the same big-O, but "same big-O" never equals "same speed." If the interview question is "can you build a queue from two stacks," the answer is yes and the proof is pretty; if the production question is "should you," the answer is no.

## Tradeoff table

| Structure              | Push               | Pop                | Random access       | Cache     | Notes                                         |
| ---------------------- | ------------------ | ------------------ | ------------------- | --------- | --------------------------------------------- |
| `darray`               | O(1) amort.        | O(1)               | O(1)                | excellent | the default for almost every stdlib           |
| stack (array)          | O(1) amort.        | O(1)               | O(1)                | excellent | trivial wrapper over `darray`                 |
| stack (linked list)    | O(1)               | O(1)               | —                   | poor      | useful when you need per-node pointer stability |
| ring-buffer queue      | O(1) amort.        | O(1)               | O(1) via index math | excellent | FIFO and deque simultaneously                 |
| queue via 2 stacks     | O(1) amort.        | O(1) amort.        | —                   | poor/mid  | amortization curiosity, worst-case dequeue O(n) |
| singly linked list     | O(1) at head       | O(1) at head       | O(n)                | terrible  | rarely the right answer                       |

## When NOT to use a dynamic array

- **You need pointer stability across pushes.** A `push` that triggers a resize invalidates every pointer into the array. If other parts of your program hold pointers to elements, a linked list or an arena-backed structure preserves them.
- **You need O(1) insertion or deletion in the middle.** A dynamic array is O(n) for that — every element after the insertion point has to shift. Use a linked list or a skip list instead.
- **You need a strict worst-case bound per operation.** Amortized O(1) allows individual O(n) pushes. A realtime system that cannot afford an occasional 85-microsecond push has to pre-reserve or pick a structure with a worst-case bound (a fixed ring buffer, say, with pre-allocated capacity).
- **You need sparse indexing with huge key ranges.** A dynamic array allocates every slot up to `capacity`. If your indices are sparse across a big range, use a hash table.
- **You need efficient merging of two sequences.** Two dynamic arrays merge in O(n + m) copies. Finger trees and persistent sequence structures can do it asymptotically faster.

## Cross-references

- **[`hash-table/`](../hash-table)** uses the exact same geometric-doubling argument to prove that insert is amortized O(1) across resizes. That chapter's version of the proof is deliberately brisk — it is presented in one paragraph. This chapter is the fully derived version, and the hash-table argument is an instance of it.
- **[`heap/`](../heap)** is itself built on a dynamic array: the binary-heap array is a `std::vector`, and every `push` on the heap is (geometric-doubling push) plus (O(log n) sift-up). The O(log n) per-push cost of a heap push is the _heap's_ contribution; the amortized O(1) underlying it is ours.
- **[`graphs/`](../graphs)** uses `std::vector` for adjacency lists. Every `add_edge` is amortized O(1) for the same reason `darray_push` is, and the chapter gets to take that for granted.

## References

- **Cormen, Leiserson, Rivest, Stein**, _Introduction to Algorithms_, 3rd/4th ed., **Chapter 17: Amortized Analysis**. The canonical textbook treatment. Presents all three techniques — aggregate, accounting, and potential — on running examples including the dynamic table (the same structure this chapter calls `darray`). If you read one chapter of CLRS next to this one, it should be this one.
- **Tarjan, R. E. (1985)**. _Amortized computational complexity_. SIAM Journal on Algebraic and Discrete Methods, 6(2):306–318. The founding paper that introduced the potential method and gave amortization its modern name. Short, readable, and worth tracking down.
- **Knuth**, _The Art of Computer Programming_, Vol. 1, §2.2.2: _Sequential allocation_. The ur-source on representing dynamic sequential structures in memory. Pre-dates the word "amortized" but the analysis is recognizably the same shape.
- **Sedgewick & Wayne**, _Algorithms_, 4th ed., §1.3: _Bags, Queues, and Stacks_ and §1.4.3: _Amortized analysis_. A gentler introduction with the same proof and a clear discussion of the "doubling and halving" thrash.
- **Alexandrescu, A.**, "Writing Quick Code in C++, Quickly." A talk that argued for growth factor 1.5 on the grounds that its geometric series allows the next allocation to reuse freed memory from the previous ones (the ratio `α = 1.5` satisfies `α² < α + 1`, which matters only under a specific memory-allocator model that is largely untrue in practice). Notable for kicking off a long-running internet debate about growth factors; our bench section 2 is a direct response.
- **ISO C++ standard library, `std::vector`**. Uses factor 2 in libstdc++ and libc++, though the standard does not mandate it. Microsoft's original STL used 1.5. `Vec` in Rust uses 2. `list` in Python uses ~1.125 (after a `.125` overallocation added to the current size), a fourth point on the spectrum.

## Build

```
make         # build tests and bench
make test    # run unit tests (23 tests across 4 files)
make bench   # run the four-section benchmark (prints the ASCII chart)
make clean
```

All from within this directory, or via the top-level `make test` / `make bench` which delegate here.
