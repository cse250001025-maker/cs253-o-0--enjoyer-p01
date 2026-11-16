# Legacy stand-in runner: all/timing/smoke. Never use its CSVs as production data.
# test runs the maintained smoke suite; historical test_bench.cpp was removed.
# sanitize invokes production correctness sanitizers at the root, then legacy smoke.
# Actual production update benchmark: make real-bench at the root.
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
BIN      := ../bin

all: $(BIN)/bench

$(BIN)/bench: bench_main.cpp $(wildcard *.hpp)
	@mkdir -p $(BIN)
	$(CXX) $(CXXFLAGS) -DNDEBUG -o $@ bench_main.cpp

timing: $(BIN)/bench_timing
$(BIN)/bench_timing: bench_main.cpp $(wildcard *.hpp)
	@mkdir -p $(BIN)
	$(CXX) $(CXXFLAGS) -DNDEBUG -DBENCH_NO_COUNTERS -o $@ bench_main.cpp

# The historical unit source was removed; current maintained coverage is smoke.
test: smoke

# Production correctness sanitizers live at the root; smoke uses legacy stand-ins.
sanitize:
	$(MAKE) -C .. sanitize
	$(MAKE) smoke

smoke: ../tests/smoke_bench.sh
	bash ../tests/smoke_bench.sh

clean:
	rm -rf $(BIN)

.PHONY: all timing test sanitize smoke clean
