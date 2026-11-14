# Top-level Makefile: thin wrapper so a fresh checkout builds and tests from the repository root.
#   make            build bin/bench
#   make test       unit tests (ASan+UBSan, counted and counter-free), then the runner smoke tests
#   make sanitize   unit tests and a tiny runner pass under ASan and UBSan separately (stand-in data, discarded)
#   make clean      remove bin/
.DEFAULT_GOAL := all
all sanitize smoke timing clean:
	$(MAKE) -C bench $@
test:
	$(MAKE) -C bench test smoke
.PHONY: all test sanitize smoke timing clean
