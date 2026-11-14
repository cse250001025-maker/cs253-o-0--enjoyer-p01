#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "../oracle/oracle.hpp"

static int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

void test_naive_toposort() {
    // 0 -> 1 -> 2
    int n = 3;
    std::vector<std::vector<bo::NodeId>> out(n), in(n);
    out[0].push_back(1); in[1].push_back(0);
    out[1].push_back(2); in[2].push_back(1);

    std::vector<bo::NodeId> order;
    CHECK(bo::naive_topological_sort(n, out, in, order));
    CHECK(bo::validate_topological_order(n, out, order));

    // Add back-edge 2 -> 0 => Cycle
    out[2].push_back(0); in[0].push_back(2);
    CHECK(!bo::naive_topological_sort(n, out, in, order));
}

void test_cycle_validator() {
    int n = 5;
    std::vector<std::vector<bo::NodeId>> out(n);
    // Chain: 0 -> 1 -> 2 -> 3 -> 4
    out[0].push_back(1);
    out[1].push_back(2);
    out[2].push_back(3);
    out[3].push_back(4);
    // Back edge: 4 -> 2 (Cycle: 2 -> 3 -> 4 -> 2)
    out[4].push_back(2);

    std::string why;
    // Valid simple cycle
    std::vector<bo::NodeId> good_cycle = {2, 3, 4, 2};
    CHECK(bo::validate_simple_cycle(n, out, good_cycle, &why));

    // REJECT: Chain nodes included (0 -> 1 -> 2 -> 3 -> 4 -> 2)
    std::vector<bo::NodeId> bad_chain_cycle = {0, 1, 2, 3, 4, 2};
    CHECK(!bo::validate_simple_cycle(n, out, bad_chain_cycle, &why));

    // REJECT: Non-closed cycle
    std::vector<bo::NodeId> open_cycle = {2, 3, 4};
    CHECK(!bo::validate_simple_cycle(n, out, open_cycle, &why));

    // REJECT: Non-existent edge
    std::vector<bo::NodeId> fake_edge_cycle = {1, 4, 1};
    CHECK(!bo::validate_simple_cycle(n, out, fake_edge_cycle, &why));

    // Test extraction algorithm removes chain nodes
    std::vector<bo::NodeId> extracted;
    CHECK(bo::extract_simple_cycle(n, out, extracted));
    CHECK(bo::validate_simple_cycle(n, out, extracted));
    CHECK(extracted == good_cycle);
}

void test_oracle_graph_operations() {
    auto g = bo::make_oracle();
    CHECK(g->name() == std::string("oracle"));

    // Add tasks
    bo::NodeId t0 = g->addTask(5);
    bo::NodeId t1 = g->addTask(10);
    bo::NodeId t2 = g->addTask(7);
    CHECK(t0 == 0 && t1 == 1 && t2 == 2);
    CHECK(g->noTasks() == 3);

    // Precedence test: Self-loop must return Cycle
    CHECK(g->addEdge(0, 0) == bo::status::Cycle);

    // Add valid edges: 0 -> 1, 1 -> 2
    CHECK(g->addEdge(0, 1) == bo::status::Ok);
    CHECK(g->addEdge(1, 2) == bo::status::Ok);

    // Duplicate edge
    CHECK(g->addEdge(0, 1) == bo::status::Duplicate);

    // Edge creating cycle: 2 -> 0
    CHECK(g->addEdge(2, 0) == bo::status::Cycle);

    // Critical path check: 5 + 10 + 7 = 22
    CHECK(g->criticalLen() == 22);
    std::vector<bo::NodeId> cp = g->critical_path();
    std::vector<bo::NodeId> expected_cp = {0, 1, 2};
    CHECK(cp == expected_cp);

    // Invariant verification
    std::string why;
    CHECK(g->checkInvariants(&why));

    // Remove edge 0 -> 1
    CHECK(g->removeEdge(0, 1) == bo::status::Ok);
    CHECK(g->criticalLen() == 17); // 10 + 7
    CHECK(g->checkInvariants(&why));
}

int main() {
    test_naive_toposort();
    test_cycle_validator();
    test_oracle_graph_operations();

    if (failures == 0) {
        std::printf("ALL ORACLE TESTS PASSED!\n");
        return 0;
    } else {
        std::printf("%d ORACLE CHECKS FAILED!\n", failures);
        return 1;
    }
}
