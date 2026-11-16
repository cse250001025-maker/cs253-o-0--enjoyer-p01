# Standalone W2 regression target; root Makefile ownership remains with W1.
# From the repository root: make -f tests/worker2.mk worker2-test
CXX ?= g++
W2_FLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
W2_SRC := src/structA/struct_a.cpp src/structB/build_graph.cpp \
          src/structB/dfs.cpp src/structB/graph_state.cpp src/structB/pearce_kelly.cpp
W2_HEADERS := $(wildcard include/*.hpp src/structA/*.hpp src/structB/*.hpp)

.PHONY: worker2-test
worker2-test: bin/test_worker2
	./bin/test_worker2

bin/test_worker2: tests/test_worker2.cpp $(W2_SRC) $(W2_HEADERS)
	@mkdir -p bin
	$(CXX) $(W2_FLAGS) tests/test_worker2.cpp $(W2_SRC) -o $@
