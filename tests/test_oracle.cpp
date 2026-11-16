#include <algorithm>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "../oracle/oracle.hpp"
#include "../app/protocol.hpp"

static int failures = 0;
#define CHECK(cond)                                                     \
    do                                                                  \
    {                                                                   \
        if (!(cond))                                                    \
        {                                                               \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                 \
        }                                                               \
    } while (0)

void test_naive_toposort()
{
    // 0 -> 1 -> 2
    int n = 3;
    std::vector<std::vector<bo::NodeId>> out(n), in(n);
    out[0].push_back(1);
    in[1].push_back(0);
    out[1].push_back(2);
    in[2].push_back(1);

    std::vector<bo::NodeId> order;
    CHECK(bo::naive_topological_sort(n, out, in, order));
    CHECK(bo::validate_topological_order(n, out, order));

    // Add back-edge 2 -> 0 => Cycle
    out[2].push_back(0);
    in[0].push_back(2);
    CHECK(!bo::naive_topological_sort(n, out, in, order));
}

void test_cycle_validator()
{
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

void test_oracle_graph_operations()
{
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
    std::vector<bo::NodeId> cp = g->criticalPath();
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

void test_boundary_queries_and_reset()
{
    auto g = bo::make_oracle();
    CHECK(g->criticalLen() == 0);
    CHECK(g->criticalPath().empty());
    CHECK(g->top_k_critical(0).empty());
    for (int i = 0; i < 3; ++i)
        CHECK(g->addTask(0) == i);
    CHECK(g->addEdge(0, 1) == bo::status::Ok);
    CHECK(g->addEdge(1, 2) == bo::status::Ok);
    CHECK(g->criticalLen() == 0);
    CHECK(!g->criticalPath().empty());
    CHECK(g->checkInvariants(nullptr));
    CHECK(g->top_k_critical(-1).empty());
    CHECK(g->top_k_critical(0).empty());
    CHECK(g->top_k_critical(10).size() == 3);
    auto order = g->topo_order(), path = g->criticalPath();
    auto top = g->top_k_critical(3);
    g->counters() = {1, 2, 3, 4, 5};
    g->reset();
    CHECK(g->noTasks() == 3 && g->noEdges() == 2);
    CHECK(g->topo_order() == order && g->criticalPath() == path);
    CHECK(g->top_k_critical(3) == top);
    for (int i = 0; i < 3; ++i)
        CHECK(g->earliestFinish(i) == 0);
    CHECK(g->criticalLen() == 0 && g->checkInvariants(nullptr));
    const auto &c = g->counters();
    CHECK(c.v_visited == 0 && c.edge_scan == 0 && c.v_reordered == 0 &&
          c.cp_v_updated == 0 && c.heap_ops == 0);
}

void test_cycle_edge_cases()
{
    std::vector<std::vector<bo::NodeId>> out(7);
    out[0] = {1};
    out[1] = {2}; // First component is acyclic.
    out[3] = {4};
    out[4] = {5};
    out[5] = {3};
    std::vector<bo::NodeId> cycle;
    CHECK(bo::extract_simple_cycle(7, out, cycle));
    CHECK(bo::validate_simple_cycle(7, out, cycle));
    CHECK(!bo::validate_simple_cycle(7, out, {3, 4, 5, 3, 4, 5, 3}));
    CHECK(!bo::validate_simple_cycle(7, out, {3, 4, 99, 3}));
    CHECK(!bo::validate_simple_cycle(7, out, {3, -1, 3}));
    CHECK(!bo::validate_simple_cycle(-1, out, {}));
    CHECK(!bo::validate_simple_cycle(8, out, {3, 4, 5, 3}));
    out[5].clear();
    CHECK(!bo::extract_simple_cycle(7, out, cycle));
    CHECK(cycle.empty());
    out[6] = {6};
    CHECK(bo::extract_simple_cycle(7, out, cycle));
    CHECK(cycle == std::vector<bo::NodeId>({6, 6}));
    CHECK(bo::validate_simple_cycle(7, out, cycle));
    // A converging DAG contains edges to finished (black) vertices, not cycles.
    out = {{1, 2}, {3}, {3}, {}};
    CHECK(!bo::extract_simple_cycle(4, out, cycle));
    CHECK(bo::validate_topological_order(4, out, {0, 2, 1, 3}));
    CHECK(!bo::validate_topological_order(4, out, {0, 1, 1, 3}));
    CHECK(!bo::validate_topological_order(4, out, {3, 2, 1, 0}));
    out[0].push_back(99);
    CHECK(!bo::validate_topological_order(4, out, {0, 1, 2, 3}));
    CHECK(!bo::extract_simple_cycle(4, out, cycle));
}

void test_all_four_vertex_graphs()
{
    // Include self-loops and disconnected components. Independently compare
    // DFS back-edge detection with the required linear-scan removal oracle.
    constexpr int n = 4;
    for (unsigned mask = 0; mask < (1u << (n * n)); ++mask)
    {
        std::vector<std::vector<bo::NodeId>> out(n), in(n);
        for (int u = 0; u < n; ++u)
            for (int v = 0; v < n; ++v)
            {
                if (mask & (1u << (u * n + v)))
                {
                    out[u].push_back(v);
                    in[v].push_back(u);
                }
            }
        std::vector<bo::NodeId> order, cycle;
        bool dag = bo::naive_topological_sort(n, out, in, order);
        bool cyclic = bo::extract_simple_cycle(n, out, cycle);
        CHECK(dag != cyclic);
        if (cyclic)
            CHECK(bo::validate_simple_cycle(n, out, cycle));
        else
            CHECK(cycle.empty() && bo::validate_topological_order(n, out, order));
    }
}

void test_duration_updates_and_rejections()
{
    auto g = bo::make_oracle();
    CHECK(g->addTask(-1) == -1);
    for (bo::Weight w : {0, 8, 3, 0})
        g->addTask(w);
    for (auto edge : {std::pair<int, int>{0, 1}, {0, 2}, {1, 3}, {2, 3}})
        CHECK(g->addEdge(edge.first, edge.second) == bo::status::Ok);
    CHECK(g->earliestFinish(3) == 8);
    CHECK(g->setDuration(1, 1) == bo::status::Ok);
    CHECK(g->earliestFinish(3) == 3 && g->criticalLen() == 3);
    CHECK(g->criticalPath() == std::vector<bo::NodeId>({0, 2, 3}));
    CHECK(g->removeEdge(2, 3) == bo::status::Ok);
    CHECK(g->earliestFinish(3) == 1 && g->criticalLen() == 3);
    const auto order = g->topo_order(), path = g->criticalPath();
    const int edges = g->noEdges();
    CHECK(g->addEdge(-1, -1) == bo::status::Invalid);
    CHECK(g->addEdge(4, 4) == bo::status::Invalid);
    CHECK(g->addEdge(0, 0) == bo::status::Cycle);
    CHECK(g->addEdge(0, 1) == bo::status::Duplicate);
    CHECK(g->addEdge(3, 0) == bo::status::Cycle);
    CHECK(g->removeEdge(2, 3) == bo::status::Invalid);
    CHECK(g->setDuration(1, -1) == bo::status::Invalid);
    CHECK(g->addTask(-9) == -1);
    CHECK(g->topo_order() == order && g->criticalPath() == path);
    CHECK(g->noTasks() == 4 && g->noEdges() == edges);
    CHECK(g->earliestFinish(-1) == -1 && g->earliestFinish(4) == -1);
    CHECK(g->checkInvariants(nullptr));

    auto large = bo::make_oracle();
    const auto maximum = std::numeric_limits<bo::Weight>::max();
    large->addTask(maximum - 7);
    large->addTask(7);
    CHECK(large->addEdge(0, 1) == bo::status::Ok);
    CHECK(large->earliestFinish(1) == maximum && large->criticalLen() == maximum);
    CHECK(large->checkInvariants(nullptr));
}

void test_malformed_and_empty_graphs()
{
    std::vector<std::vector<bo::NodeId>> out, in;
    std::vector<bo::NodeId> order{42}, cycle{42};
    CHECK(bo::naive_topological_sort(0, out, in, order) && order.empty());
    CHECK(bo::validate_topological_order(0, out, order));
    CHECK(!bo::extract_simple_cycle(0, out, cycle) && cycle.empty());
    CHECK(!bo::validate_simple_cycle(0, out, {}));
    CHECK(!bo::naive_topological_sort(-1, out, in, order));
    CHECK(!bo::validate_topological_order(-1, out, {}));
    CHECK(!bo::extract_simple_cycle(-1, out, cycle));
    CHECK(!bo::naive_topological_sort(1, out, in, order));
    out = {{1}, {}};
    CHECK(!bo::naive_topological_sort(2, out, in, order));
    CHECK(!bo::validate_topological_order(2, out, {0}));
    CHECK(!bo::validate_topological_order(2, out, {0, 2}));
    in = {{}, {0}};
    for (bo::NodeId invalid : {-1, 2}) {
        out[0] = {invalid};
        CHECK(!bo::naive_topological_sort(2, out, in, order));
        CHECK(!bo::validate_topological_order(2, out, {0, 1}));
        CHECK(!bo::extract_simple_cycle(2, out, cycle) && cycle.empty());
    }
}

void test_long_chain_cycle()
{
    // Only DFS is run at capacity: the quadratic removal oracle belongs on
    // small correctness graphs, not the 100,000-target capacity case.
    constexpr int n = 100000;
    std::vector<std::vector<bo::NodeId>> out(n);
    for (int v = 0; v + 1 < n; ++v) out[v].push_back(v + 1);
    std::vector<bo::NodeId> cycle{42};
    CHECK(!bo::extract_simple_cycle(n, out, cycle) && cycle.empty());
    out.back().push_back(n - 3);
    CHECK(bo::extract_simple_cycle(n, out, cycle));
    CHECK(bo::validate_simple_cycle(n, out, cycle));
    CHECK(cycle.size() == 4);
    for (bo::NodeId v : cycle) CHECK(v >= n - 3 && v < n);
}

void test_top_k_ties_and_path_validity()
{
    auto g = bo::make_oracle();
    const std::vector<bo::Weight> weights{4, 4, 0, 2, 3};
    const std::vector<std::vector<bo::NodeId>> out{{2}, {2}, {3}, {}, {}};
    for (auto w : weights) g->addTask(w);
    for (int u = 0; u < 5; ++u)
        for (auto v : out[u]) CHECK(g->addEdge(u, v) == bo::status::Ok);
    const std::vector<bo::Weight> expected_ef{4, 4, 4, 6, 3};
    const std::vector<bo::Weight> ranked{6, 4, 4, 4, 3};
    for (int v = 0; v < 5; ++v) CHECK(g->earliestFinish(v) == expected_ef[v]);
    for (int k : {-1, 0, 1, 3, 5, 8}) {
        auto ids = g->top_k_critical(k);
        CHECK(ids.size() == static_cast<size_t>(std::min(5, std::max(0, k))));
        std::vector<bool> seen(5, false);
        for (size_t i = 0; i < ids.size(); ++i) {
            auto v = ids[i];
            CHECK(v >= 0 && v < 5);
            if (v < 0 || v >= 5) continue;
            CHECK(!seen[v]);
            seen[v] = true;
            CHECK(i < ranked.size() && g->earliestFinish(v) == ranked[i]);
        }
    }
    auto path = g->criticalPath();
    CHECK(!path.empty());
    std::vector<bool> seen(5, false);
    bo::Weight sum = 0;
    for (size_t i = 0; i < path.size(); ++i) {
        auto v = path[i];
        CHECK(v >= 0 && v < 5);
        if (v < 0 || v >= 5) return;
        CHECK(!seen[v]);
        seen[v] = true;
        sum += weights[v];
        if (i == 0) CHECK(expected_ef[v] == weights[v]);
        else {
            auto previous = path[i - 1];
            CHECK(std::find(out[previous].begin(), out[previous].end(), v) != out[previous].end());
            CHECK(expected_ef[v] == expected_ef[previous] + weights[v]);
        }
    }
    CHECK(sum == 6 && g->criticalLen() == 6);
    if (!path.empty()) CHECK(expected_ef[path.back()] == 6);
}

void test_application_protocol()
{
    auto g = bo::make_oracle();
    for (const auto& entry : {
        std::pair<const char*, const char*>{"T 3", "OK"}, {"T 2", "OK"},
        {"T 4", "OK"}, {"E 0 1", "OK"}, {"E 1 2", "OK"},
        {"E 2 0", "CYCLE"}, {"E 0 1", "DUP"}, {"Q LEN", "LEN 9"},
        {"Q PATH", "PATH 0 1 2"}, {"Q ORDER", "ORDER 0 1 2"},
        {"Q EF 1", "EF 5"}, {"Q TOPK 2", "TOPK 2 1"},
        {"Q CHECK", "CHECK OK"}, {"W 1 0", "OK"}, {"Q LEN", "LEN 7"},
        {"D 1 2", "OK"}, {"Q LEN", "LEN 4"}, {"Q CHECK", "CHECK OK"}}) {
        const auto actual = bo::app::execute(*g, bo::app::parseLine(entry.first));
        if (actual != entry.second)
            std::printf("Protocol '%s': expected '%s', got '%s'\n", entry.first, entry.second, actual.c_str());
        CHECK(actual == entry.second);
    }
    const auto order = g->topo_order(), path = g->criticalPath();
    for (const char* line : {"T -1", "E 2147483648 0", "W 0 9223372036854775808",
                             "Q EF -1", "Q TOPK -1", "E 0 1 extra", "nonsense"}) {
        CHECK(bo::app::execute(*g, bo::app::parseLine(line)) == "BAD");
        CHECK(g->noTasks() == 3 && g->noEdges() == 1 && g->criticalLen() == 4);
        CHECK(g->topo_order() == order && g->criticalPath() == path);
    }
    CHECK(bo::app::execute(*g, bo::app::parseLine("# comment")).empty());
    CHECK(g->checkInvariants(nullptr));
}

int main()
{
    test_naive_toposort();
    test_cycle_validator();
    test_oracle_graph_operations();
    test_boundary_queries_and_reset();
    test_cycle_edge_cases();
    test_all_four_vertex_graphs();
    test_duration_updates_and_rejections();
    test_malformed_and_empty_graphs();
    test_long_chain_cycle();
    test_top_k_ties_and_path_validity();
    test_application_protocol();

    if (failures == 0)
    {
        std::printf("ALL ORACLE TESTS PASSED!\n");
        return 0;
    }
    else
    {
        std::printf("%d ORACLE CHECKS FAILED!\n", failures);
        return 1;
    }
}
