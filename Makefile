# dsa-from-scratch — top-level aggregator
#
# Delegates test / bench / clean to each entry's own Makefile.
# To add a new entry: create the directory with its own Makefile exposing
# `test`, `bench`, and `clean` targets, then append it to ENTRIES below.

ENTRIES := hash-table heap trie a-star sorting dynamic-programming trees graphs self-attention dynamic-arrays

.PHONY: all test bench clean $(ENTRIES)

all: test

test:
	@set -e; for dir in $(ENTRIES); do \
		echo "==> $$dir: test"; \
		$(MAKE) -C $$dir test; \
	done

bench:
	@set -e; for dir in $(ENTRIES); do \
		echo "==> $$dir: bench"; \
		$(MAKE) -C $$dir bench; \
	done

clean:
	@for dir in $(ENTRIES); do \
		echo "==> $$dir: clean"; \
		$(MAKE) -C $$dir clean; \
	done
