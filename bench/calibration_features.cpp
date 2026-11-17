// Replay Task 4 work counts, then run crossed-size/density calibration samples.
#include "backend.hpp"
#include "gen.hpp"

#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

namespace {
using bench::Backend;
using bench::Graph;
using bench::Timer;

using Row = std::map<std::string, std::string>;

std::vector<std::string> fields(const std::string& line) {
    std::stringstream stream(line);
    std::vector<std::string> result;
    std::string value;
    while (std::getline(stream, value, ',')) result.push_back(value);
    return result;
}

template<class Read>
void read_csv(const std::string& path, Read read) {
    std::ifstream input(path);
    std::string line;
    if (!std::getline(input, line)) throw std::runtime_error("empty or missing input: " + path);
    const auto names = fields(line);
    while (std::getline(input, line)) {
        const auto values = fields(line);
        if (values.size() != names.size()) throw std::runtime_error("malformed CSV: " + path);
        Row row;
        for (std::size_t i = 0; i < names.size(); ++i) row.emplace(names[i], values[i]);
        if (row.at("backend") != bench::kBackendName || row.at("counters_on") != "1")
            throw std::runtime_error("expected Task 4 production measurements");
        read(row);
    }
}

void require(bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
}

// Recover the exact occupancy before each pop and after each push, using the
// actual minimum-id Kahn order. The sum of log2 sizes bounds sift work.
double heap_work(const bo::DiGraph& graph, const std::vector<bo::NodeId>& order) {
    const int n = graph.noVertices();
    std::vector<int> indegree(n);
    int ready = 0;
    double work = 0;
    for (int v = 0; v < n; ++v) {
        indegree[v] = static_cast<int>(graph.inNeighbours(v).size());
        if (indegree[v] == 0) work += std::log2(++ready);
    }
    for (auto u : order) {
        require(ready > 0, "Kahn occupancy replay ran out of ready tasks");
        work += std::log2(ready--);
        for (auto v : graph.outNeighbours(u))
            if (--indegree[v] == 0) work += std::log2(++ready);
    }
    require(ready == 0, "unexpected final Kahn occupancy");
    return work;
}

void static_row(std::ostream& out, const char* source, const std::string& algo,
                uint64_t seed, double alpha, const bo::DiGraph& graph,
                int64_t task4_ns = -1) {
    auto kernel = bo::dfs_order;
    if (algo == "A_kahn_queue") kernel = bo::kahn_queue;
    if (algo == "A_kahn_heap") kernel = bo::kahn_heap;
    std::vector<bo::NodeId> order, cycle;
    bo::Counters count;
    require(kernel(graph, order, cycle, count), "static replay rejected the DAG");
    if (task4_ns < 0) {
        // Fresh result storage matches bin/bench.
        order = std::vector<bo::NodeId>{};
        cycle = std::vector<bo::NodeId>{};
        count = {};
        Timer timer;
        timer.start();
        const bool ok = kernel(graph, order, cycle, count);
        task4_ns = timer.stop_ns();
        require(ok, "timed static kernel rejected the DAG");
    }
    const double work = algo == "A_kahn_heap" ? heap_work(graph, order) : 0;
    out << source << ',' << seed << ',' << alpha << ',' << algo << ','
        << graph.noVertices() << ',' << graph.noEdges() << ',' << count.edge_scan << ','
        << work << ',' << task4_ns << '\n';
}

struct OrderWork {
    size_t degree;
    uint64_t vertices, edges;
};
struct CriticalWork {
    uint64_t vertices, edges, key_updates;
};

size_t lookup_degree(const bo::DiGraph& g, int u, int v) {
    return std::min(g.outNeighbours(u).size(), g.inNeighbours(v).size());
}

CriticalWork critical_work(const bo::Counters& before, const bo::Counters& after,
                           const OrderWork& order) {
    const auto p = after.cp_v_updated - before.cp_v_updated;
    const auto scans = after.edge_scan - before.edge_scan;
    const auto heap_ops = after.heap_ops - before.heap_ops;
    require(p > 0 && scans >= order.edges && heap_ops >= 2 * p &&
            after.v_visited - before.v_visited == p + order.vertices,
            "insertion counter replay differs from Task 4");
    return {p, scans - order.edges, heap_ops - 2 * p};
}

void update_row(std::ostream& out, const char* source, uint64_t seed, int n, int e,
                OrderWork order, CriticalWork cp, int64_t ao, int64_t ac,
                int64_t bo, int64_t bc) {
    out << source << ',' << seed << ',' << n << ',' << e << ',' << order.degree << ','
        << order.vertices << ',' << order.edges << ',' << cp.vertices << ',' << cp.edges
        << ',' << cp.key_updates << ',' << ao << ',' << ac << ',' << bo << ',' << bc << '\n';
}

void replay(const std::string& raw, std::ostream& static_out, std::ostream& update_out) {
    std::unique_ptr<bo::StructureB> b;
    bo::DiGraph graph;
    uint64_t last_seed = 0;
    int last_n = 0;
    double last_alpha = -1;
    read_csv(raw + "/skew.csv", [&](const Row& row) {
        const int n = std::stoi(row.at("n"));
        const auto seed = std::stoull(row.at("seed"));
        const double alpha = std::stod(row.at("alpha"));
        if (seed != last_seed || n != last_n || alpha != last_alpha) {
            graph = Backend::load(bench::skewed_dag(n, 4ULL * n, alpha, seed).g);
            last_seed = seed;
            last_n = n;
            last_alpha = alpha;
        }
        require(graph.noEdges() == std::stoi(row.at("m")), "static graph differs from Task 4");
        static_row(static_out, "task4", row.at("algo"), seed, alpha, graph,
                   std::stoll(row.at("time_ns")));
    });
    int expected_step = 0;
    read_csv(raw + "/incr.csv", [&](const Row& row) {
        const auto seed = std::stoull(row.at("seed"));
        const int n = std::stoi(row.at("n")), step = std::stoi(row.at("step"));
        const int u = std::stoi(row.at("u")), v = std::stoi(row.at("v"));
        if (step == 0) {
            graph = Backend::load(bench::random_dag(n, 4ULL * n, seed).g);
            b = std::make_unique<bo::StructureB>(graph);
            last_n = n;
            last_seed = seed;
            expected_step = 0;
        }
        require(b && n == last_n && seed == last_seed && step == expected_step++ &&
                graph.noEdges() == std::stoi(row.at("m0")) + step,
                "insertion stream differs from Task 4");
        const OrderWork order{lookup_degree(graph, u, v), std::stoull(row.at("affected_vertices")),
                              std::stoull(row.at("affected_edges"))};
        const auto before = b->counters();
        require(b->addEdge(u, v) == bo::status::Ok && graph.addEdge(u, v) == bo::status::Ok,
                "Task 4 insertion rejected on replay");
        const auto cp = critical_work(before, b->counters(), order);
        update_row(update_out, "task4", seed, n, graph.noEdges(), order, cp,
                   std::stoll(row.at("a_order_phase_ns")), std::stoll(row.at("a_critical_path_ns")),
                   std::stoll(row.at("b_order_phase_ns")), std::stoll(row.at("b_critical_path_ns")));
    });
}

void supplement(std::ostream& static_out, std::ostream& update_out) {
    for (int n : {2000, 8000, 32000}) {
        for (int density : {1, 4, 12}) {
            for (double alpha : {0.0, 1.5}) {
                for (uint64_t seed : {20261001, 20261002, 20261003}) {
                    auto input = bench::skewed_dag(n, static_cast<size_t>(density) * n, alpha, seed);
                    auto graph = Backend::load(input.g);
                    for (const char* algo : {"A_kahn_queue", "A_kahn_heap", "B_dfs"})
                        static_row(static_out, "sweep", algo, seed, alpha, graph);
                    bo::StructureA a(graph);
                    bo::StructureB b(graph), order_only(graph);
                    std::unordered_set<uint64_t> seen;
                    for (int u = 0; u < n; ++u)
                        for (int v : input.g.out[u]) seen.insert(bench::edge_key(u, v));
                    const auto labels = bench::label_from_rank(input.rank);
                    std::mt19937_64 rng(seed ^ 0x9e3779b97f4a7c15ULL);
                    for (int step = 0; step < 40; ++step) {
                        const auto [u, v] = bench::random_new_edge(input.rank, labels, seen, rng);
                        const auto before_order = order_only.counters();
                        require(Backend::orderOnly(order_only, u, v) == bo::status::Ok, "PK rejected sweep edge");
                        const auto after_order = order_only.counters();
                        const OrderWork order{lookup_degree(graph, u, v),
                            after_order.v_visited - before_order.v_visited,
                            after_order.edge_scan - before_order.edge_scan};
                        const auto before = b.counters();
                        const auto ta = Backend::completeUpdate(a, u, v);
                        const auto tb = Backend::completeUpdate(b, u, v);
                        require(ta.result == bo::status::Ok && tb.result == bo::status::Ok &&
                                graph.addEdge(u, v) == bo::status::Ok && a.criticalLen() == b.criticalLen(),
                                "production backends disagree in sweep");
                        const auto cp = critical_work(before, b.counters(), order);
                        update_row(update_out, "sweep", seed, n, graph.noEdges(), order, cp,
                                   ta.order_ns, ta.critical_path_ns, tb.order_ns, tb.critical_path_ns);
                    }
                }
            }
        }
    }
}
// With equal keys and ascending ids, the min-id tie rule gives the
// identity layout. Promoting the first leaf and then demoting it reverses
// the same path, so each update in the pair traverses exactly depth levels.
void calibrate_heap(const std::string& output) {
    std::ofstream out(output + "/indexed_heap.csv");
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out << "depth,n,rep,updates,total_ns\n";
    constexpr int pairs = 200000;
    for (int depth : {0, 3, 6, 9, 12, 15, 18}) {
        const bo::NodeId leaf = (1 << depth) - 1;
        const int n = leaf + 1;
        uint64_t operations = 0;
        bo::IndexedMaxHeap heap(n, &operations);
        for (bo::NodeId v = 0; v < n; ++v) heap.push(v, 0);
        for (int rep = 0; rep < 7; ++rep) {
            const auto before = operations;
            Timer timer;
            timer.start();
            for (int i = 0; i < pairs; ++i) {
                heap.update(leaf, 1);
                heap.update(leaf, 0);
            }
            const auto elapsed = timer.stop_ns();
            require(operations - before == 2 * pairs && heap.topId() == 0 &&
                    heap.checkInvariants(), "indexed heap calibration failed");
            out << depth << ',' << n << ',' << rep << ',' << 2 * pairs << ',' << elapsed << '\n';
        }
    }
    out.close();
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: calibration_features TASK4_RAW|--heap OUTPUT_DIR\n";
        return 2;
    }
    try {
        const std::string out = argv[2];
        if (std::string(argv[1]) == "--heap") {
            calibrate_heap(out);
            return 0;
        }
        std::ofstream stat(out + "/static_features.csv"), updates(out + "/update_features.csv");
        stat.exceptions(std::ios::badbit | std::ios::failbit);
        updates.exceptions(std::ios::badbit | std::ios::failbit);
        stat << "source,seed,alpha,algo,n,m,scans,heap_work,time_ns\n";
        updates << "source,seed,n,m,degree,k,e,p,s,u,a_order_ns,a_cp_ns,b_order_ns,b_cp_ns\n";
        replay(argv[1], stat, updates);
        supplement(stat, updates);
        stat.close();
        updates.close();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
