// Project regressions: actual simple cycles, long lead-ins, order repair and CP.
// Link with oracle and the B order engine. Define HAVE_STRUCT_A / HAVE_STRUCT_B
// when compatible BuildGraph factories are available; no stand-in is substituted.
#include "../oracle/oracle.hpp"
#ifdef HAVE_STRUCT_A
#include "../src/structA/struct_a.hpp"
#endif
#include "../src/structB/struct_b.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
using Factory = std::unique_ptr<bo::BuildGraph> (*)();
const std::vector<Factory> factories = {
    bo::make_oracle,
#ifdef HAVE_STRUCT_A
    bo::make_structA,
#endif
#ifdef HAVE_STRUCT_B
    bo::make_structB,
#endif
};
void check(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}
void long_chain_cycle() {
    constexpr int n = 100000;
    std::vector<std::vector<bo::NodeId>> out(n);
    bo::DiGraph graph;
    for (int i = 0; i < n; ++i) graph.addVertex(1);
    for (int i = 0; i + 1 < n; ++i) {
        out[i].push_back(i + 1);
        check(graph.addEdge(i, i + 1) == bo::status::Ok, "chain setup");
    }
    std::vector<bo::NodeId> cycle;
    check(!bo::extract_simple_cycle(n, out, cycle), "acyclic long chain reported a cycle");
    bo::Counters counters;
    bo::IncrementalTopo topo(graph, counters);
    check(topo.initialize(cycle), "B DFS initialization");
    check(bo::validate_topological_order(n, out, topo.order()), "B reverse finish order");
    auto before = topo.order();
    check(topo.addEdge(n - 1, n - 3, cycle) == bo::status::Cycle, "B missed closing cycle");
    check(topo.order() == before && graph.noEdges() == n - 1, "B cyclic insertion changed state");
    out[n - 1].push_back(n - 3); // Validate against the graph INCLUDING the rejected edge.
    check(cycle.size() == 4 && bo::validate_simple_cycle(n, out, cycle), "B included lead-in vertices");
    check(bo::extract_simple_cycle(n, out, cycle), "oracle DFS missed long-chain cycle");
    check(cycle.size() == 4 && bo::validate_simple_cycle(n, out, cycle), "oracle included lead-in vertices");
    graph.addEdge(n - 1, n - 3);
    check(!topo.initialize(cycle), "B full DFS missed back edge");
    check(cycle.size() == 4 && bo::validate_simple_cycle(n, out, cycle), "B DFS cycle trace invalid");
}
#ifdef HAVE_STRUCT_A
void kahn_cycle_trace() {
    bo::StructureA graph;
    constexpr int n = 32;
    std::vector<std::vector<bo::NodeId>> out(n);
    for (int i = 0; i < n; ++i) graph.addTask(1);
    for (int i = 0; i + 1 < n; ++i) {
        check(graph.addEdge(i, i + 1) == bo::status::Ok, "A chain setup");
        out[i].push_back(i + 1);
    }
    auto before = graph.topo_order();
    check(graph.addEdge(n - 1, n - 3) == bo::status::Cycle, "A missed cycle");
    out[n - 1].push_back(n - 3);
    std::istringstream trace(graph.lastCycle());
    std::vector<bo::NodeId> cycle;
    bo::NodeId v;
    std::string arrow;
    while (trace >> v) {
        cycle.push_back(v);
        if (!(trace >> arrow)) break;
        check(arrow == "->", "A cycle trace format");
    }
    check(cycle.size() == 4 && bo::validate_simple_cycle(n, out, cycle), "A cycle contains lead-in");
    check(graph.noEdges() == n - 1 && graph.topo_order() == before && graph.criticalLen() == n,
          "A failed-insert rollback");
}
void kahn_lexicographical_order() {
    auto g = bo::make_structA();
    for (int i = 0; i < 5; ++i) g->addTask(1);
    check(g->addEdge(3, 0) == bo::status::Ok && g->addEdge(4, 1) == bo::status::Ok, "Kahn setup");
    // Newly ready vertex 0 must precede vertex 4, which was already ready.
    check(g->topo_order() == std::vector<bo::NodeId>({2, 3, 0, 4, 1}), "A min-heap lexicographic order");
}
#endif
void incremental_reordering() {
    constexpr int n = 96;
    std::vector<std::unique_ptr<bo::BuildGraph>> graphs;
    for (auto factory : factories) graphs.push_back(factory());
    std::vector<std::vector<bo::NodeId>> out(n);
    bo::DiGraph graph;
    bo::Counters counters;
    bo::IncrementalTopo topo(graph, counters);
    std::vector<bo::NodeId> cycle;
    check(topo.initialize(cycle), "incremental initialization");
    for (int i = 0; i < n; ++i)
    {
        check(topo.addTask(1) == i, "B task ID");
        for (auto& g : graphs) check(g->addTask(1) == i, "task ID");
    }
    for (int i = n - 1; i > 0; --i) {
        auto before = topo.order();
        const auto old_reordered = counters.v_reordered;
        check(topo.addEdge(i, i - 1, cycle) == bo::status::Ok, "B reverse-chain insertion");
        out[i].push_back(i - 1);
        check(topo.validate() && bo::validate_topological_order(n, out, topo.order()), "B reverse-chain order");
        // The backward set grows by one each time. The whole suffix moves;
        // the preceding region must stay exactly where it was.
        check(counters.v_reordered - old_reordered == static_cast<unsigned>(n - i + 1),
              "B growing affected region");
        for (int j = 0; j < i - 1; ++j)
            check(topo.order()[j] == before[j], "B changed an unaffected position");
        for (auto& g : graphs) {
            check(g->addEdge(i, i - 1) == bo::status::Ok, "reverse-chain insertion");
            check(bo::validate_topological_order(n, out, g->topo_order()), std::string(g->name()) + " reorder");
            check(g->criticalLen() == n - i + 1, "chain critical length");
        }
    }
    auto before = topo.order();
    check(topo.addEdge(0, n - 1, cycle) == bo::status::Cycle, "B reverse-chain cycle rejection");
    check(topo.order() == before && graph.noEdges() == n - 1, "B reverse-chain rollback");
    auto proposed = out;
    proposed[0].push_back(n - 1);
    check(bo::validate_simple_cycle(n, proposed, cycle), "B reverse-chain cycle witness");
    for (auto& g : graphs) {
        auto before = g->topo_order();
        check(g->addEdge(0, n - 1) == bo::status::Cycle, "long reverse-chain cycle rejection");
        check(g->topo_order() == before && g->noEdges() == n - 1, "cycle rollback");
    }
}
void critical_path_relaxation() {
    for (auto factory : factories) {
        auto g = factory();
        for (bo::Weight w : {2, 9, 4, 3, 20}) g->addTask(w);
        for (auto edge : {std::pair<int,int>{0,1}, {0,2}, {1,3}, {2,3}})
            check(g->addEdge(edge.first, edge.second) == bo::status::Ok, "diamond setup");
        // Disconnected target 4 dominates. In the diamond the longest branch is 0->1->3.
        check(g->earliestFinish(3) == 14 && g->criticalLen() == 20, "longest-path relaxation");
        check(g->setDuration(4, 0) == bo::status::Ok && g->criticalLen() == 14, "disconnected decrease");
        check(g->setDuration(1, 1) == bo::status::Ok && g->earliestFinish(3) == 9, "predecessor decrease");
        check(g->removeEdge(2, 3) == bo::status::Ok && g->earliestFinish(3) == 6, "maximum-edge deletion");
        check(g->checkInvariants(nullptr), std::string(g->name()) + " CP invariants");
    }
}
void reset_contract() {
    int failures = 0;
    for (auto factory : factories) {
        auto g = factory();
        g->addTask(3); g->addTask(2); g->addEdge(0, 1);
        auto order = g->topo_order(), path = g->criticalPath(), top = g->top_k_critical(2);
        auto length = g->criticalLen();
        g->counters() = {1, 2, 3, 4, 5};
        g->reset();
        bool preserved = g->noTasks() == 2 && g->noEdges() == 1 &&
            g->topo_order() == order && g->criticalPath() == path && g->top_k_critical(2) == top &&
            g->criticalLen() == length && g->earliestFinish(0) == 3 && g->earliestFinish(1) == 5;
        const auto& c = g->counters();
        bool cleared = !(c.v_visited || c.edge_scan || c.v_reordered || c.cp_v_updated || c.heap_ops);
        if (!preserved || !cleared) ++failures;
        std::cout << (preserved && cleared ? "PASS" : "FAIL") << " reset contract " << g->name() << '\n';
    }
    check(failures == 0, "repository reset contract failures (not a project-statement requirement)");
}
}
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--check-reset") { reset_contract(); return 0; }
        if (argc != 1) { std::cerr << "usage: regression [--check-reset]\n"; return 2; }
        long_chain_cycle();
#ifdef HAVE_STRUCT_A
        kahn_cycle_trace();
        kahn_lexicographical_order();
#endif
        incremental_reordering();
        critical_path_relaxation();
        std::cout << "PASS project regressions: oracle, B order engine, 100000-target DFS/cycle\n";
#ifndef HAVE_STRUCT_A
        std::cout << "SKIP A adapter: enable HAVE_STRUCT_A after its interface is compatible\n";
#endif
#ifndef HAVE_STRUCT_B
        std::cout << "SKIP B BuildGraph adapter: enable HAVE_STRUCT_B when its factory is linked\n";
#endif
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL regression: " << e.what() << '\n'; return 3;
    }
}
