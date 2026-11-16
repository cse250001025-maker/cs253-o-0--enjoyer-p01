CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
BIN      := ../bin
SOURCES  := bench_main.cpp ../src/structA/struct_a.cpp ../src/structB/build_graph.cpp \
            ../src/structB/graph_state.cpp ../src/structB/dfs.cpp ../src/structB/pearce_kelly.cpp
HEADERS  := $(wildcard *.hpp ../include/*.hpp ../src/structA/*.hpp ../src/structB/*.hpp)

all: $(BIN)/bench

$(BIN)/bench: $(SOURCES) $(HEADERS) Makefile
	@mkdir -p $(BIN)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

# Compatibility entry point. Both names measure the production instrumentation.
timing: $(BIN)/bench_timing
$(BIN)/bench_timing: $(BIN)/bench
	cp $< $@

test: smoke

sanitize:
	$(MAKE) -C .. sanitize
	$(MAKE) smoke

smoke: ../tests/smoke_bench.sh
	bash ../tests/smoke_bench.sh

clean:
	rm -rf $(BIN)

.PHONY: all timing test sanitize smoke clean

calibration: $(BIN)/calibration_features
$(BIN)/calibration_features: calibration_features.cpp $(filter-out bench_main.cpp,$(SOURCES)) $(HEADERS) Makefile
	@mkdir -p $(BIN)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) $(LDFLAGS) $(LDLIBS) -o $@

.PHONY: calibration
