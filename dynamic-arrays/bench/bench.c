#define _POSIX_C_SOURCE 200809L

// Dynamic-array benchmark suite.
//
// The headline experiment is section 1: push N=10^6 integers onto a darray,
// time *every* push individually, and report both the maximum individual
// push time (O(n) on the big resize) and the mean (amortized O(1)). Then
// bucket pushes into groups of 1000 and print an ASCII chart of the per-
// bucket mean: the reader should see the flat baseline with periodic spikes
// at each geometric resize boundary, the spikes growing and the spacing
// doubling as the array grows. This is the "theory is directly visible"
// moment for amortized analysis.
//
// Sections 2-4 compare growth factors, compare array-backed structures
// against linked-list equivalents, and show that queue-via-two-stacks is
// amortized O(1) but with much worse constants than a ring buffer.

#include "darray.h"
#include "queue_via_stacks.h"
#include "ring_queue.h"
#include "stack.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static uint64_t xs_state = 0x9e3779b97f4a7c15ULL;
static uint64_t xs_next(void) {
    uint64_t x = xs_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return xs_state = x;
}

// ---- linked-list stack and queue for the cache comparison in section 3 ----

typedef struct ll_node {
    int             value;
    struct ll_node *next;
} ll_node;

typedef struct { ll_node *top; size_t n; } ll_stack;
static void ll_stack_push(ll_stack *s, int v) {
    ll_node *n = malloc(sizeof(*n));
    n->value = v; n->next = s->top; s->top = n; s->n++;
}
static int ll_stack_pop(ll_stack *s) {
    ll_node *n = s->top; int v = n->value; s->top = n->next; free(n); s->n--;
    return v;
}
static void ll_stack_free(ll_stack *s) {
    while (s->top) { ll_node *n = s->top->next; free(s->top); s->top = n; }
}

typedef struct { ll_node *head, *tail; size_t n; } ll_queue;
static void ll_queue_push(ll_queue *q, int v) {
    ll_node *n = malloc(sizeof(*n));
    n->value = v; n->next = NULL;
    if (q->tail) q->tail->next = n; else q->head = n;
    q->tail = n; q->n++;
}
static int ll_queue_pop(ll_queue *q) {
    ll_node *n = q->head; int v = n->value;
    q->head = n->next; if (!q->head) q->tail = NULL;
    free(n); q->n--;
    return v;
}
static void ll_queue_free(ll_queue *q) {
    while (q->head) { ll_node *n = q->head->next; free(q->head); q->head = n; }
}

// ------------------------ section 1: individual push cost ------------------

static void bench_individual_push(size_t N) {
    darray *a = darray_create();
    // Time every push individually with CLOCK_MONOTONIC. Storing N doubles
    // is ~8MB at N=10^6 — acceptable.
    double *times = malloc(N * sizeof(double));
    if (!times) { fprintf(stderr, "alloc failure\n"); exit(1); }

    for (size_t i = 0; i < N; i++) {
        double t0 = now_sec();
        darray_push(a, (int)i);
        double t1 = now_sec();
        times[i] = (t1 - t0) * 1e9;  // ns
    }

    double max = 0.0, sum = 0.0;
    size_t max_idx = 0;
    for (size_t i = 0; i < N; i++) {
        if (times[i] > max) { max = times[i]; max_idx = i; }
        sum += times[i];
    }
    double mean = sum / (double)N;

    printf("=== 1. individual vs amortized push cost (N=%zu) ===\n", N);
    printf("  final size         : %zu\n", darray_size(a));
    printf("  final capacity     : %zu\n", darray_capacity(a));
    printf("  resize events      : %zu\n", darray_num_resizes(a));
    printf("  mean  push (ns)    : %.1f   <-- amortized O(1)\n", mean);
    printf("  max   push (ns)    : %.1f   at push #%zu\n", max, max_idx);
    printf("  ratio max / mean   : %.0fx  (worst case ~ linear in N)\n",
           max / mean);

    // Bucketed ASCII chart of per-bucket mean push time. Bucket width is
    // 1000 pushes, so at N=10^6 there are 1000 buckets. We rescale to a
    // 50-wide axis by printing each 20-bucket group's max bucket mean.
    //
    // The chart plots *max* bucket time per 20-bucket column, not the mean,
    // so resize spikes show up even if they land in just one bucket.
    const size_t BUCKET = 1000;
    const size_t NBUCKETS = N / BUCKET;
    double *bucket = calloc(NBUCKETS, sizeof(double));
    for (size_t b = 0; b < NBUCKETS; b++) {
        double bsum = 0;
        for (size_t k = 0; k < BUCKET; k++) bsum += times[b * BUCKET + k];
        bucket[b] = bsum / (double)BUCKET;
    }

    const size_t COL_WIDTH = 50;
    size_t buckets_per_col = NBUCKETS / COL_WIDTH;
    if (buckets_per_col == 0) buckets_per_col = 1;

    double col_max[COL_WIDTH];
    double chart_max = 0.0;
    for (size_t c = 0; c < COL_WIDTH; c++) {
        double m = 0.0;
        for (size_t k = 0; k < buckets_per_col; k++) {
            size_t idx = c * buckets_per_col + k;
            if (idx < NBUCKETS && bucket[idx] > m) m = bucket[idx];
        }
        col_max[c] = m;
        if (m > chart_max) chart_max = m;
    }

    printf("\n  per-bucket (size %zu) mean-push time, log-height ASCII chart:\n",
           BUCKET);
    printf("  each column summarises %zu consecutive buckets (max of column)\n",
           buckets_per_col);
    printf("  y-axis is mean ns / push, scaled linearly to chart_max=%.0f ns\n\n",
           chart_max);

    const int HEIGHT = 12;
    char canvas[HEIGHT][COL_WIDTH + 1];
    for (int r = 0; r < HEIGHT; r++) {
        for (size_t c = 0; c < COL_WIDTH; c++) canvas[r][c] = ' ';
        canvas[r][COL_WIDTH] = '\0';
    }
    for (size_t c = 0; c < COL_WIDTH; c++) {
        int h = (int)((col_max[c] / chart_max) * (double)HEIGHT);
        if (h > HEIGHT) h = HEIGHT;
        for (int r = 0; r < h; r++) canvas[HEIGHT - 1 - r][c] = '#';
    }
    for (int r = 0; r < HEIGHT; r++) {
        printf("    |%s|\n", canvas[r]);
    }
    printf("    +");
    for (size_t c = 0; c < COL_WIDTH; c++) putchar('-');
    printf("+\n");
    printf("     push #0");
    for (size_t c = 0; c < COL_WIDTH - 15; c++) putchar(' ');
    printf("push #%zu\n", N - 1);
    printf("\n  reading the chart: the flat baseline is the amortized O(1) cost.\n");
    printf("  each tall bar is a resize event where capacity doubled — the bars\n");
    printf("  get taller as the array grows and the gap between bars doubles\n");
    printf("  geometrically, which is the doubling argument made visible.\n\n");

    free(bucket);
    free(times);
    darray_destroy(a);
}

// -------------------- section 2: growth factor comparison -----------------

static void bench_growth_factor(double factor, size_t N) {
    darray *a = darray_create();
    darray_set_growth_factor(a, factor);
    double t0 = now_sec();
    for (size_t i = 0; i < N; i++) darray_push(a, (int)i);
    double t1 = now_sec();
    double total_ns = (t1 - t0) * 1e9;
    size_t cap      = darray_capacity(a);
    size_t waste    = cap - darray_size(a);
    printf("  factor=%.2f   resizes=%3zu   cap=%8zu   waste=%7zu (%.1f%%)   "
           "total=%.1f ms   ns/push=%.1f\n",
           factor, darray_num_resizes(a), cap, waste,
           100.0 * (double)waste / (double)cap,
           total_ns / 1e6, total_ns / (double)N);
    darray_destroy(a);
}

// ------------------ section 3: stack / ring_queue throughput --------------

static void bench_stack_throughput(size_t N) {
    // Array-backed stack.
    stack *s = stack_create();
    double t0 = now_sec();
    for (size_t i = 0; i < N; i++) stack_push(s, (int)i);
    for (size_t i = 0; i < N; i++) (void)stack_pop(s);
    double t1 = now_sec();
    double per_op_arr = (t1 - t0) * 1e9 / (double)(2 * N);
    stack_destroy(s);

    // Linked-list stack.
    ll_stack ls = {0};
    double t2 = now_sec();
    for (size_t i = 0; i < N; i++) ll_stack_push(&ls, (int)i);
    for (size_t i = 0; i < N; i++) (void)ll_stack_pop(&ls);
    double t3 = now_sec();
    double per_op_ll = (t3 - t2) * 1e9 / (double)(2 * N);
    ll_stack_free(&ls);

    printf("  stack (darray)       %6.1f ns/op\n", per_op_arr);
    printf("  stack (linked list)  %6.1f ns/op  (%.1fx slower)\n",
           per_op_ll, per_op_ll / per_op_arr);
}

static void bench_queue_throughput(size_t N) {
    // Ring queue.
    ring_queue *rq = ring_queue_create();
    double t0 = now_sec();
    for (size_t i = 0; i < N; i++) ring_queue_push_back(rq, (int)i);
    for (size_t i = 0; i < N; i++) (void)ring_queue_pop_front(rq);
    double t1 = now_sec();
    double per_op_ring = (t1 - t0) * 1e9 / (double)(2 * N);
    ring_queue_destroy(rq);

    // Linked-list queue.
    ll_queue lq = {0};
    double t2 = now_sec();
    for (size_t i = 0; i < N; i++) ll_queue_push(&lq, (int)i);
    for (size_t i = 0; i < N; i++) (void)ll_queue_pop(&lq);
    double t3 = now_sec();
    double per_op_ll = (t3 - t2) * 1e9 / (double)(2 * N);
    ll_queue_free(&lq);

    printf("  queue (ring buffer)  %6.1f ns/op\n", per_op_ring);
    printf("  queue (linked list)  %6.1f ns/op  (%.1fx slower)\n",
           per_op_ll, per_op_ll / per_op_ring);
}

// --------------------- section 4: queue via two stacks --------------------

static void bench_qstacks_vs_ring(size_t N) {
    // Simple fill-then-drain workload.
    qstacks *qs = qstacks_create();
    double t0 = now_sec();
    for (size_t i = 0; i < N; i++) qstacks_enqueue(qs, (int)i);
    for (size_t i = 0; i < N; i++) (void)qstacks_dequeue(qs);
    double t1 = now_sec();
    double per_op_qs = (t1 - t0) * 1e9 / (double)(2 * N);
    qstacks_destroy(qs);

    ring_queue *rq = ring_queue_create();
    double t2 = now_sec();
    for (size_t i = 0; i < N; i++) ring_queue_push_back(rq, (int)i);
    for (size_t i = 0; i < N; i++) (void)ring_queue_pop_front(rq);
    double t3 = now_sec();
    double per_op_ring = (t3 - t2) * 1e9 / (double)(2 * N);
    ring_queue_destroy(rq);

    printf("  fill-then-drain (N=%zu):\n", N);
    printf("    ring_queue     %6.1f ns/op\n", per_op_ring);
    printf("    queue via 2 stacks %6.1f ns/op  (%.1fx slower — same big-O,\n"
           "                                     much worse constants)\n",
           per_op_qs, per_op_qs / per_op_ring);

    // Interleaved workload: a random mix of enqueue / dequeue, keeps both
    // structures active and hits the amortized path of qstacks repeatedly.
    xs_state = 0xA11CE;
    qs = qstacks_create();
    rq = ring_queue_create();
    size_t ops = 2 * N;
    double t4 = now_sec();
    size_t live = 0;
    for (size_t i = 0; i < ops; i++) {
        uint64_t r = xs_next();
        if (live == 0 || (r & 1)) {
            qstacks_enqueue(qs, (int)r);
            live++;
        } else {
            (void)qstacks_dequeue(qs);
            live--;
        }
    }
    double t5 = now_sec();
    double per_op_qs2 = (t5 - t4) * 1e9 / (double)ops;
    while (!qstacks_empty(qs)) (void)qstacks_dequeue(qs);
    qstacks_destroy(qs);

    xs_state = 0xA11CE;
    live = 0;
    double t6 = now_sec();
    for (size_t i = 0; i < ops; i++) {
        uint64_t r = xs_next();
        if (live == 0 || (r & 1)) {
            ring_queue_push_back(rq, (int)r);
            live++;
        } else {
            (void)ring_queue_pop_front(rq);
            live--;
        }
    }
    double t7 = now_sec();
    double per_op_ring2 = (t7 - t6) * 1e9 / (double)ops;
    while (!ring_queue_empty(rq)) (void)ring_queue_pop_front(rq);
    ring_queue_destroy(rq);

    printf("  interleaved random mix (%zu ops):\n", ops);
    printf("    ring_queue     %6.1f ns/op\n", per_op_ring2);
    printf("    queue via 2 stacks %6.1f ns/op  (%.1fx slower)\n",
           per_op_qs2, per_op_qs2 / per_op_ring2);
}

// ------------------------------- driver -----------------------------------

int main(int argc, char **argv) {
    size_t N = 1000000;
    if (argc > 1) N = (size_t)strtoull(argv[1], NULL, 10);

    printf("dynamic-arrays benchmark\n");
    printf("========================\n\n");

    bench_individual_push(N);

    printf("=== 2. growth factor comparison (N=%zu pushes each) ===\n", N);
    bench_growth_factor(1.5, N);
    bench_growth_factor(2.0, N);
    bench_growth_factor(3.0, N);
    printf("\n");

    printf("=== 3. stack and ring_queue vs linked-list equivalents ===\n");
    printf("  N=%zu push+pop pairs, measurements in ns per single operation\n\n",
           N);
    bench_stack_throughput(N);
    printf("\n");
    bench_queue_throughput(N);
    printf("\n");

    printf("=== 4. ring_queue vs queue via two stacks ===\n");
    bench_qstacks_vs_ring(N);
    printf("\n");

    printf("done.\n");
    return 0;
}
