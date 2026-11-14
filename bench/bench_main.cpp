// bench/bench_main.cpp -- benchmark runner.
//
//   bin/bench --exp skew|incr|all [--n N] [--sizes a,b,c] [--reps R] [--seed S]
//             [--inserts K] [--full-every F] [--out DIR]
//
// skew : Structure A (queue, heap) vs Structure B (DFS) + critical path as in-degree skew grows.
// incr : incremental maintenance vs full recomputation per inserted edge as the graph grows;
//        the affected-region size is recorded for every insertion.
// Every row records the seed that generated its graph, the backend that was measured and whether
// counters were compiled in. One CSV file per experiment.
//
// Backend: the algorithms are called through backend.hpp, which currently holds STAND-INS (not
// the teammates' structures). Rows are tagged with bench::kBackendName; do not commit or quote
// results produced with the stand-ins.
//
// Timing notes (see also the documentation of each experiment):
//   * every timed region includes the cost of one empty Timer start/stop pair, printed at startup;
//   * counters are reset after a discarded warm-up run, so one row counts one execution;
//   * the critical-path row times only the forward and backward passes: the order is validated
//     once, outside the timed region (it includes the allocation of the result vectors).
// Exit codes: 0 ok, 1 I/O error, 2 bad command line or parameter, 3 internal consistency failure.
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include "backend.hpp"
#include "counters.hpp"
#include "critical_path.hpp"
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
    if (text[0] && text[std::strlen(text)-1] == ',') throw std::invalid_argument("--sizes has a trailing empty entry");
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

constexpr int kCountersOn = kCountersEnabled ? 1 : 0;

// Consistency failures abort the run: a benchmark over a wrong result is worse than no benchmark.
struct ConsistencyError : std::runtime_error {
    using std::runtime_error::runtime_error;
};
[[noreturn]] void fail(const std::string& msg) { throw ConsistencyError(msg); }

// ---- experiment 1: A vs B as in-degree skew grows --------------------------------------------
// One row per (alpha, rep, algorithm). `seed` is the seed of the generated graph (base seed +
// rep); the same graph is used for all four algorithms of a row group. `m` is the ACTUAL edge
// count (the generator may return fewer than requested edges for large alpha).
void exp_skew(const Options& o) {
    CsvWriter csv(o.out + "/skew.csv",
                  "seed,rep,n,m,alpha,max_indeg,algo,time_ns,vertices,edges_scanned,edges_relaxed,"
                  "heap_push,heap_pop,heap_compare,counters_on,backend");
    const double alphas[] = {0.0, 0.5, 1.0, 1.5, 2.0};
    const size_t m_target = 4 * static_cast<size_t>(o.n);
    for (double alpha : alphas) {
        for (int rep = 0; rep < o.reps; ++rep) {
            uint64_t seed = o.seed + rep;
            GenResult gr = skewed_dag(o.n, m_target, alpha, seed);
            const Graph& g = gr.g;
            int maxdeg = max_indegree(g);
            std::vector<int> order, order_for_cp;
            if (!ref::kahn_queue(g, order_for_cp)) fail("generated graph is not acyclic");
            std::string err = validate_order(g, order_for_cp);  // once, outside every timed region
            if (!err.empty()) fail("invalid topological order for critical_path: " + err);

            // fn() must return true on success; its result is checked for the warm-up and the
            // timed run alike. Counters are reset after the warm-up, so each row counts one run.
            auto run = [&](const char* algo, auto&& fn) {
                if (!fn()) fail(std::string(algo) + " failed on the warm-up run");
                global().reset();
                Timer t;
                t.start();
                bool ok = fn();
                int64_t ns = t.stop_ns();
                if (!ok) fail(std::string(algo) + " failed on the timed run");
                const Counters c = global();
                if (std::strcmp(algo, "critical_path") != 0) {
                    auto error = validate_order(g, order);
                    if (!error.empty()) fail(std::string(algo) + ": " + error);
                }
                csv.row("%llu,%d,%d,%zu,%.2f,%d,%s,%lld,%llu,%llu,%llu,%llu,%llu,%llu,%d,%s",
                        (unsigned long long)seed, rep, o.n, g.m, alpha, maxdeg, algo, (long long)ns,
                        (unsigned long long)c.vertices_processed, (unsigned long long)c.edges_scanned,
                        (unsigned long long)c.edges_relaxed, (unsigned long long)c.heap_push,
                        (unsigned long long)c.heap_pop, (unsigned long long)c.heap_compare, kCountersOn,
                        kBackendName);
            };
            run("A_kahn_queue", [&] {
                bool ok = ref::kahn_queue(g, order);
                do_not_optimize(order);
                return ok;
            });
            run("A_kahn_heap", [&] {
                bool ok = ref::kahn_heap(g, order);
                do_not_optimize(order);
                return ok;
            });
            run("B_dfs", [&] {
                bool ok = ref::dfs_order(g, order);
                do_not_optimize(order);
                return ok;
            });
            run("critical_path", [&] {
                CriticalPathResult r = critical_path_unchecked(g, order_for_cp);
                do_not_optimize(r);
                return r.ok;
            });
        }
        std::fprintf(stderr, "skew alpha=%.1f done\n", alpha);
    }
    csv.close();
}

// ---- experiment 2: incremental vs full recomputation per inserted edge ------------------------
// One row per inserted edge. `seed` is the seed of the initial graph; the insertion sequence uses
// a generator seeded with seed ^ 0x9e3779b97f4a7c15 (derived, so the single recorded seed
// reproduces both). full_ns is -1 for steps where the full recomputation was not timed
// (--full-every F times every F-th step). Known limitation: the full recomputation that follows
// a timed insertion leaves the caches warm for the next incremental insertion.
// affected_vertices / affected_edges are read from the Stats object returned by insert(), which
// is always maintained: they are NOT BENCH_COUNT counters, so they are still reported (with
// identical values) by a -DBENCH_NO_COUNTERS build, and the cost of maintaining them is part of
// inc_ns in both builds. Whatever replaces the stand-in must provide the same Stats.
void exp_incr(const Options& o) {
    CsvWriter csv(o.out + "/incr.csv",
                  "seed,rep,n,m0,step,u,v,reordered,affected_vertices,affected_edges,inc_ns,full_ns,"
                  "counters_on,backend");
    for (int n : o.sizes) {
        for (int rep = 0; rep < o.reps; ++rep) {
            uint64_t seed = o.seed + rep;
            GenResult gr = random_dag(n, 4 * static_cast<size_t>(n), seed);
            Graph g = gr.g;  // mirror used for the full recomputation
            const size_t m0 = g.m;
            if (static_cast<uint64_t>(o.inserts) > max_dag_edges(n) - m0)  // a bad parameter, not a bug
                throw std::invalid_argument("--inserts " + std::to_string(o.inserts) + " exceeds the " +
                                            std::to_string(max_dag_edges(n) - m0) +
                                            " acyclic edges still available for n=" + std::to_string(n));
            std::vector<int> label = label_from_rank(gr.rank);
            std::unordered_set<uint64_t> seen;
            seen.reserve(g.m * 2 + static_cast<size_t>(o.inserts) * 2);
            for (int u = 0; u < g.n; ++u)
                for (int v : g.out[u]) seen.insert(edge_key(u, v));

            ref::IncrementalOrder inc(g);
            std::mt19937_64 rng(seed ^ 0x9e3779b97f4a7c15ULL);
            std::vector<int> order;
            for (int step = 0; step < o.inserts; ++step) {
                auto [u, v] = random_new_edge(gr.rank, label, seen, rng);
                ref::IncrementalOrder::Stats st;
                Timer t;
                t.start();
                auto res = inc.insert(u, v, st);
                int64_t inc_ns = t.stop_ns();
                if (res != ref::IncrementalOrder::Added)
                    fail("unexpected insert result " + std::to_string(static_cast<int>(res)) +
                         " (acyclic by construction)");
                g.add_edge(u, v);
                // Validation is outside timing; never accept a successful but invalid order.
                auto error = validate_order(g, inc.order());
                if (!error.empty()) fail("incremental order: " + error);
                int64_t full_ns = -1;  // -1: not timed at this step
                if (step % o.full_every == 0) {
                    t.start();
                    bool ok = ref::kahn_queue(g, order);
                    full_ns = t.stop_ns();
                    do_not_optimize(order);
                    if (!ok) fail("full recomputation found a cycle (acyclic by construction)");
                }
                csv.row("%llu,%d,%d,%zu,%d,%d,%d,%d,%llu,%llu,%lld,%lld,%d,%s", (unsigned long long)seed, rep,
                        n, m0, step, u, v, st.reordered ? 1 : 0, (unsigned long long)st.affected_vertices,
                        (unsigned long long)st.affected_edges, (long long)inc_ns, (long long)full_ns,
                        kCountersOn, kBackendName);
            }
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
    std::fprintf(stderr, "backend: %s%s | counters %s | timer overhead ~%lld ns per measurement\n", kBackendName,
                 std::strcmp(kBackendName, "standin") == 0 ? " (STAND-IN algorithms: results are not valid for the report)" : "",
                 kCountersEnabled ? "on" : "off", (long long)timer_overhead_ns());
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
