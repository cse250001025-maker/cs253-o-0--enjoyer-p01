# bench/Makefile -- build the benchmark runner and the bench/ unit tests.
#   make -C bench          build ../bin/bench
#   make -C bench test     build and run ../tests/test_bench.cpp twice: with counters (ASan + UBSan)
#                          and with every counter compiled out (-DBENCH_NO_COUNTERS)
#   make -C bench timing   build ../bin/bench_timing with every counter compiled out
#   make -C bench sanitize ASan and UBSan separately, tests + tiny runner pass
#   make -C bench smoke    end-to-end runner checks on tiny inputs (../tests/smoke_bench.sh)
# The runners are built with -DNDEBUG so the debug asserts in the headers cost nothing while
# timing; the tests keep the asserts enabled.
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
BIN      := ../bin

all: $(BIN)/bench

$(BIN)/bench: bench_main.cpp $(wildcard *.hpp ../include/*heap.hpp)
	@mkdir -p $(BIN)
	$(CXX) $(CXXFLAGS) -DNDEBUG -o $@ bench_main.cpp

timing: $(BIN)/bench_timing
$(BIN)/bench_timing: bench_main.cpp $(wildcard *.hpp ../include/*heap.hpp)
	@mkdir -p $(BIN)
	$(CXX) $(CXXFLAGS) -DNDEBUG -DBENCH_NO_COUNTERS -o $@ bench_main.cpp

test: ../tests/test_bench.cpp $(wildcard *.hpp ../include/*heap.hpp)
	@mkdir -p $(BIN)
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -Wall -Wextra -o $(BIN)/test_bench ../tests/test_bench.cpp
	$(BIN)/test_bench
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -Wall -Wextra -DBENCH_NO_COUNTERS -o $(BIN)/test_bench_nocounters ../tests/test_bench.cpp
	$(BIN)/test_bench_nocounters

# Separate ASan and UBSan passes (-fno-sanitize-recover: any report is a hard failure). The runner
# pass uses tiny inputs; its output goes to a temp dir that is deleted. It is STAND-IN data, not a result.
sanitize:
	@mkdir -p $(BIN)
	@for s in address undefined; do \
	  echo "== $$s: unit tests"; \
	  $(CXX) -std=c++17 -O1 -g -fsanitize=$$s -fno-sanitize-recover=all -Wall -Wextra -o $(BIN)/test_$$s ../tests/test_bench.cpp || exit 1; \
	  $(BIN)/test_$$s || exit 1; \
	  echo "== $$s: runner (tiny stand-in run)"; \
	  $(CXX) -std=c++17 -O1 -g -fsanitize=$$s -fno-sanitize-recover=all -Wall -Wextra -o $(BIN)/bench_$$s bench_main.cpp || exit 1; \
	  d=$$(mktemp -d); \
	  $(BIN)/bench_$$s --exp all --n 300 --sizes 50,100 --reps 2 --inserts 20 --full-every 5 --seed 7 --out $$d >/dev/null; r=$$?; \
	  rm -rf $$d; [ $$r -eq 0 ] || exit 1; echo "$$s clean"; \
	done

smoke: ../tests/smoke_bench.sh
	../tests/smoke_bench.sh

clean:
	rm -rf $(BIN)

.PHONY: all timing test sanitize smoke clean
