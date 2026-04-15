CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -Wpedantic -std=c11
LDFLAGS ?= -lm

BUILD   := build
INC     := -Isrc -Itests

OBJS := $(BUILD)/sort_common.o \
        $(BUILD)/insertion_sort.o \
        $(BUILD)/merge_sort.o \
        $(BUILD)/quick_sort.o

TEST_BIN  := $(BUILD)/test_sorts
BENCH_BIN := $(BUILD)/bench

.PHONY: all test bench clean

all: $(TEST_BIN) $(BENCH_BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/sort_common.o: src/sort_common.c src/sort_common.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/insertion_sort.o: src/insertion_sort.c src/insertion_sort.h src/sort_common.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/merge_sort.o: src/merge_sort.c src/merge_sort.h src/sort_common.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(BUILD)/quick_sort.o: src/quick_sort.c src/quick_sort.h src/insertion_sort.h src/sort_common.h | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(TEST_BIN): tests/test_sorts.c $(OBJS) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) tests/test_sorts.c $(OBJS) -o $@ $(LDFLAGS)

$(BENCH_BIN): bench/bench.c $(OBJS) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) bench/bench.c $(OBJS) -o $@ $(LDFLAGS)

test: $(TEST_BIN)
	@echo "  -> $(TEST_BIN)"
	@$(TEST_BIN)

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)
