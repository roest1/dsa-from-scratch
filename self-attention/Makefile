PY ?= python3

.PHONY: all test bench clean

all: test

test:
	@$(PY) -c "import numpy" 2>/dev/null || \
	  (echo "ERROR: numpy is required. Install with: pip install numpy" && exit 1)
	$(PY) -m unittest discover -s tests -v

bench:
	@$(PY) -c "import numpy" 2>/dev/null || \
	  (echo "ERROR: numpy is required. Install with: pip install numpy" && exit 1)
	$(PY) bench/demo.py

clean:
	rm -rf src/__pycache__ tests/__pycache__ bench/__pycache__
