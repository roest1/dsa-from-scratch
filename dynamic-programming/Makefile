PY ?= python3

.PHONY: all test bench clean

all: test

test:
	$(PY) -m unittest discover -s tests -v

bench:
	$(PY) bench/bench.py

clean:
	rm -rf src/__pycache__ tests/__pycache__ bench/__pycache__
