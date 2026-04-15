CXX      ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic -std=c++17
LDFLAGS  ?=

BUILD := build
INC   := -Isrc

TEST_BIN  := $(BUILD)/test_trie
BENCH_BIN := $(BUILD)/bench

.PHONY: all test bench clean

all: $(TEST_BIN) $(BENCH_BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(TEST_BIN): tests/test_trie.cpp src/trie.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INC) tests/test_trie.cpp -o $@ $(LDFLAGS)

$(BENCH_BIN): bench/bench.cpp src/trie.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INC) bench/bench.cpp -o $@ $(LDFLAGS)

test: $(TEST_BIN)
	@echo "  -> $(TEST_BIN)"
	@$(TEST_BIN)

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)
