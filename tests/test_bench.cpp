// tests/test_bench.cpp -- checks for the bench/ module (counters, timer, CSV writer, graph, heap,
// critical path, generators and the stand-in backends).
// Every kernel is compared against an obviously-correct brute force on small random inputs.
// The file is built twice by `make -C bench test`: normally, and with -DBENCH_NO_COUNTERS, in
// which case every counter must stay at zero (checks are switched on kCountersEnabled).
// NOTE: the stand-in backends are tested here only as harness fixtures; passing these tests says
// nothing about the teammates' real Structure A / Structure B.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <queue>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unistd.h>

#include "../include/indexed_heap.hpp"
#include "../bench/backend.hpp"
#include "../bench/binary_heap.hpp"
#include "../bench/counters.hpp"
#include "../bench/critical_path.hpp"
#include "../bench/csv_writer.hpp"
#include "../bench/gen.hpp"
#include "../bench/graph.hpp"
#include "../bench/timer.hpp"

using namespace bench;

static int failures = 0;
#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);               \
            ++failures;                                                               \
        }                                                                             \
    } while (0)

static bool valid_order(const Graph& g, const std::vector<int>& order) {
    if (static_cast<int>(order.size()) != g.n) return false;
    std::vector<int> pos(g.n, -1);
    for (int i = 0; i < g.n; ++i) {
        if (order[i] < 0 || order[i] >= g.n || pos[order[i]] != -1) return false;
        pos[order[i]] = i;
    }
    for (int u = 0; u < g.n; ++u)
        for (int v : g.out[u])
            if (pos[u] >= pos[v]) return false;
    return true;
}

static bool reaches(const std::vector<std::vector<int>>& out, int from, int to) {
    std::vector<char> seen(out.size(), 0);
    std::vector<int> st{from};
    seen[from] = 1;
    while (!st.empty()) {
        int x = st.back();
        st.pop_back();
        if (x == to) return true;
        for (int w : out[x])
            if (!seen[w]) seen[w] = 1, st.push_back(w);
    }
    return false;
}

static void test_heap() {
    std::mt19937_64 rng(1);
    for (int iter = 0; iter < 200; ++iter) {
        int n = rng() % 60;
        std::vector<int> xs(n);
        for (int& x : xs) x = static_cast<int>(rng() % 20);  // many duplicates
        auto gt = [](int a, int b) { return a > b; };
        BinaryHeap<int, decltype(gt)> h(gt);
        for (int x : xs) h.push(x);
        std::vector<int> got;
        while (!h.empty()) got.push_back(h.pop());
        std::vector<int> want = xs;
        std::sort(want.begin(), want.end(), std::greater<int>());
        CHECK(got == want);

        BinaryHeap<int, decltype(gt)> h2(gt);  // Floyd build
        h2.build(xs);
        got.clear();
        while (!h2.empty()) got.push_back(h2.pop());
        CHECK(got == want);
    }
}

static Graph small_dag(std::mt19937_64& rng, int n, int m, int64_t max_dur) {
    GenResult r = skewed_dag(n, m, 0.0, rng(), max_dur + 1);
    for (int v = 0; v < n; ++v) r.g.dur[v] = static_cast<int64_t>(rng() % (max_dur + 1));  // zeros allowed
    return r.g;
}

static void test_orders() {
    std::mt19937_64 rng(2);
    for (int iter = 0; iter < 300; ++iter) {
        int n = 1 + rng() % 12;
        Graph g = small_dag(rng, n, rng() % (n * 2 + 1), 5);
        std::vector<int> q, h, d;
        CHECK(ref::kahn_queue(g, q) && valid_order(g, q));
        CHECK(ref::kahn_heap(g, h) && valid_order(g, h));
        CHECK(ref::dfs_order(g, d) && valid_order(g, d));
        // Oracle for the lexicographically smallest order: O(V^2) repeated scan.
        std::vector<int> indeg(n), want;
        std::vector<char> done(n, 0);
        for (int v = 0; v < n; ++v) indeg[v] = static_cast<int>(g.in[v].size());
        for (int k = 0; k < n; ++k) {
            int pick = -1;
            for (int v = 0; v < n; ++v)
                if (!done[v] && indeg[v] == 0) { pick = v; break; }
            done[pick] = 1;
            want.push_back(pick);
            for (int w : g.out[pick]) --indeg[w];
        }
        CHECK(h == want);
    }
    // Cycle: both algorithms must refuse.
    Graph c(3);
    c.add_edge(0, 1); c.add_edge(1, 2); c.add_edge(2, 0);
    std::vector<int> o;
    CHECK(!ref::kahn_queue(c, o));
    CHECK(!ref::kahn_heap(c, o));
    CHECK(!ref::dfs_order(c, o));
}

// Brute force: enumerate every source->sink path.
static void brute_cp(const Graph& g, int64_t& L, std::vector<int>& crit, std::vector<int>& best) {
    L = -1;
    std::vector<std::vector<int>> paths;
    std::vector<int> cur;
    std::function<void(int)> dfs = [&](int u) {
        cur.push_back(u);
        if (g.out[u].empty()) paths.push_back(cur);
        for (int v : g.out[u]) dfs(v);
        cur.pop_back();
    };
    for (int v = 0; v < g.n; ++v)
        if (g.in[v].empty()) dfs(v);
    auto len = [&](const std::vector<int>& p) {
        int64_t s = 0;
        for (int v : p) s += g.dur[v];
        return s;
    };
    for (auto& p : paths) L = std::max(L, len(p));
    std::vector<char> on(g.n, 0);
    best.clear();
    for (auto& p : paths)
        if (len(p) == L) {
            for (int v : p) on[v] = 1;
            if (best.empty() || p < best) best = p;
        }
    crit.clear();
    for (int v = 0; v < g.n; ++v)
        if (on[v]) crit.push_back(v);
}

static void test_critical_path() {
    std::mt19937_64 rng(3);
    for (int iter = 0; iter < 500; ++iter) {
        int n = 1 + rng() % 9;
        Graph g = small_dag(rng, n, rng() % (n * 2 + 1), iter % 3 == 0 ? 0 : 6);  // iter%3==0: all zero durations
        std::vector<int> order;
        ref::kahn_queue(g, order);
        CriticalPathResult r = critical_path(g, order);
        CHECK(r.ok);
        int64_t L;
        std::vector<int> crit, best;
        brute_cp(g, L, crit, best);
        CHECK(r.project_duration == L);
        CHECK(r.critical_tasks == crit);
        CHECK(r.path == best);
        for (int v = 0; v < n; ++v) CHECK(r.slack[v] >= 0 && r.ef[v] == r.es[v] + g.dur[v]);

        // Top-k bottlenecks agree with sorting the critical tasks.
        std::vector<int> want = r.critical_tasks;
        std::sort(want.begin(), want.end(), [&](int a, int b) {
            return g.dur[a] != g.dur[b] ? g.dur[a] > g.dur[b] : a < b;
        });
        size_t k = std::min<size_t>(3, want.size());
        want.resize(k);
        CHECK(top_k_bottlenecks(g, r, k) == want);
    }
    // Worked example: A(3)->C(2), B(5)->C(2): length 7, B and C critical, A has slack 2.
    Graph g(3);
    g.dur = {3, 5, 2};  // ids: 0=A, 1=B, 2=C
    g.add_edge(0, 2); g.add_edge(1, 2);
    CriticalPathResult r = critical_path(g, {0, 1, 2});
    CHECK(r.ok && r.project_duration == 7 && r.slack[0] == 2 && r.slack[1] == 0);
    CHECK((r.path == std::vector<int>{1, 2}));
    // Invalid orders are reported, not turned into a default result.
    CHECK(!critical_path(g, {2, 0, 1}).ok);
    CHECK(!critical_path(g, {0, 1}).ok);
    CHECK(!critical_path(g, {0, 0, 1}).ok);
    // Empty graph.
    CriticalPathResult e = critical_path(Graph(0), {});
    CHECK(e.ok && e.project_duration == 0 && e.path.empty());
}

static void test_incremental() {
    std::mt19937_64 rng(4);
    for (int iter = 0; iter < 200; ++iter) {
        int n = 2 + rng() % 25;
        Graph g = small_dag(rng, n, rng() % (n + 1), 3);
        ref::IncrementalOrder inc(g);
        std::vector<std::vector<int>> out = g.out;  // mirror for the oracle
        for (int step = 0; step < 60; ++step) {
            int u = rng() % n, v = rng() % n;  // any pair: cycles possible
            ref::IncrementalOrder::Stats st;
            auto res = inc.insert(u, v, st);
            bool present = std::find(out[u].begin(), out[u].end(), v) != out[u].end();
            if (u == v) {
                CHECK(res == ref::IncrementalOrder::SelfDependency);
            } else if (present) {
                CHECK(res == ref::IncrementalOrder::AlreadyPresent);
            } else if (reaches(out, v, u)) {
                CHECK(res == ref::IncrementalOrder::WouldCreateCycle);
            } else {
                CHECK(res == ref::IncrementalOrder::Added);
                out[u].push_back(v);
            }
            // Order must stay a valid topological order of the mirror after every call.
            const auto& ord = inc.order();
            std::vector<int> pos(n);
            for (int i = 0; i < n; ++i) pos[ord[i]] = i;
            bool ok = true;
            for (int a = 0; a < n; ++a)
                for (int b : out[a]) ok &= pos[a] < pos[b];
            CHECK(ok);
        }
    }
}


// ============================== additional tests ================================================

// Fingerprint of skewed_dag(50, 150, 0.0, 42) as produced by the portable generator (g++ 13,
// identical at -O0 and -O3; not cross-checked against clang/libc++, which were unavailable).
static const uint64_t GOLDEN_FINGERPRINT = 15372464713446897725ULL;

static bool near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }

template <class F>
static bool throws(F&& f) {
    try {
        f();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

static bool all_counters_zero() {
    const Counters& c = global();
    return c.vertices_processed == 0 && c.edges_scanned == 0 && c.edges_relaxed == 0 && c.heap_push == 0 &&
           c.heap_pop == 0 && c.heap_compare == 0 && c.affected_vertices == 0 && c.affected_edges == 0;
}

// ---- counters ---------------------------------------------------------------------------------
static void test_counters() {
    global().reset();
    CHECK(all_counters_zero());
    BENCH_COUNT(edges_scanned, 3);
    int k = 2;
    BENCH_COUNT(edges_scanned, k);
    CHECK(global().edges_scanned == (kCountersEnabled ? 5u : 0u));
    // Compiled out means the argument is not even evaluated.
    int calls = 0;
    BENCH_COUNT(heap_push, ++calls);
    CHECK(calls == (kCountersEnabled ? 1 : 0));
    global().reset();
    CHECK(all_counters_zero());
}

// Exact operation counts of the algorithms on a random DAG (all zero when counters are compiled out).
static void test_counter_values() {
    GenResult r = skewed_dag(200, 800, 1.0, 11);
    const Graph& g = r.g;
    const uint64_t n = g.n, m = g.m;
    const uint64_t on = kCountersEnabled ? 1 : 0;
    std::vector<int> order;

    global().reset();
    CHECK(ref::kahn_queue(g, order));
    CHECK(global().vertices_processed == on * n && global().edges_scanned == on * m);
    CHECK(global().heap_push == 0 && global().heap_pop == 0 && global().heap_compare == 0);

    global().reset();
    CHECK(ref::kahn_heap(g, order));
    CHECK(global().vertices_processed == on * n && global().edges_scanned == on * m);
    CHECK(global().heap_push == on * n && global().heap_pop == on * n);
    CHECK(kCountersEnabled ? global().heap_compare > 0 : global().heap_compare == 0);

    global().reset();
    CHECK(ref::dfs_order(g, order));
    CHECK(global().vertices_processed == on * n && global().edges_scanned == on * m);

    std::vector<int> topo;
    ref::kahn_queue(g, topo);
    global().reset();
    CriticalPathResult cp = critical_path(g, topo);  // validation is not counted
    CHECK(cp.ok);
    CHECK(global().vertices_processed == on * 2 * n && global().edges_relaxed == on * 2 * m);

    // Heap: descending pushes into a max-heap never sift (1 compare per push after the first).
    auto gt = [](int a, int b) { return a > b; };
    global().reset();
    BinaryHeap<int, decltype(gt)> h(gt);
    for (int x = 100; x > 0; --x) h.push(x);
    CHECK(global().heap_push == on * 100);
    CHECK(global().heap_compare == on * 99);
    while (!h.empty()) h.pop();
    CHECK(global().heap_pop == on * 100);

    // Floyd build counts comparisons only (at most 2 per sift step, fewer than 2n in total).
    global().reset();
    BinaryHeap<int, decltype(gt)> hb(gt);
    std::vector<int> xs(64);
    for (int i = 0; i < 64; ++i) xs[i] = (i * 37) % 64;
    hb.build(xs);
    CHECK(global().heap_push == 0 && global().heap_pop == 0);
    CHECK(global().heap_compare <= on * 2 * 64);
    global().reset();
}

// ---- timer ------------------------------------------------------------------------------------
static void test_timer() {
    // Known answer: classic data set, mean 5, population sd 2, so SAMPLE sd = sqrt(32/7).
    Summary s = summarize({2, 4, 4, 4, 5, 5, 7, 9});
    CHECK(s.n == 8 && near(s.mean, 5.0) && near(s.stddev, std::sqrt(32.0 / 7.0)));
    CHECK(near(s.min, 2) && near(s.max, 9) && near(s.median, 4.5));  // even n: mean of 4 and 5

    std::vector<double> unsorted{3, 1, 2};  // odd n; input is taken by value, not reordered
    Summary u = summarize(unsorted);
    CHECK(near(u.median, 2) && near(u.mean, 2) && near(u.stddev, 1.0));
    CHECK((unsorted == std::vector<double>{3, 1, 2}));

    Summary one = summarize({42});
    CHECK(one.n == 1 && near(one.mean, 42) && one.stddev == 0 && near(one.median, 42));
    Summary two = summarize({1, 3});  // sample sd of {1,3} is sqrt(2)
    CHECK(near(two.stddev, std::sqrt(2.0)) && near(two.median, 2));
    Summary same = summarize({7, 7, 7, 7});
    CHECK(same.stddev == 0 && near(same.mean, 7));
    Summary none = summarize({});
    CHECK(none.n == 0 && none.mean == 0 && none.stddev == 0 && none.median == 0);
    // Large offset, tiny spread: the two-pass formula must not lose the spread.
    Summary big = summarize({1e12 + 1, 1e12 + 2, 1e12 + 3});
    CHECK(near(big.stddev, 1.0, 1e-6));

    Timer t;
    t.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    int64_t ns = t.stop_ns();
    CHECK(ns >= 5000000);   // sleep_for never returns early
    CHECK(ns < 5000000000);  // and a 5 ms sleep is nowhere near 5 s
    int64_t a = t.stop_ns(), b = t.stop_ns();
    CHECK(a >= ns && b >= a);  // monotonic
    int64_t ov = timer_overhead_ns(1001);
    CHECK(ov >= 0 && ov < 1000000);
    CHECK(timer_overhead_ns(0) == 0);
    int dummy = 3;
    do_not_optimize(dummy);  // must compile and not change the value
    CHECK(dummy == 3);
}

// ---- CSV writer -------------------------------------------------------------------------------
struct TempFile {
    std::string path;
    TempFile() {
        char tmpl[] = "/tmp/bench_test_XXXXXX";
        int fd = mkstemp(tmpl);
        CHECK(fd >= 0);
        if (fd >= 0) close(fd);
        path = tmpl;
    }
    ~TempFile() { std::remove(path.c_str()); }
};

static std::string slurp(const std::string& path) {
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void test_csv() {
    TempFile tf;
    {
        CsvWriter w(tf.path, "seed,rep,x");
        CHECK(w.columns() == 3 && w.rows() == 0);
        const uint64_t big = 18446744073709551615ULL;  // largest seed must survive unsigned formatting
        w.row("%llu,%d,%.2f", (unsigned long long)big, 7, 0.5);
        w.row("%llu,%d,%.2f", 0ULL, -1, 1.0);
        CHECK(w.rows() == 2);
        CHECK(throws([&] { w.row("1,2"); }));       // too few fields
        CHECK(throws([&] { w.row("1,2,3,4"); }));   // too many fields
        CHECK(w.rows() == 2);                       // rejected rows are not counted or written
        w.close();
        w.close();  // idempotent
    }
    CHECK(slurp(tf.path) == "seed,rep,x\n18446744073709551615,7,0.50\n0,-1,1.00\n");  // header exactly once

    CHECK(throws([] { CsvWriter w("/nonexistent_dir_for_bench_test/out.csv", "a"); }));
    CHECK(CsvWriter::count_fields("a") == 1 && CsvWriter::count_fields("a,b,,c") == 4);
}

// ---- graph ------------------------------------------------------------------------------------
static void test_graph() {
    Graph g(4);
    CHECK(g.n == 4 && g.m == 0 && g.dur.size() == 4 && g.out.size() == 4 && g.in.size() == 4);
    g.add_edge(0, 1);
    g.add_edge(0, 2);
    g.add_edge(2, 3);
    CHECK(g.m == 3);
    CHECK((g.out[0] == std::vector<int>{1, 2}) && (g.in[1] == std::vector<int>{0}) && (g.in[3] == std::vector<int>{2}));
    size_t out_total = 0, in_total = 0;
    for (int v = 0; v < g.n; ++v) out_total += g.out[v].size(), in_total += g.in[v].size();
    CHECK(out_total == g.m && in_total == g.m);
    Graph neg(-5);  // clamped, not a huge allocation
    CHECK(neg.n == 0 && neg.dur.empty());
}

// ---- heap, extra cases ------------------------------------------------------------------------
static void test_heap_extra() {
    std::mt19937_64 rng(21);
    // Interleaved push/pop against a multiset oracle.
    auto lt = [](int a, int b) { return a < b; };
    BinaryHeap<int, decltype(lt)> h(lt);
    std::multiset<int> oracle;
    for (int step = 0; step < 5000; ++step) {
        if (oracle.empty() || rng() % 3 != 0) {
            int x = static_cast<int>(rng() % 50);
            h.push(x);
            oracle.insert(x);
        } else {
            CHECK(h.top() == *oracle.begin());
            int got = h.pop();
            CHECK(got == *oracle.begin());
            oracle.erase(oracle.begin());
        }
        CHECK(h.size() == oracle.size() && h.empty() == oracle.empty());
    }
    // Move-only-friendly payloads, including the size-1 pop (front and back are the same object).
    auto by_len = [](const std::string& a, const std::string& b) { return a.size() > b.size(); };
    BinaryHeap<std::string, decltype(by_len)> hs(by_len);
    hs.push(std::string(100, 'x'));
    CHECK(hs.pop() == std::string(100, 'x') && hs.empty());
    auto by_size = [](const std::vector<int>& a, const std::vector<int>& b) { return a.size() > b.size(); };
    BinaryHeap<std::vector<int>, decltype(by_size)> hv(by_size);
    hv.push(std::vector<int>{1, 2, 3});
    hv.push(std::vector<int>{4});
    CHECK((hv.pop() == std::vector<int>{1, 2, 3}) && (hv.pop() == std::vector<int>{4}) && hv.empty());
    // Pair payload with an explicit tie-break (the form top_k_bottlenecks uses): equal durations
    // come out smaller-id first because the comparator encodes the tie.
    using P = std::pair<int, int>;  // (duration, id)
    auto cmp = [](const P& a, const P& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; };
    BinaryHeap<P, decltype(cmp)> hp(cmp);
    for (int id : {5, 2, 9, 1, 7}) hp.push({3, id});
    std::vector<int> ids;
    while (!hp.empty()) ids.push_back(hp.pop().second);
    CHECK((ids == std::vector<int>{1, 2, 5, 7, 9}));
    // build() of an empty and a one-element vector, and re-use after build.
    BinaryHeap<int, decltype(lt)> hb(lt);
    hb.build({});
    CHECK(hb.empty());
    hb.build({9});
    CHECK(hb.top() == 9);
    hb.build({4, 8, 1});
    CHECK(hb.pop() == 1 && hb.pop() == 4 && hb.pop() == 8 && hb.empty());
}

// ---- critical path, extra cases ---------------------------------------------------------------
static void test_critical_path_extra() {
    // Fully worked example with every array checked by hand.
    //   0:A(3)  1:B(5)  2:C(2)  3:D(4);  A->C, B->C, B->D
    //   ES: A0 B0 C5 D5   EF: A3 B5 C7 D9   L = 9   LF: A min(LS C)=5? see below
    //   LS[C]=9-2=7, LS[D]=9-4=5, LF[A]=7, LS[A]=4, LF[B]=min(7,5)=5, LS[B]=0
    Graph g(4);
    g.dur = {3, 5, 2, 4};
    g.add_edge(0, 2);
    g.add_edge(1, 2);
    g.add_edge(1, 3);
    CriticalPathResult r = critical_path(g, {0, 1, 2, 3});
    CHECK(r.ok && r.project_duration == 9);
    CHECK((r.es == std::vector<int64_t>{0, 0, 5, 5}));
    CHECK((r.ef == std::vector<int64_t>{3, 5, 7, 9}));
    CHECK((r.ls == std::vector<int64_t>{4, 0, 7, 5}));
    CHECK((r.slack == std::vector<int64_t>{4, 0, 2, 0}));
    CHECK((r.critical_tasks == std::vector<int>{1, 3}) && (r.path == std::vector<int>{1, 3}));

    // Lexicographically smallest path: two equal branches; edge to the LARGER id is inserted
    // first, so a first-edge-wins implementation would answer 0,2,3 instead of 0,1,3.
    Graph d(4);
    d.dur = {1, 2, 2, 1};
    d.add_edge(0, 2);
    d.add_edge(0, 1);
    d.add_edge(2, 3);
    d.add_edge(1, 3);
    CriticalPathResult rd = critical_path(d, {0, 1, 2, 3});
    CHECK(rd.ok && (rd.critical_tasks == std::vector<int>{0, 1, 2, 3}) && (rd.path == std::vector<int>{0, 1, 3}));

    // Two disjoint critical chains: the smaller source id wins, even though the other chain's
    // tasks are listed first in the order.
    Graph two(4);
    two.dur = {4, 4, 4, 4};  // chains 0->2 and 1->3 both have length 8
    two.add_edge(0, 2);
    two.add_edge(1, 3);
    CriticalPathResult rt = critical_path(two, {1, 3, 0, 2});
    CHECK(rt.ok && rt.project_duration == 8 && (rt.path == std::vector<int>{0, 2}));
    CHECK((rt.critical_tasks == std::vector<int>{0, 1, 2, 3}));

    // Tight-edge rule: u=0 and v=1 are both critical and 0->1 exists, but EF[0]=3 != ES[1]=5,
    // so the edge is not critical. Smallest critical source is 0; the path must go 0->2 (length
    // 10), not 0->1 (length 8). Chains: 0(3)->2(7)  and  3(5)->1(5)  plus the extra edge 0->1.
    Graph tight(4);
    tight.dur = {3, 5, 7, 5};
    tight.add_edge(0, 2);
    tight.add_edge(3, 1);
    tight.add_edge(0, 1);
    CriticalPathResult rg = critical_path(tight, {0, 3, 1, 2});
    CHECK(rg.ok && rg.project_duration == 10);
    CHECK((rg.critical_tasks == std::vector<int>{0, 1, 2, 3}));
    CHECK((rg.path == std::vector<int>{0, 2}));
    CHECK(rg.slack[0] == 0 && rg.slack[1] == 0);

    // Disconnected graph, isolated task, zero-length tasks.
    Graph iso(3);
    iso.dur = {0, 6, 2};
    iso.add_edge(1, 2);
    CriticalPathResult ri = critical_path(iso, {0, 1, 2});
    CHECK(ri.ok && ri.project_duration == 8 && ri.slack[0] == 8);  // isolated 0-length task: LS=L-0, ES=0
    CHECK((ri.path == std::vector<int>{1, 2}));

    // Invariant violations are errors, never silently accepted.
    Graph bad(2);
    bad.dur = {-5, 3};
    bad.add_edge(0, 1);
    CriticalPathResult rb = critical_path(bad, {0, 1});
    CHECK(!rb.ok && !rb.error.empty() && rb.path.empty());
    CHECK(!validate_order(bad, {0, 1}).empty());
    CHECK(validate_order(g, {0, 1, 2, 3}).empty());
    CHECK(!validate_order(g, {0, 1, 3}).empty());       // wrong length
    CHECK(!validate_order(g, {0, 1, 2, 9}).empty());    // out of range
    CHECK(!validate_order(g, {2, 0, 1, 3}).empty());    // dependency violated
    // The unchecked variant gives the identical result on valid input.
    CriticalPathResult ru = critical_path_unchecked(g, {0, 1, 2, 3});
    CHECK(ru.ok && ru.es == r.es && ru.ls == r.ls && ru.slack == r.slack && ru.path == r.path);

    // Bottlenecks: ties by smaller id; k = 0; k larger than the number of critical tasks.
    Graph bt(4);
    bt.dur = {5, 5, 5, 1};  // chain 0->1->2->3 all critical
    bt.add_edge(0, 1);
    bt.add_edge(1, 2);
    bt.add_edge(2, 3);
    CriticalPathResult rbt = critical_path(bt, {0, 1, 2, 3});
    CHECK((top_k_bottlenecks(bt, rbt, 2) == std::vector<int>{0, 1}));
    CHECK(top_k_bottlenecks(bt, rbt, 0).empty());
    CHECK((top_k_bottlenecks(bt, rbt, 99) == std::vector<int>{0, 1, 2, 3}));
    global().reset();
}

// ---- generators -------------------------------------------------------------------------------
static uint64_t fingerprint(const GenResult& r) {
    uint64_t h = 1469598103934665603ULL;  // FNV-1a
    auto mix = [&](uint64_t x) { h ^= x; h *= 1099511628211ULL; };
    mix(static_cast<uint64_t>(r.g.n));
    mix(r.g.m);
    for (int v = 0; v < r.g.n; ++v) mix(static_cast<uint64_t>(r.rank[v])), mix(static_cast<uint64_t>(r.g.dur[v]));
    for (int u = 0; u < r.g.n; ++u)
        for (int w : r.g.out[u]) mix(edge_key(u, w));
    return h;
}

static void check_dag_structure(const GenResult& r, int64_t max_dur) {
    const Graph& g = r.g;
    std::set<std::pair<int, int>> edges;
    size_t out_total = 0, in_total = 0;
    std::vector<int> seen_rank(g.n, 0);
    for (int v = 0; v < g.n; ++v) {
        CHECK(r.rank[v] >= 0 && r.rank[v] < g.n);
        if (r.rank[v] >= 0 && r.rank[v] < g.n) ++seen_rank[r.rank[v]];
        CHECK(g.dur[v] >= 1 && g.dur[v] <= max_dur);
    }
    CHECK(std::all_of(seen_rank.begin(), seen_rank.end(), [](int c) { return c == 1; }));  // rank is a permutation
    for (int u = 0; u < g.n; ++u) {
        out_total += g.out[u].size();
        in_total += g.in[u].size();
        for (int w : g.out[u]) {
            CHECK(r.rank[u] < r.rank[w]);                          // acyclic by the hidden ranking
            CHECK(edges.insert({u, w}).second);                     // distinct edges, no self-loops
            CHECK(std::count(g.in[w].begin(), g.in[w].end(), u) == 1);  // in/out lists agree
        }
    }
    CHECK(out_total == g.m && in_total == g.m && edges.size() == g.m);
}

static void test_generators() {
    // Structure across a grid of parameters.
    const double alphas[] = {0.0, 0.5, 1.0, 2.0};
    for (int n : {2, 3, 10, 60})
        for (double alpha : alphas)
            for (uint64_t seed : {1ULL, 2ULL, 99ULL}) {
                size_t m = static_cast<size_t>(3 * n);
                GenResult r = skewed_dag(n, m, alpha, seed, 7);
                check_dag_structure(r, 7);
                CHECK(r.g.m <= std::min<uint64_t>(m, max_dag_edges(n)));
            }

    // Reproducibility: same arguments, same graph (ranks, durations, edge order).
    for (double alpha : alphas) {
        GenResult a = skewed_dag(300, 1200, alpha, 777), b = skewed_dag(300, 1200, alpha, 777);
        CHECK(a.rank == b.rank && a.g.dur == b.g.dur && a.g.out == b.g.out && a.g.in == b.g.in && a.g.m == b.g.m);
        GenResult c = skewed_dag(300, 1200, alpha, 778);
        CHECK(fingerprint(a) != fingerprint(c));  // a different seed gives a different graph
    }
    GenResult ra = random_dag(100, 400, 5), rb = skewed_dag(100, 400, 0.0, 5);
    CHECK(fingerprint(ra) == fingerprint(rb));  // random_dag is exactly alpha = 0

    // Golden value (alpha = 0 involves no floating point, and generation uses only mt19937_64
    // output, which the standard fixes) -- guards against the generator changing silently, and
    // against reintroducing implementation-defined std::shuffle / <random> distributions. If the
    // generator is changed ON PURPOSE, update this constant.
    CHECK(fingerprint(skewed_dag(50, 150, 0.0, 42)) == GOLDEN_FINGERPRINT);

    // Degenerate inputs.
    CHECK(skewed_dag(0, 10, 0.0, 1).g.n == 0);
    CHECK(skewed_dag(1, 10, 0.0, 1).g.m == 0);
    GenResult full = skewed_dag(6, 1000, 0.0, 1);  // m is clamped to n(n-1)/2 = 15
    CHECK(full.g.m == 15);
    check_dag_structure(full, 100);
    CHECK(skewed_dag(10, 0, 0.0, 1).g.m == 0);
    CHECK(throws([] { skewed_dag(-1, 1, 0.0, 1); }));
    CHECK(throws([] { skewed_dag(5, 1, 0.0, 1, 0); }));      // max_dur < 1 was a division by zero
    CHECK(throws([] { skewed_dag(5, 1, -1.0, 1); }));
    CHECK(throws([] { skewed_dag(5, 1, std::nan(""), 1); }));

    // Skew: larger alpha concentrates dependencies on hubs (statistical, fixed seed).
    int d0 = max_indegree(skewed_dag(2000, 8000, 0.0, 3).g);
    int d2 = max_indegree(skewed_dag(2000, 8000, 2.0, 3).g);
    CHECK(d2 > 3 * d0);

    // Insertion stream: new, distinct, acyclic edges; reproducible; terminates at saturation.
    GenResult base = random_dag(12, 20, 8);
    std::vector<int> label = label_from_rank(base.rank);
    for (int v = 0; v < 12; ++v) CHECK(label[base.rank[v]] == v);
    auto draw_all = [&](uint64_t seed) {
        std::unordered_set<uint64_t> seen;
        for (int u = 0; u < base.g.n; ++u)
            for (int v : base.g.out[u]) seen.insert(edge_key(u, v));
        std::mt19937_64 rng(seed);
        std::vector<std::pair<int, int>> got;
        const uint64_t room = max_dag_edges(12) - base.g.m;
        for (uint64_t i = 0; i < room; ++i) got.push_back(random_new_edge(base.rank, label, seen, rng));
        CHECK(seen.size() == max_dag_edges(12));  // every possible edge is now present
        // B2 regression: asking for one more must throw instead of looping forever.
        CHECK(throws([&] { random_new_edge(base.rank, label, seen, rng); }));
        return got;
    };
    auto first = draw_all(123), again = draw_all(123), other = draw_all(124);
    CHECK(first == again);
    CHECK(first != other);
    std::set<std::pair<int, int>> uniq(first.begin(), first.end());
    CHECK(uniq.size() == first.size());
    for (auto [u, v] : first) CHECK(base.rank[u] < base.rank[v]);
    std::unordered_set<uint64_t> none;
    CHECK(throws([&] {  // n < 2: no edge can exist
        std::mt19937_64 rng(1);
        random_new_edge(std::vector<int>{0}, std::vector<int>{0}, none, rng);
    }));
}

// ---- stand-in backend guard (B1) --------------------------------------------------------------
static void test_incremental_cycle_guard() {
    Graph c(3);
    c.add_edge(0, 1);
    c.add_edge(1, 2);
    c.add_edge(2, 0);
    CHECK(throws([&] { ref::IncrementalOrder inc(c); }));  // previously wrote out of bounds
}

static void test_indexed_heap_and_boundaries() {
    global().reset();
    bo::IndexedMaxHeap probe;
    probe.push(0, 1); probe.update(0, 2); probe.pop();
    probe.push(1, 3); probe.erase(1);
    CHECK(global().heap_push == (kCountersEnabled ? 2u : 0u));
    CHECK(global().heap_pop == (kCountersEnabled ? 1u : 0u));
    CHECK(global().heap_update == (kCountersEnabled ? 1u : 0u));
    CHECK(global().heap_remove == (kCountersEnabled ? 1u : 0u));
    bo::IndexedMaxHeap h;
    std::mt19937 rng(77);
    std::vector<int64_t> keys(100, 0);
    std::vector<bool> present(100, false);
    for (int step = 0; step < 20000; ++step) {
        int id = rng() % 100;
        int64_t key = static_cast<int>(rng() % 200) - 100;
        if (!present[id]) { h.push(id, key); keys[id] = key; present[id] = true; }
        else if (rng() % 2) { h.update(id, key); keys[id] = key; }
        else { h.erase(id); present[id] = false; }
        CHECK(h.check_invariants());
        int best = -1;
        size_t size = 0;
        for (int v = 0; v < 100; ++v) if (present[v]) {
            ++size;
            CHECK(h.key(v) == keys[v]);
            if (best == -1 || keys[v] > keys[best]) best = v;
        }
        CHECK(h.size() == size);
        if (best != -1) CHECK(h.top().id == best);
        if (step % 3 == 0 && best != -1) {
            CHECK(h.pop().id == best); present[best] = false;
        }
    }
    CHECK(throws([&] { h.push(-1, 0); }));
    bo::IndexedMaxHeap empty;
    CHECK(throws([&] { empty.pop(); }));
    CHECK(throws([&] { empty.update(0, 1); }));
    Graph g(2);
    g.add_edge(0, 1);
    g.dur = {INT64_MAX, 0};
    auto r = critical_path(g, {0, 1});
    CHECK(r.ok && r.project_duration == INT64_MAX);
    CHECK(top_k_critical(r, 3) == std::vector<int>({0, 1}));
    g.dur[1] = 1;
    r = critical_path(g, {0, 1});
    CHECK(!r.ok && !r.error.empty() && r.ef.empty());
    g.out[0][0] = 99;
    CHECK(!critical_path(g, {0, 1}).ok);
    g.out[0][0] = 1;
    g.in[1].clear();
    CHECK(!critical_path(g, {0, 1}).ok);
    Graph chain(100000);
    std::vector<int> order;
    for (int v = 0; v < chain.n; ++v) {
        chain.dur[v] = 1; order.push_back(v);
        if (v) chain.add_edge(v-1, v);
    }
    r = critical_path(chain, order);
    CHECK(r.ok && r.project_duration == 100000 && r.path.size() == 100000);
}

int main() {
    test_indexed_heap_and_boundaries();
    test_counters();
    test_counter_values();
    test_timer();
    test_csv();
    test_graph();
    test_heap();
    test_heap_extra();
    test_orders();
    test_critical_path();
    test_critical_path_extra();
    test_generators();
    test_incremental();
    test_incremental_cycle_guard();
    if (failures == 0) std::printf("ALL TESTS PASSED\n");
    else std::printf("%d CHECK(S) FAILED\n", failures);
    return failures != 0;
}
