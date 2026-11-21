// Check D5 movement counts and actual simple-cycle witnesses, including 100k vertices.
#include "../adversary/workloads.hpp"
#include "../src/structA/struct_a.hpp"
#include "../src/structB/structure_b_graph.hpp"
#include "../oracle/oracle.hpp"
#include <iostream>
#include <stdexcept>

void require(bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
}

void reordering(int k) {
    auto w = adversary::generate("chain_reorder", k);
    bo::StructureB b;
    // Match the CLI's append order and setup edge replay, not the bulk DFS order.
    for (int v = 0; v < w.initial.noVertices(); ++v) b.addTask(1);
    for (int u = 0; u < w.initial.noVertices(); ++u)
        for (int v : w.initial.outNeighbours(u))
            require(b.addEdge(u, v) == bo::status::Ok, "reorder setup failed");
    b.reset();
    for (auto edge : w.updates) {
        auto before = b.topo_order();
        auto old_count = b.counters().v_reordered;
        require(b.addEdge(edge.u, edge.v) == bo::status::Ok, "reorder insertion failed");
        auto after = b.topo_order();
        int moved = 0;
        for (std::size_t i = 0; i < before.size(); ++i) moved += before[i] != after[i];
        require(moved == k+1, "insertion did not move k+1 actual vertices");
        require(b.counters().v_reordered-old_count == static_cast<unsigned>(moved),
                "movement counter differs from observed positions");
        require(b.checkInvariants(nullptr), "invalid reordered graph");
    }
    std::cout << "REORDER k=" << k << ": all " << k << " insertions moved "
              << k+1 << " of " << 2*k << " vertices each\n";
}

void long_cycle(int lead_in) {
    auto w = adversary::generate("long_chain_cycle", lead_in);
    auto edge = w.updates.front();
    auto proposed = w.initial;
    require(proposed.addEdge(edge.u, edge.v) == bo::status::Ok, "cycle setup failed");
    std::vector<std::vector<bo::NodeId>> out(proposed.noVertices());
    for (int u = 0; u < proposed.noVertices(); ++u) out[u] = proposed.outNeighbours(u);
    auto check_cycle = [&](const std::vector<bo::NodeId>& cycle) {
        require(cycle.size() == 4, "cycle includes lead-in or omits a cycle vertex");
        require(bo::validate_simple_cycle(proposed.noVertices(), out, cycle), "invalid cycle witness");
        for (int v : cycle) require(v >= lead_in, "lead-in vertex reported in cycle");
    };
    bo::StructureA a(w.initial);
    bo::StructureB b(w.initial);
    for (bo::BuildGraph* g : std::vector<bo::BuildGraph*>{&a, &b}) {
        auto before = g->topo_order();
        auto length = g->criticalLen();
        require(g->addEdge(edge.u, edge.v) == bo::status::Cycle, "closing edge not rejected");
        require(g->topo_order() == before && g->noEdges() == w.initial.noEdges()
                && g->criticalLen() == length, "cycle rejection changed graph");
        require(g->checkInvariants(nullptr), "invalid graph after rejection");
    }
    check_cycle(a.lastCycleVertices());
    check_cycle(b.lastCycleVertices());
    std::vector<bo::NodeId> cycle, order;
    require(bo::extract_simple_cycle(proposed.noVertices(), out, cycle), "oracle missed cycle");
    check_cycle(cycle);
    bo::Counters count;
    require(!bo::dfs_order(proposed, order, cycle, count), "full DFS missed cycle");
    check_cycle(cycle);
    for (auto mode : {bo::KahnMode::Queue, bo::KahnMode::MinHeap}) {
        require(!bo::kahn_order(proposed, order, cycle, count, mode), "Kahn missed cycle");
        check_cycle(cycle);
    }
    std::cout << "CYCLE vertices=" << proposed.noVertices()
              << ": A, B, oracle, DFS and both Kahn modes reported only the 3 cycle vertices\n";
}

int main() {
    try {
        for (int k : {1, 2, 8, 64, 256}) reordering(k);
        for (int lead_in : {1, 8, 99997}) long_cycle(lead_in);
        std::cout << "REQUIRED ADVERSARY CHECKS PASSED\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
