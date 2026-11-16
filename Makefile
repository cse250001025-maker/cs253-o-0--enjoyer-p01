# Top-level Makefile: thin wrapper so a fresh checkout builds and tests from the repository root.
#   make            build bin/run_ops, bin/app, and bin/bench
#   make app integration-test   build app and run structure/oracle/integration tests
#   make test       integration tests, benchmark sanitizer tests and runner smoke tests
#   make sanitize   unit tests and a tiny runner pass under ASan and UBSan separately (stand-in data, discarded)
#   make clean      remove bin/
.DEFAULT_GOAL := all
all: app
all sanitize smoke timing clean:
	$(MAKE) -C bench $@
test: integration-test
	$(MAKE) -C bench test smoke

CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
B_SOURCES := src/structB/graph_state.cpp src/structB/dfs.cpp src/structB/pearce_kelly.cpp
STRUCTURES := src/structA/struct_a.cpp src/structB/build_graph.cpp $(B_SOURCES) oracle/oracle.cpp
HEADERS := $(wildcard include/*.hpp src/structA/*.hpp src/structB/*.hpp oracle/*.hpp app/*.hpp bench/*.hpp)

app: bin/run_ops bin/app
bin:
	mkdir -p bin
bin/run_ops: app/main.cpp app/protocol.cpp $(STRUCTURES) $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) -DHAVE_ORACLE -Iinclude app/main.cpp app/protocol.cpp $(STRUCTURES) -o $@
bin/app: bin/run_ops
	cp $< $@
bin/test_struct_b: tests/test_struct_b.cpp $(B_SOURCES) $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) $< $(B_SOURCES) -o $@
bin/test_oracle: tests/test_oracle.cpp oracle/oracle.cpp $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) $< oracle/oracle.cpp -o $@
bin/test_integration: tests/test_integration.cpp app/protocol.cpp $(STRUCTURES) $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) -Iinclude $< app/protocol.cpp $(STRUCTURES) -o $@
integration-test: bin/test_struct_b bin/test_oracle bin/test_integration
	./bin/test_struct_b
	./bin/test_oracle
	./bin/test_integration
.PHONY: all app integration-test test sanitize smoke timing clean
