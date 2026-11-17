// bench/bench_main.cpp -- benchmark runner.
//
//   bin/bench --exp skew|incr|all [--n N] [--sizes a,b,c] [--reps R] [--seed S]
//             [--inserts K] [--full-every F] [--out DIR]
//
// skew: time the production static ordering kernels as in-degree skew grows.
// incr: replay acyclic insertions for ordering-only and complete updates.
// Order-only timings include edge validation and storage. Complete timings split
// at the start of eager critical-path maintenance.
// Exit codes: 0 ok, 1 I/O error, 2 bad command line or parameter, 3 internal consistency failure.
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include "backend.hpp"
#include "csv_writer.hpp"
#include "gen.hpp"
#include "timer.hpp"

using namespace bench;

namespace {

// Task counts below 2 admit no edge; the upper bound keeps 4 * n edges comfortably in range.
constexpr long long kMinN = 2, kMaxN = 100000000;

struct Options {
    std::string exp = "all", out = "results/raw";
    int n = 100000, reps = 5, inserts = 1000, full_every = 1;
    std::vector<int> sizes = {1000, 10000, 100000};
    uint64_t seed = 20260928;
};

// Strict integer parsing: the whole string must be a decimal number within [lo, hi].
// (std::atoi accepted "abc" as 0 and "12x" as 12.)
long long parse_int(const std::string& what, const char* text, long long lo, long long hi) {
    errno = 0;
    char* end = nullptr;
    long long v = std::strtoll(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || errno == ERANGE || v < lo || v > hi)
        throw std::invalid_argument(what + " must be an integer in [" + std::to_string(lo) + ", " +
                                    std::to_string(hi) + "], got '" + text + "'");
    return v;
}

uint64_t parse_seed(const char* text) {
    // strtoull silently accepts a leading '-' (and wraps), so reject anything but digits.
    bool digits = text[0] != '\0';
    for (const char* c = text; *c; ++c) digits = digits && *c >= '0' && *c <= '9';
    errno = 0;
    char* end = nullptr;
    unsigned long long v = digits ? std::strtoull(text, &end, 10) : 0;
    if (!digits || errno == ERANGE) throw std::invalid_argument(std::string("--seed must be an unsigned 64-bit integer, got '") + text + "'");
    return v;
}

std::vector<int> parse_list(const char* text) {
    std::vector<int> v;
    std::stringstream ss(text);
    std::string tok;
    while (std::getline(ss, tok, ',')) v.push_back(static_cast<int>(parse_int("--sizes entry", tok.c_str(), kMinN, kMaxN)));
    if (v.empty()) throw std::invalid_argument("--sizes needs at least one size");
    return v;
}

void print_usage(std::FILE* f) {
    std::fprintf(f,
                 "usage: bench --exp skew|incr|all [--n N] [--sizes a,b,c] [--reps R] [--seed S]\n"
                 "             [--inserts K] [--full-every F] [--out DIR]\n");
}

// Returns false when --help was requested. Throws std::invalid_argument on a bad command line.
bool parse(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string key = argv[i];
        if (key == "--help" || key == "-h") return false;
        auto value = [&]() -> const char* {
            if (i + 1 >= argc) throw std::invalid_argument("option " + key + " needs a value");
            return argv[++i];
        };
        if (key == "--exp") o.exp = value();
        else if (key == "--out") o.out = value();
        else if (key == "--n") o.n = static_cast<int>(parse_int(key, value(), kMinN, kMaxN));
        else if (key == "--reps") o.reps = static_cast<int>(parse_int(key, value(), 1, 1000000));
        else if (key == "--inserts") o.inserts = static_cast<int>(parse_int(key, value(), 1, 100000000));
        else if (key == "--full-every") o.full_every = static_cast<int>(parse_int(key, value(), 1, 100000000));
        else if (key == "--sizes") o.sizes = parse_list(value());
        else if (key == "--seed") o.seed = parse_seed(value());
        else throw std::invalid_argument("unknown option: " + key);
    }
    if (o.exp != "skew" && o.exp != "incr" && o.exp != "all") throw std::invalid_argument("--exp must be skew, incr or all");
    return true;
}

// Consistency failures abort the run.
struct ConsistencyError : std::runtime_error {
    using std::runtime_error::runtime_error;
};
[[noreturn]] void fail(const std::string& msg) { throw ConsistencyError(msg); }

void require_valid_order(const Graph& input, const std::vector<bo::NodeId>& order) {
    const auto why = validate_order(input, order);
    if (!why.empty()) fail(why);
}

void exp_skew(const Options& o) {
    CsvWriter csv(o.out + "/skew.csv",
                  "seed,rep,n,m,alpha,max_indeg,algo,time_ns,vertices,edges_scanned,heap_ops,counters_on,backend");
    const double alphas[] = {0.0, 0.5, 1.0, 1.5, 2.0};
    const size_t m_target = 4 * static_cast<size_t>(o.n);
    for (double alpha : alphas) {
        for (int rep = 0; rep < o.reps; ++rep) {
            uint64_t seed = o.seed + rep;
            const Graph input = skewed_dag(o.n, m_target, alpha, seed).g;
            const bo::DiGraph graph = Backend::load(input);
            const int maxdeg = max_indegree(input);
            auto run = [&](const char* algo, auto kernel) {
                std::vector<bo::NodeId> order, cycle;
                bo::Counters count;
                if (!kernel(graph, order, cycle, count)) fail("ordering warm-up rejected a DAG");
                require_valid_order(input, order);
                // Use empty result vectors, as in production A's recomputation.
                order = std::vector<bo::NodeId>{};
                cycle = std::vector<bo::NodeId>{};
                count = {};
                Timer timer;
                timer.start();
                const bool ok = kernel(graph, order, cycle, count);
                const auto ns = timer.stop_ns();
                if (!ok || !cycle.empty()) fail("timed ordering rejected a DAG");
                require_valid_order(input, order);
                csv.row("%llu,%d,%d,%zu,%.2f,%d,%s,%lld,%llu,%llu,%llu,1,%s",
                        (unsigned long long)seed, rep, o.n, input.m, alpha, maxdeg, algo, (long long)ns,
                        (unsigned long long)count.v_visited, (unsigned long long)count.edge_scan,
                        (unsigned long long)count.heap_ops, kBackendName);
            };
            run("A_kahn_queue", bo::kahn_queue);
            run("A_kahn_heap", bo::kahn_heap);
            run("B_dfs", bo::dfs_order);
        }
        std::fprintf(stderr, "skew alpha=%.1f done\n", alpha);
    }
    csv.close();
}

template<class Structure>
int64_t order_insert(Structure& structure, int u, int v, bool sample) {
    Timer timer;
    if (sample) timer.start();
    const auto result = Backend::orderOnly(structure, u, v);
    const int64_t ns = sample ? timer.stop_ns() : -1;
    if (result != bo::status::Ok) fail("order-only update rejected an acyclic insertion");
    return ns;
}

template<class Structure>
TimedUpdate complete_insert(Structure& structure, int u, int v, bool sample) {
    const auto prior = structure.counters().cp_v_updated;
    TimedUpdate measured{bo::status::Invalid, -1, -1, -1};
    if (sample) measured = Backend::completeUpdate(structure, u, v);
    else measured.result = structure.addEdge(u, v);
    if (measured.result != bo::status::Ok) fail("complete update rejected an acyclic insertion");
    if (structure.counters().cp_v_updated <= prior)
        fail("successful update returned without critical-path maintenance");
    return measured;
}

template<class Structure>
void validate_final(Structure& complete, const Structure& ordering, const Graph& input) {
    std::string why;
    if (!complete.checkInvariants(&why)) fail(std::string(complete.name()) + ": " + why);
    if (complete.noEdges() != static_cast<int>(input.m)) fail("complete edge count mismatch");
    require_valid_order(input, Backend::order(ordering));
    if (Backend::order(ordering) != Backend::order(complete))
        fail("ordering-only and complete runs produced different orders");
}

// A measurements are sampled every --full-every steps. Both replicas still
// apply every insertion, so a sampled update always sees the same graph as B.
void exp_incr(const Options& o) {
    CsvWriter csv(o.out + "/incr.csv",
                  "seed,rep,n,m0,step,u,v,reordered,affected_vertices,affected_edges,"
                  "b_order_only_ns,a_order_only_ns,b_complete_ns,b_order_phase_ns,b_critical_path_ns,"
                  "a_complete_ns,a_order_phase_ns,a_critical_path_ns,counters_on,backend");
    for (int n : o.sizes) {
        for (int rep = 0; rep < o.reps; ++rep) {
            uint64_t seed = o.seed + rep;
            auto gr = random_dag(n, 4 * static_cast<size_t>(n), seed);
            Graph& input = gr.g;
            const size_t m0 = input.m;
            if (static_cast<uint64_t>(o.inserts) > max_dag_edges(n) - m0)
                throw std::invalid_argument("--inserts " + std::to_string(o.inserts) + " exceeds the " +
                                            std::to_string(max_dag_edges(n) - m0) +
                                            " acyclic edges still available for n=" + std::to_string(n));
            const auto label = label_from_rank(gr.rank);
            std::unordered_set<uint64_t> seen;
            seen.reserve(m0 + static_cast<size_t>(o.inserts));
            for (int u = 0; u < n; ++u)
                for (int v : input.out[u]) seen.insert(edge_key(u, v));

            const auto initial = Backend::load(input);
            bo::StructureA a_order(initial), a_complete(initial);
            bo::StructureB b_order(initial), b_complete(initial);
            b_order.reset();
            std::mt19937_64 rng(seed ^ 0x9e3779b97f4a7c15ULL);
            for (int step = 0; step < o.inserts; ++step) {
                const auto [u, v] = random_new_edge(gr.rank, label, seen, rng);
                const bool sample_a = step % o.full_every == 0;
                const auto before = b_order.counters();

                int64_t a_order_ns, b_order_ns;
                TimedUpdate a_update, b_update;
                // Alternate which metric and backend run first across repetitions.
                if (rep % 2 == 0) {
                    b_order_ns = order_insert(b_order, u, v, true);
                    a_order_ns = order_insert(a_order, u, v, sample_a);
                    b_update = complete_insert(b_complete, u, v, true);
                    a_update = complete_insert(a_complete, u, v, sample_a);
                } else {
                    a_update = complete_insert(a_complete, u, v, sample_a);
                    b_update = complete_insert(b_complete, u, v, true);
                    a_order_ns = order_insert(a_order, u, v, sample_a);
                    b_order_ns = order_insert(b_order, u, v, true);
                }

                const auto& after = b_order.counters();
                input.add_edge(u, v);
                if (a_complete.noEdges() != static_cast<int>(input.m) ||
                    b_complete.noEdges() != static_cast<int>(input.m) ||
                    a_complete.criticalLen() != b_complete.criticalLen())
                    fail("complete backends disagree after insertion");

                csv.row("%llu,%d,%d,%zu,%d,%d,%d,%d,%llu,%llu,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,1,%s",
                        (unsigned long long)seed, rep, n, m0, step, u, v, after.v_reordered != before.v_reordered,
                        (unsigned long long)(after.v_visited - before.v_visited),
                        (unsigned long long)(after.edge_scan - before.edge_scan),
                        (long long)b_order_ns, (long long)a_order_ns,
                        (long long)b_update.total_ns, (long long)b_update.order_ns, (long long)b_update.critical_path_ns,
                        (long long)a_update.total_ns, (long long)a_update.order_ns, (long long)a_update.critical_path_ns,
                        kBackendName);
            }
            validate_final(a_complete, a_order, input);
            validate_final(b_complete, b_order, input);
            for (int v = 0; v < n; ++v)
                if (a_complete.earliestFinish(v) != b_complete.earliestFinish(v))
                    fail("complete backends disagree on final earliest finish");
        }
        std::fprintf(stderr, "incr n=%d done\n", n);
    }
    csv.close();
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    try {
        if (!parse(argc, argv, o)) {
            print_usage(stdout);
            return 0;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        print_usage(stderr);
        return 2;
    }
    std::fprintf(stderr, "backend: %s | production counters on | timer overhead ~%lld ns per measurement\n",
                 kBackendName, (long long)timer_overhead_ns());
    try {
        if (o.exp == "skew" || o.exp == "all") exp_skew(o);
        if (o.exp == "incr" || o.exp == "all") exp_incr(o);
    } catch (const std::invalid_argument& e) {  // parameter that is only invalid once n is known
        std::fprintf(stderr, "error: %s\n", e.what());
        return 2;
    } catch (const ConsistencyError& e) {
        std::fprintf(stderr, "consistency failure: %s\n", e.what());
        return 3;
    } catch (const std::runtime_error& e) {  // CsvWriter I/O errors
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "internal error: %s\n", e.what());
        return 3;
    }
    return 0;
}
