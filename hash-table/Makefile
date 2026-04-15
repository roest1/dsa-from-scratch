CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -Wpedantic -std=c11
LDFLAGS ?=

BUILD   := build
INC     := -Isrc -Itests

OBJ_CHAIN := $(BUILD)/ht_chaining.o
OBJ_OA    := $(BUILD)/ht_open_addr.o

TEST_BINS := $(BUILD)/test_chaining $(BUILD)/test_open_addr
BENCH_BIN := $(BUILD)/bench

.PHONY: all test bench clean

all: $(TEST_BINS) $(BENCH_BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/ht_chaining.o: src/ht_chaining.c src/ht_chaining.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/ht_open_addr.o: src/ht_open_addr.c src/ht_open_addr.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/test_chaining: tests/test_chaining.c $(OBJ_CHAIN) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_chaining.c $(OBJ_CHAIN) -o $@ $(LDFLAGS)

$(BUILD)/test_open_addr: tests/test_open_addr.c $(OBJ_OA) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_open_addr.c $(OBJ_OA) -o $@ $(LDFLAGS)

$(BENCH_BIN): bench/bench.c $(OBJ_CHAIN) $(OBJ_OA) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) bench/bench.c $(OBJ_CHAIN) $(OBJ_OA) -o $@ $(LDFLAGS)

test: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do \
		echo "  -> $$t"; \
		$$t; \
	done

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)
