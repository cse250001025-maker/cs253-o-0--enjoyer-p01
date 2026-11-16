# W1 application + existing benchmark targets. Full integration requires owner handoffs.
.DEFAULT_GOAL := all
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
PROJECT_CPPFLAGS := -Iinclude -Iapp -include include/types.hpp
export TMPDIR := $(abspath bin/tmp)
WITH_B ?= 1
WITH_ORACLE ?= 1
OPS ?= 100000
SEED ?= 20260928
A_FACTORY := $(if $(wildcard src/structA/struct_a.cpp),src/structA/struct_a.cpp,app/structure_a_entry.cpp)
B_ENGINE := src/structB/graph_state.cpp src/structB/dfs.cpp src/structB/pearce_kelly.cpp
BACKENDS := $(A_FACTORY)
ifeq ($(WITH_B),1)
PROJECT_CPPFLAGS += -DHAVE_STRUCT_B
BACKENDS += src/structB/build_graph.cpp $(B_ENGINE)
endif
ifeq ($(WITH_ORACLE),1)
PROJECT_CPPFLAGS += -DHAVE_ORACLE
BACKENDS += oracle/oracle.cpp
endif
HEADERS := $(wildcard include/*.hpp app/*.hpp src/structA/*.hpp src/structB/*.hpp oracle/*.hpp)
all: app bench
app: bin/run_ops bin/app
bin $(TMPDIR):
	mkdir -p $@
# Always rebuild so backend/compiler switches cannot reuse an incompatible binary.
bin/run_ops: app/main.cpp app/protocol.cpp $(BACKENDS) $(HEADERS) FORCE | bin $(TMPDIR)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) app/main.cpp app/protocol.cpp $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o $@
bin/app: bin/run_ops
	cp $< $@
bench: | $(TMPDIR)
	$(MAKE) -C bench all
timing smoke: | $(TMPDIR)
	$(MAKE) -C bench $@
bench-test: | $(TMPDIR)
	$(MAKE) -C bench test smoke
struct-b-test: | bin $(TMPDIR)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/test_struct_b.cpp $(B_ENGINE) $(LDFLAGS) $(LDLIBS) -o bin/test_struct_b
	bin/test_struct_b
shared-test: | bin $(TMPDIR)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG app/check_shared.cpp $(LDFLAGS) $(LDLIBS) -o bin/check_shared
	bin/check_shared
protocol-test: app
	python3 app/check_protocol.py bin/run_ops
check: shared-test protocol-test struct-b-test
oracle-test: | bin $(TMPDIR)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/test_oracle.cpp oracle/oracle.cpp $(LDFLAGS) $(LDLIBS) -o bin/test_oracle
	bin/test_oracle
integration-test difftest: | bin $(TMPDIR)
	@test '$(WITH_B)' = 1 && test '$(WITH_ORACLE)' = 1 || { echo 'BLOCKED: full integration needs WITH_B=1 WITH_ORACLE=1 and reviewed W2/W3 adapters'; exit 1; }
	@test -f src/structB/build_graph.cpp || { echo 'BLOCKED: W2 B adapter missing'; exit 1; }
	@test -f tests/$(if $(filter difftest,$@),difftest,test_integration).cpp || { echo 'BLOCKED: W3 $@ harness missing'; exit 1; }
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/$(if $(filter difftest,$@),difftest,test_integration).cpp app/protocol.cpp $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o bin/$@
	bin/$@ $(if $(filter difftest,$@),--ops $(OPS) --seed $(SEED),)
# Preserve all test groups: missing full-integration prerequisites fail visibly.
test: worker2-test check bench-test oracle-test integration-test difftest
sanitize: | $(TMPDIR)
	$(MAKE) check CXXFLAGS='-std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all'
	$(MAKE) -C bench sanitize
clean:
	$(MAKE) -C bench clean
FORCE:
.PHONY: all app bench timing smoke bench-test struct-b-test shared-test protocol-test check oracle-test integration-test difftest test sanitize clean FORCE

worker2-test: | bin $(TMPDIR)
	$(MAKE) -f tests/worker2.mk worker2-test W2_FLAGS='$(CXXFLAGS)'
.PHONY: worker2-test
