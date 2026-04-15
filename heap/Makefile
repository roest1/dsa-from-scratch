CXX      ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -std=c++17
LDFLAGS  ?=

BUILD := build
INC   := -Isrc

TEST_BIN  := $(BUILD)/test_dary_heap
BENCH_BIN := $(BUILD)/bench

.PHONY: all test bench clean

all: $(TEST_BIN) $(BENCH_BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(TEST_BIN): tests/test_dary_heap.cpp src/dary_heap.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INC) tests/test_dary_heap.cpp -o $@ $(LDFLAGS)

$(BENCH_BIN): bench/bench.cpp src/dary_heap.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INC) bench/bench.cpp -o $@ $(LDFLAGS)

test: $(TEST_BIN)
	@echo "  -> $(TEST_BIN)"
	@$(TEST_BIN)

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)
