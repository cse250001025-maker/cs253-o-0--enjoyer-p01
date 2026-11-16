// Small-graph correctness oracle; never use the O(V^2) oracle for capacity benchmarks.
// Default workload: dependency insertions. --mixed covers existing mutation APIs too.
#include "../oracle/oracle.hpp"
#include "../src/structB/struct_b.hpp"
#include <algorithm>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {
using namespace bo;
void check(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}
struct Operation {
    char kind;
    NodeId u = 0, v = 0;
    Weight weight = 0;
};
std::ostream& operator<<(std::ostream& out, const Operation& op) {
    out << op.kind;
    if (op.kind == 'T') return out << ' ' << op.weight;
    if (op.kind == 'W') return out << ' ' << op.u << ' ' << op.weight;
    return out << ' ' << op.u << ' ' << op.v;
}
struct Model {
    std::vector<Weight> weights;
    std::vector<std::vector<NodeId>> out;
    bool valid(NodeId v) const { return v >= 0 && v < int(weights.size()); }
    bool edge(NodeId u, NodeId v) const {
        return valid(u) && valid(v) && std::find(out[u].begin(), out[u].end(), v) != out[u].end();
    }
    bool reaches(NodeId start, NodeId end) const {
        std::vector<bool> seen(weights.size());
        std::vector<NodeId> queue{start};
        seen[start] = true;
        for (size_t i = 0; i < queue.size(); ++i) {
            if (queue[i] == end) return true;
            for (auto v : out[queue[i]]) if (!seen[v]) { seen[v] = true; queue.push_back(v); }
        }
        return false;
    }
    int apply(const Operation& op) {
        if (op.kind == 'T') {
            if (op.weight < 0) return -1;
            weights.push_back(op.weight); out.emplace_back();
            return int(weights.size()) - 1;
        }
        if (!valid(op.u)) return int(status::Invalid);
        if (op.kind == 'W') {
            if (op.weight < 0) return int(status::Invalid);
            weights[op.u] = op.weight;
            return int(status::Ok);
        }
        if (!valid(op.v)) return int(status::Invalid);
        if (op.kind == 'D') {
            if (!edge(op.u, op.v)) return int(status::Invalid);
            auto& edges = out[op.u];
            edges.erase(std::find(edges.begin(), edges.end(), op.v));
            return int(status::Ok);
        }
        if (op.u == op.v) return int(status::Cycle);
        if (edge(op.u, op.v)) return int(status::Duplicate);
        if (reaches(op.v, op.u)) return int(status::Cycle);
        out[op.u].push_back(op.v);
        return int(status::Ok);
    }
};
struct Snapshot {
    int vertices, edges;
    Weight length;
    std::vector<NodeId> order, path, top;
    std::vector<Weight> ef;
    bool operator==(const Snapshot& b) const {
        return vertices == b.vertices && edges == b.edges && length == b.length &&
            order == b.order && path == b.path && top == b.top && ef == b.ef;
    }
};
// Test the existing B order engine without requiring its missing BuildGraph
// adapter. Only linked BuildGraphs are used for critical-path comparisons.
struct IncrementalCheck {
    DiGraph graph;
    Counters counters;
    IncrementalTopo topo{graph, counters};
    IncrementalCheck() {
        std::vector<NodeId> cycle;
        check(topo.initialize(cycle), "B initialization");
    }
    void apply(const Operation& op, int expected, const Model& model) {
        const auto before = topo.order();
        const auto old_reordered = counters.v_reordered;
        std::vector<NodeId> cycle;
        const int got = op.kind == 'T' ? topo.addTask(op.weight) :
            op.kind == 'E' ? int(topo.addEdge(op.u, op.v, cycle)) :
            op.kind == 'D' ? int(graph.removeEdge(op.u, op.v)) : int(graph.setWeight(op.u, op.weight));
        check(got == expected, "B status/task ID");
        bool rejected = op.kind == 'T' ? expected == -1 : expected != int(status::Ok);
        if (rejected) check(topo.order() == before, "B rejected operation changed order");
        if (op.kind == 'E' && expected == int(status::Cycle)) {
            auto proposed = model.out;
            proposed[op.u].push_back(op.v);
            check(validate_simple_cycle(int(model.weights.size()), proposed, cycle), "B simple cycle");
            check(cycle.front() == op.v && cycle[cycle.size() - 2] == op.u,
                  "B cycle omits proposed closing edge");
        } else check(cycle.empty(), "B stale cycle");
        if (op.kind == 'E' && expected == int(status::Ok)) {
            auto u = std::find(before.begin(), before.end(), op.u);
            auto v = std::find(before.begin(), before.end(), op.v);
            std::uint64_t moved = 0;
            for (size_t i = 0; i < before.size(); ++i) {
                if (before[i] == topo.order()[i]) continue;
                ++moved;
                check(u > v && i >= size_t(v - before.begin()) && i <= size_t(u - before.begin()),
                      "B moved vertex outside affected interval");
            }
            check(counters.v_reordered - old_reordered == moved, "B affected-region counter");
        }
        check(topo.validate() && validate_topological_order(int(model.weights.size()), model.out, topo.order()),
              "B incremental order violates full recomputation constraints");
        check(graph.noVertices() == int(model.weights.size()), "B vertex count");
        int edges = 0;
        for (NodeId u = 0; u < graph.noVertices(); ++u) {
            edges += int(model.out[u].size());
            check(graph.getWeight(u) == model.weights[u] && graph.outNeighbours(u) == model.out[u],
                  "B graph differs from model");
        }
        check(graph.noEdges() == edges, "B edge count");
    }
};
Snapshot snapshot(BuildGraph& g) {
    Snapshot s{g.noTasks(), g.noEdges(), g.criticalLen(), g.topo_order(),
               g.criticalPath(), g.top_k_critical(g.noTasks()), {}};
    for (int v = 0; v < s.vertices; ++v) s.ef.push_back(g.earliestFinish(v));
    return s;
}
void validate(BuildGraph& g, const Model& m, BuildGraph& oracle) {
    const int n = int(m.weights.size());
    int edges = 0;
    for (const auto& list : m.out) edges += int(list.size());
    check(g.noTasks() == n && g.noEdges() == edges, "task/edge counts");
    std::string why;
    check(validate_topological_order(n, m.out, g.topo_order(), &why), "invalid topological order");
    std::vector<Weight> ef(n), expected_start(n);
    for (int v = 0; v < n; ++v) {
        ef[v] = g.earliestFinish(v);
        check(ef[v] == oracle.earliestFinish(v), "EF differs from oracle");
    }
    // Check the defining recurrence independently, including the oracle itself.
    for (int u = 0; u < n; ++u)
        for (auto v : m.out[u]) expected_start[v] = std::max(expected_start[v], ef[u]);
    Weight length = 0;
    for (int v = 0; v < n; ++v) {
        check(expected_start[v] <= std::numeric_limits<Weight>::max() - m.weights[v],
              "test input exceeds int64 path-sum domain");
        check(ef[v] == expected_start[v] + m.weights[v], "EF recurrence");
        length = std::max(length, ef[v]);
    }
    check(g.earliestFinish(-1) == -1 && g.earliestFinish(n) == -1, "invalid EF query");
    check(g.criticalLen() == length && length == oracle.criticalLen(), "critical length");
    auto path = g.criticalPath();
    check(n == 0 ? path.empty() : !path.empty(), "critical-path cardinality");
    std::vector<bool> seen(n);
    Weight sum = 0;
    for (size_t i = 0; i < path.size(); ++i) {
        auto v = path[i];
        check(m.valid(v) && !seen[v], "critical-path invalid/repeated vertex");
        seen[v] = true;
        if (i) check(m.edge(path[i-1], v) && ef[v] == ef[path[i-1]] + m.weights[v], "path adjacency/EF");
        else check(ef[v] == m.weights[v], "path starts after time zero");
        sum += m.weights[v];
    }
    check(sum == length && (path.empty() || ef[path.back()] == length), "path weight/endpoint");
    auto sorted = ef;
    std::sort(sorted.begin(), sorted.end(), std::greater<Weight>());
    for (int k : {-1, 0, 1, n / 2, n, n + 1}) {
        auto ids = g.top_k_critical(k);
        check(int(ids.size()) == std::min(n, std::max(0, k)), "top-k size");
        std::fill(seen.begin(), seen.end(), false);
        for (size_t i = 0; i < ids.size(); ++i) {
            auto v = ids[i];
            check(m.valid(v) && !seen[v], "top-k invalid/repeated vertex");
            seen[v] = true;
            check(ef[v] == sorted[i], "top-k rank/EF");
        }
    }
    bool valid = g.checkInvariants(&why);
    check(valid, "implementation invariant: " + why);
}
std::uint64_t number(const std::string& text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("expected nonnegative integer: " + text);
    try { return std::stoull(text); }
    catch (const std::out_of_range&) { throw std::invalid_argument("integer too large"); }
}
}
int main(int argc, char** argv) {
    std::uint64_t count = 100000, seed = 20260928;
    int vertices = 24;
    bool mixed = false;
    std::string replay;
    try {
        for (int i = 1; i < argc; ++i) {
            std::string flag = argv[i];
            if (flag == "--mixed") { mixed = true; continue; }
            if (flag == "--help") {
                std::cout << "difftest [--ops N] [--seed N] [--vertices 0..256] [--mixed] [--replay FILE]\n";
                return 0;
            }
            if (i + 1 == argc) throw std::invalid_argument("missing value for " + flag);
            std::string value = argv[++i];
            if (flag == "--ops") count = number(value);
            else if (flag == "--seed") seed = number(value);
            else if (flag == "--vertices") {
                auto n = number(value);
                if (n > 256) throw std::invalid_argument("quadratic oracle: use at most 256 vertices");
                vertices = int(n);
            } else if (flag == "--replay") replay = value;
            else throw std::invalid_argument("unknown option: " + flag);
        }
        Model model;
        auto oracle = make_oracle();
        std::vector<std::unique_ptr<BuildGraph>> backends;
#ifdef HAVE_STRUCT_A
        backends.push_back(make_structA());
#endif
#ifdef HAVE_STRUCT_B
        backends.push_back(make_structB());
#endif
        std::vector<BuildGraph*> graphs{oracle.get()};
        for (auto& backend : backends) graphs.push_back(backend.get());
        IncrementalCheck incremental;
        std::vector<Operation> prefix;
        auto execute = [&](const Operation& op) {
            prefix.push_back(op);
            try {
                int expected = model.apply(op);
                // Oracle first, so all comparisons use its current full recomputation.
                for (auto* g : graphs) {
                    try {
                        bool rejected = op.kind == 'T' ? expected == -1 : expected != int(status::Ok);
                        Snapshot before{};
                        if (rejected) before = snapshot(*g);
                        int got = op.kind == 'T' ? g->addTask(op.weight) :
                            op.kind == 'E' ? int(g->addEdge(op.u, op.v)) :
                            op.kind == 'D' ? int(g->removeEdge(op.u, op.v)) : int(g->setDuration(op.u, op.weight));
                        check(got == expected, "status/task ID");
                        if (rejected) check(snapshot(*g) == before, "rejected operation changed state");
                        validate(*g, model, *oracle);
                    } catch (const std::exception& e) {
                        throw std::runtime_error(std::string(g->name()) + ": " + e.what());
                    }
                }
                incremental.apply(op, expected, model);
            } catch (const std::exception& e) {
                std::cerr << "FAIL seed=" << seed << " operation=" << prefix.size() - 1
                          << " [" << op << "]: " << e.what() << "\n# Replay prefix begins\n";
                for (const auto& line : prefix) std::cerr << line << '\n';
                std::cerr << "# Replay prefix ends\n";
                throw;
            }
        };
        for (auto* g : graphs) validate(*g, model, *oracle);
        if (!replay.empty()) {
            std::ifstream in(replay);
            check(bool(in), "cannot open replay");
            std::string line;
            while (std::getline(in, line)) {
                auto comment = line.find('#');
                if (comment != std::string::npos) line.resize(comment);
                std::istringstream row(line);
                Operation op{};
                if (!(row >> op.kind)) continue;
                bool ok = false;
                if (op.kind == 'T') ok = bool(row >> op.weight);
                if (op.kind == 'E' || op.kind == 'D') ok = bool(row >> op.u >> op.v);
                if (op.kind == 'W') ok = bool(row >> op.u >> op.weight);
                std::string extra;
                check(ok && !(row >> extra), "invalid replay line: " + line);
                execute(op);
            }
            check(!in.bad(), "replay read failed");
        } else {
            std::mt19937_64 rng(seed);
            for (int v = 0; v < vertices; ++v)
                execute({'T',0,0,v == 0 ? 3000000000LL : Weight(rng() % 10)});
            for (std::uint64_t i = 0; i < count; ++i) {
                NodeId u = NodeId(rng() % (vertices + 2)) - 1;
                NodeId v = NodeId(rng() % (vertices + 2)) - 1;
                int choice = mixed ? int(rng() % 3) : 0;
                execute({choice == 0 ? 'E' : choice == 1 ? 'D' : 'W', u, v, Weight(rng() % 31) - 1});
            }
        }
        std::cout << "PASS seed=" << seed << " operations=" << prefix.size()
                  << " backends=oracle";
        for (auto& backend : backends) std::cout << ',' << backend->name();
        std::cout
                  << " mode=" << (replay.empty() ? (mixed ? "mixed" : "insertions") : "replay")
                  << "; B incremental order engine checked\n";
        return 0;
    } catch (const std::invalid_argument& e) {
        std::cerr << "USAGE: " << e.what() << '\n'; return 2;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n'; return 3;
    }
}
