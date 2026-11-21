# Root build and maintained correctness tests (A, B and oracle).
.DEFAULT_GOAL := all
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
PROJECT_CPPFLAGS := -Iinclude -Iapp -DHAVE_STRUCT_A
BUILD_TMP := bin/tmp
export TMPDIR := $(abspath $(BUILD_TMP))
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
all: app bench real-bench adversary adversarial-bench
app: bin/run_ops bin/app
bin $(BUILD_TMP):
	mkdir -p $@
# Always rebuild so backend/compiler switches cannot reuse an incompatible binary.
bin/run_ops: app/main.cpp app/protocol.cpp $(BACKENDS) $(HEADERS) FORCE | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) app/main.cpp app/protocol.cpp $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o $@
bin/app: bin/run_ops
	cp $< $@
bench: | $(BUILD_TMP)
	$(MAKE) -C bench all
timing smoke: | $(BUILD_TMP)
	$(MAKE) -C bench $@
struct-b-test: | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/test_struct_b.cpp $(B_ENGINE) $(LDFLAGS) $(LDLIBS) -o bin/test_struct_b
	bin/test_struct_b
shared-test: | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/shared_storage.cpp $(LDFLAGS) $(LDLIBS) -o bin/check_shared
	bin/check_shared
critical-test: | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/shared_heap_cp.cpp src/critical/critical_path.cpp $(LDFLAGS) $(LDLIBS) -o bin/shared_heap_cp
	bin/shared_heap_cp
protocol-test: app
	python3 tests/protocol_smoke.py bin/run_ops
bin/test_oracle: tests/test_oracle.cpp oracle/oracle.cpp app/protocol.cpp $(HEADERS) FORCE | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/test_oracle.cpp oracle/oracle.cpp app/protocol.cpp $(LDFLAGS) $(LDLIBS) -o $@
oracle-test: bin/test_oracle
	bin/test_oracle
regression-test: | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/regression.cpp $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o bin/regression
	bin/regression
	bin/regression --check-reset
bin/difftest: tests/difftest.cpp $(BACKENDS) $(HEADERS) FORCE | bin $(BUILD_TMP)
	@test '$(WITH_B)' = 1 && test '$(WITH_ORACLE)' = 1 || { echo 'Full differential tests require WITH_B=1 WITH_ORACLE=1'; exit 1; }
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/difftest.cpp $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o $@
difftest: bin/difftest
	bin/difftest --ops $(OPS) --seed $(SEED)
	bin/difftest --ops $(OPS) --seed $(SEED) --mixed
verify-test: | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG tests/verify_cp.cpp src/critical/critical_path.cpp $(B_ENGINE) $(LDFLAGS) $(LDLIBS) -o bin/verify_cp
	bin/verify_cp
check: shared-test critical-test protocol-test struct-b-test oracle-test regression-test verify-test
integration-test: check difftest
# The removed historical W2 file is superseded by the maintained regression suite.
worker2-test: regression-test
# Current benchmark coverage is the existing smoke suite; old unit source was removed.
bench-test: smoke
test: integration-test bench-test
	@echo 'ALL ROOT TESTS PASSED'
SANITIZER ?= undefined
sanitize:
	$(MAKE) check difftest CXXFLAGS='-std=c++17 -O1 -g -Wall -Wextra -fsanitize=$(SANITIZER) -fno-sanitize-recover=all'
clean:
	$(MAKE) -C bench clean
FORCE:
.PHONY: verify-test all app bench timing smoke bench-test struct-b-test shared-test critical-test protocol-test check oracle-test integration-test difftest test sanitize clean FORCE

.PHONY: regression-test worker2-test

real-bench: | bin $(BUILD_TMP)
	$(CXX) -Iinclude $(CPPFLAGS) $(CXXFLAGS) bench/real_updates.cpp src/structA/struct_a.cpp src/structB/build_graph.cpp $(B_ENGINE) $(LDFLAGS) $(LDLIBS) -o bin/real_updates
.PHONY: real-bench

# Verified presentation and full engineering checks.
demo:
	bash scripts/demo.sh
verify:
	bash scripts/verify.sh
.PHONY: demo verify

# c2 checkpoint: source-only fresh-copy build and 100k differential acceptance.
c2:
	python3 scripts/check_c2.py
.PHONY: c2

adversary: bin/adversary bin/chain_satellite bin/diamond_graph
bin/adversary: adversary/generate.cpp adversary/workloads.hpp $(HEADERS) | bin $(BUILD_TMP)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@
bin/chain_satellite: adversary/chain_satellite.cpp adversary/workloads.hpp | bin $(BUILD_TMP)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@
bin/diamond_graph: adversary/diamond_graph.cpp | bin $(BUILD_TMP)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@
adversarial-bench: bin/adversarial_bench
bin/adversarial_bench: bench/adversarial.cpp bench/c3_workloads.hpp $(BACKENDS) $(HEADERS) | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) $< $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o $@
bin/adversary_required_test: tests/adversary_required.cpp adversary/workloads.hpp $(BACKENDS) $(HEADERS) | bin $(BUILD_TMP)
	$(CXX) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(CXXFLAGS) $< $(BACKENDS) $(LDFLAGS) $(LDLIBS) -o $@
adversary-test: app adversary bin/adversary_required_test
	python3 tests/adversary_test.py
	bin/adversary_required_test
test: adversary-test
c3:
	bash scripts/run_all.sh c3
figures:
	python3 scripts/plot_c3.py
.PHONY: adversary adversarial-bench adversary-test c3 figures
