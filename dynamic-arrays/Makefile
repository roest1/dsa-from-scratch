CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -Wpedantic -std=c11
LDFLAGS ?=

BUILD := build
INC   := -Isrc -Itests

OBJS := $(BUILD)/darray.o $(BUILD)/stack.o $(BUILD)/ring_queue.o \
        $(BUILD)/queue_via_stacks.o

TEST_BINS := $(BUILD)/test_darray $(BUILD)/test_stack \
             $(BUILD)/test_ring_queue $(BUILD)/test_qstacks
BENCH_BIN := $(BUILD)/bench

.PHONY: all test bench clean

all: $(TEST_BINS) $(BENCH_BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/darray.o: src/darray.c src/darray.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/stack.o: src/stack.c src/stack.h src/darray.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/ring_queue.o: src/ring_queue.c src/ring_queue.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/queue_via_stacks.o: src/queue_via_stacks.c src/queue_via_stacks.h src/stack.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/test_darray: tests/test_darray.c $(BUILD)/darray.o | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_darray.c $(BUILD)/darray.o -o $@ $(LDFLAGS)

$(BUILD)/test_stack: tests/test_stack.c $(BUILD)/stack.o $(BUILD)/darray.o | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_stack.c $(BUILD)/stack.o $(BUILD)/darray.o -o $@ $(LDFLAGS)

$(BUILD)/test_ring_queue: tests/test_ring_queue.c $(BUILD)/ring_queue.o | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_ring_queue.c $(BUILD)/ring_queue.o -o $@ $(LDFLAGS)

$(BUILD)/test_qstacks: tests/test_qstacks.c $(OBJS) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_qstacks.c $(OBJS) -o $@ $(LDFLAGS)

$(BENCH_BIN): bench/bench.c $(OBJS) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) bench/bench.c $(OBJS) -o $@ $(LDFLAGS)

test: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do \
		echo "  -> $$t"; \
		$$t; \
	done

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)
