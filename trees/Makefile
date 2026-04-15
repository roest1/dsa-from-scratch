CXX      ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -std=c++17
LDFLAGS  ?=

BUILD := build
INC   := -Isrc

TEST_BIN  := $(BUILD)/test_trees
BENCH_BIN := $(BUILD)/bench

HEADERS := src/bst.hpp src/avl.hpp

.PHONY: all test bench clean

all: $(TEST_BIN) $(BENCH_BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(TEST_BIN): tests/test_trees.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INC) tests/test_trees.cpp -o $@ $(LDFLAGS)

$(BENCH_BIN): bench/bench.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INC) bench/bench.cpp -o $@ $(LDFLAGS)

test: $(TEST_BIN)
	@echo "  -> $(TEST_BIN)"
	@$(TEST_BIN)

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)
