// Task 3 verification tests for Structure B's incremental critical-path engine:
//   1. IndexedMaxHeap H1-H3 (explicit increase / decrease / pop / erase cases)
//   2. tied-predecessor deletion keeps EF but repairs the stored predecessor
//   3. top_k_critical (largest EF) differs from top_k_bottlenecks (longest zero-slack tasks)
//   4. rejected operations change no order / critical-path state
//   5. seeded differential: incremental B vs full recomputation (insert, delete, duration, addTask)
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

#include "../src/structB/structure_b_graph.hpp"
#include "critical_path.hpp"       // bo::cp::computeFull / check (full recomputation reference)
#include "../bench/critical_path.hpp"  // bench::top_k_bottlenecks (zero-slack report)

#define REQUIRE(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); std::exit(1); } } while (0)

using namespace bo;

namespace {

bool checkAll(StructureB &b, std::string *why = nullptr) { return b.checkInvariants(why); }

// A returned critical path must be a real edge-connected path whose durations sum to the length.
void requireValidPath(StructureB &b, const DiGraph *shadow = nullptr) {
    auto p = b.criticalPath();
    REQUIRE(!p.empty());
    Weight sum = 0;
    for (std::size_t i = 0; i < p.size(); ++i) {
        sum += (shadow ? shadow->getWeight(p[i]) : 0);
        if (shadow && i) REQUIRE(shadow->hasEdge(p[i - 1], p[i]));
    }
    if (shadow) REQUIRE(sum == b.criticalLen());
    REQUIRE(b.earliestFinish(p.back()) == b.criticalLen());
}

// ---------------------------------------------------------------- 1. heap
void testIndexedHeapExplicit() {
    std::uint64_t ops = 0;
    IndexedMaxHeap h(8, &ops);
    std::string why;
    const Weight keys[6] = {5, 3, 8, 1, 8, 2};
    for (NodeId id = 0; id < 6; ++id) {
        REQUIRE(h.push(id, keys[id]));
        REQUIRE(h.checkInvariants(&why));                    // H1, H2 after every insertion
        REQUIRE(h.size() == static_cast<std::size_t>(id) + 1);  // H3
    }
    REQUIRE(!h.push(2, 99));                                 // duplicate id rejected, no change
    REQUIRE(h.size() == 6 && h.key(2) == 8);
    REQUIRE(h.topKey() == 8 && h.topId() == 2);             // tie -> smaller id

    // key increase: id 3 climbs from the bottom to the root
    REQUIRE(h.update(3, 100));
    REQUIRE(h.checkInvariants(&why));
    REQUIRE(h.topId() == 3 && h.topKey() == 100 && h.key(3) == 100);
    // key decrease: the root sinks back down
    REQUIRE(h.update(3, 0));
    REQUIRE(h.checkInvariants(&why));
    REQUIRE(h.topId() == 2 && h.key(3) == 0);
    // decrease of the root, then increase of a leaf past the new root
    REQUIRE(h.update(2, 4));
    REQUIRE(h.checkInvariants(&why));
    REQUIRE(h.topId() == 4);
    REQUIRE(h.update(5, 50));
    REQUIRE(h.checkInvariants(&why));
    REQUIRE(h.topId() == 5);
    // unchanged key is a no-op that must not count an operation
    std::uint64_t before = ops;
    REQUIRE(h.update(5, 50) && ops == before);
    REQUIRE(!h.update(7, 1));                                // absent id

    // erase of an arbitrary middle element
    std::size_t sz = h.size();
    REQUIRE(h.remove(0));
    REQUIRE(h.size() == sz - 1 && !h.contains(0));          // H3
    REQUIRE(h.checkInvariants(&why));
    REQUIRE(!h.remove(0));                                   // second erase is a no-op
    REQUIRE(h.size() == sz - 1);
    REQUIRE(h.push(0, 7) && h.contains(0) && h.checkInvariants(&why));  // index_of reset by erase
    REQUIRE(h.remove(0));

    // pops come out in (key desc, id asc) order and shrink the size each time
    // remaining: 5:50, 4:8, 1:3, 2:4, 3:0   -> 5, 4, 2, 1, 3
    const NodeId expect[5] = {5, 4, 2, 1, 3};
    for (NodeId want : expect) {
        sz = h.size();
        REQUIRE(h.pop() == want);
        REQUIRE(h.size() == sz - 1 && !h.contains(want));   // H3
        REQUIRE(h.checkInvariants(&why));
    }
    REQUIRE(h.empty());
    bool threw = false;
    try { h.pop(); } catch (const std::logic_error &) { threw = true; }
    REQUIRE(threw);

    // larger deterministic stress where sift paths are long (many swaps touch index_of)
    IndexedMaxHeap big(200);
    for (NodeId i = 0; i < 200; ++i) REQUIRE(big.push(i, (i * 37) % 101));
    REQUIRE(big.checkInvariants(&why));
    for (NodeId i = 0; i < 200; i += 3) { big.update(i, 1000 + i); REQUIRE(big.checkInvariants(&why)); }
    for (NodeId i = 1; i < 200; i += 3) { big.update(i, -5); REQUIRE(big.checkInvariants(&why)); }
    for (NodeId i = 2; i < 200; i += 7) { big.remove(i); REQUIRE(big.checkInvariants(&why)); }
    Weight prev = big.topKey();
    while (!big.empty()) { REQUIRE(big.topKey() <= prev); prev = big.topKey(); big.pop(); }
}

// ------------------------------------------------- 2. tied predecessor deletion
void testTiedPredecessorDeletion() {
    StructureB b;
    NodeId a = b.addTask(3), c = b.addTask(3), v = b.addTask(2), w = b.addTask(4);
    REQUIRE(b.addEdge(a, v) == status::Ok && b.addEdge(c, v) == status::Ok);
    REQUIRE(b.addEdge(v, w) == status::Ok);
    REQUIRE(checkAll(b));
    REQUIRE(b.earliestFinish(v) == 5 && b.earliestFinish(w) == 9 && b.criticalLen() == 9);
    REQUIRE(b.pathPredecessor(v) == a);                      // deterministic: smaller id wins the tie
    REQUIRE((b.criticalPath() == std::vector<NodeId>{a, v, w}));

    // Delete the stored predecessor: EF(v) is unchanged, pred must move to the other tied one.
    b.reset();
    REQUIRE(b.removeEdge(a, v) == status::Ok);
    std::string why;
    REQUIRE(b.checkInvariants(&why));
    REQUIRE(b.earliestFinish(v) == 5 && b.earliestFinish(w) == 9 && b.criticalLen() == 9);
    REQUIRE(b.pathPredecessor(v) == c);
    REQUIRE((b.criticalPath() == std::vector<NodeId>{c, v, w}));
    // EF(v) unchanged => successors must not be re-enqueued: only v was visited.
    REQUIRE(b.counters().v_visited == 1);

    // Delete the non-stored tied predecessor: EF equal, stored predecessor must stay valid.
    StructureB b2;
    NodeId a2 = b2.addTask(3), c2 = b2.addTask(3), v2 = b2.addTask(2);
    REQUIRE(b2.addEdge(a2, v2) == status::Ok && b2.addEdge(c2, v2) == status::Ok);
    REQUIRE(b2.removeEdge(c2, v2) == status::Ok);
    REQUIRE(b2.checkInvariants(&why));
    REQUIRE(b2.earliestFinish(v2) == 5 && b2.pathPredecessor(v2) == a2);

    // Three-way tie, delete down to the last one, then the last (EF actually drops).
    StructureB b3;
    NodeId p0 = b3.addTask(4), p1 = b3.addTask(4), p2 = b3.addTask(4), t = b3.addTask(1);
    for (NodeId p : {p0, p1, p2}) REQUIRE(b3.addEdge(p, t) == status::Ok);
    REQUIRE(b3.pathPredecessor(t) == p0);
    REQUIRE(b3.removeEdge(p0, t) == status::Ok && b3.checkInvariants(&why));
    REQUIRE(b3.pathPredecessor(t) == p1 && b3.earliestFinish(t) == 5);
    REQUIRE(b3.removeEdge(p1, t) == status::Ok && b3.checkInvariants(&why));
    REQUIRE(b3.pathPredecessor(t) == p2 && b3.earliestFinish(t) == 5);
    REQUIRE(b3.removeEdge(p2, t) == status::Ok && b3.checkInvariants(&why));
    REQUIRE(b3.pathPredecessor(t) == -1 && b3.earliestFinish(t) == 1);
    REQUIRE(b3.criticalLen() == 4);                          // global heap followed the drop
}

// ----------------------------------------- 3. top_k_critical vs top_k_bottlenecks
void testTopKDistinct() {
    StructureB b;
    NodeId p0 = b.addTask(2), p1 = b.addTask(9), p2 = b.addTask(2), s = b.addTask(8);
    REQUIRE(b.addEdge(p0, p1) == status::Ok && b.addEdge(p1, p2) == status::Ok);
    REQUIRE(checkAll(b));
    // EF: p0=2 p1=11 p2=13 s=8.  Slack: p0,p1,p2 = 0, s = 5 (long but not critical).
    bench::Graph g(4);
    g.dur = {2, 9, 2, 8};
    g.add_edge(p0, p1); g.add_edge(p1, p2);
    std::vector<int> order;
    for (NodeId v : b.topo_order()) order.push_back(v);
    auto r = bench::critical_path(g, order);
    REQUIRE(r.ok && r.project_duration == 13);

    for (NodeId v = 0; v < 4; ++v) {                         // B's slack agrees with the bench pass
        REQUIRE(b.slack(v) == r.slack[v]);
        REQUIRE(b.latestStart(v) == r.ls[v]);
    }
    REQUIRE(r.slack[s] == 5);

    REQUIRE((b.top_k_critical(3) == std::vector<NodeId>{p2, p1, s}));
    auto bott3 = bench::top_k_bottlenecks(g, r, 3);
    REQUIRE((bott3 == std::vector<int>{p1, p0, p2}));        // ties on duration 2 -> smaller id
    REQUIRE(b.top_k_critical(3) != std::vector<NodeId>(bott3.begin(), bott3.end()));

    REQUIRE((b.top_k_critical(2) == std::vector<NodeId>{p2, p1}));
    auto bott2 = bench::top_k_bottlenecks(g, r, 2);
    REQUIRE((bott2 == std::vector<int>{p1, p0}));
    REQUIRE(std::find(bott3.begin(), bott3.end(), s) == bott3.end());   // non-critical never reported
    REQUIRE(b.top_k_critical(0).empty() && b.top_k_critical(-1).empty());
    REQUIRE(b.top_k_critical(100).size() == 4);
}

// ----------------------------------------------- 4. rejected operations
struct Snapshot {
    std::vector<NodeId> order, path;
    std::vector<Weight> ef;
    std::vector<NodeId> pred;
    Weight len;
    int tasks, edges;
    std::uint64_t cp_updated, heap_ops, reordered;
    bool operator==(const Snapshot &o) const {
        return order == o.order && path == o.path && ef == o.ef && pred == o.pred && len == o.len &&
               tasks == o.tasks && edges == o.edges && cp_updated == o.cp_updated &&
               heap_ops == o.heap_ops && reordered == o.reordered;
    }
};

Snapshot snap(StructureB &b) {
    Snapshot s;
    s.order = b.topo_order();
    s.path = b.criticalPath();
    s.len = b.criticalLen();
    s.tasks = b.noTasks();
    s.edges = b.noEdges();
    for (NodeId v = 0; v < s.tasks; ++v) {
        s.ef.push_back(b.earliestFinish(v));
        s.pred.push_back(b.pathPredecessor(v));
    }
    const Counters &c = b.counters();
    s.cp_updated = c.cp_v_updated;
    s.heap_ops = c.heap_ops;
    s.reordered = c.v_reordered;
    return s;
}

void testRejectedOperations() {
    StructureB b;
    for (Weight w : {3, 1, 4, 1, 5}) b.addTask(w);
    // chain 0->1->2->3 and branch 0->4; vertex ids are NOT in topological order after the next line
    REQUIRE(b.addEdge(3, 4) == status::Ok);                  // 3 before 4 though 4 < ... positions shift
    REQUIRE(b.addEdge(0, 1) == status::Ok && b.addEdge(1, 2) == status::Ok && b.addEdge(2, 3) == status::Ok);
    REQUIRE(checkAll(b));
    const Snapshot base = snap(b);
    const int n = b.noTasks();

    auto expectUnchanged = [&](status got, status want, const char *what) {
        if (got != want) { std::printf("FAIL %s: status %s\n", what, toString(got)); std::exit(1); }
        Snapshot s = snap(b);
        if (!(s == base)) { std::printf("FAIL %s mutated state\n", what); std::exit(1); }
        std::string why;
        if (!b.checkInvariants(&why)) { std::printf("FAIL %s invariants: %s\n", what, why.c_str()); std::exit(1); }
    };

    expectUnchanged(b.addEdge(2, 2), status::Cycle, "self loop");
    expectUnchanged(b.addEdge(4, 0), status::Cycle, "long back edge");   // 0->..->4 exists
    expectUnchanged(b.addEdge(3, 0), status::Cycle, "cycle via chain");
    expectUnchanged(b.addEdge(2, 1), status::Cycle, "2-vertex-back cycle");
    expectUnchanged(b.addEdge(0, 1), status::Duplicate, "duplicate edge");
    expectUnchanged(b.addEdge(-1, 0), status::Invalid, "negative id");
    expectUnchanged(b.addEdge(0, n), status::Invalid, "id past end");
    expectUnchanged(b.removeEdge(0, 4), status::Invalid, "remove missing edge");
    expectUnchanged(b.removeEdge(4, 3), status::Invalid, "remove reversed edge");
    expectUnchanged(b.removeEdge(-1, 2), status::Invalid, "remove bad id");
    expectUnchanged(b.setDuration(1, -1), status::Invalid, "negative duration");
    expectUnchanged(b.setDuration(n, 3), status::Invalid, "duration of missing task");
    expectUnchanged(b.setDuration(-2, 3), status::Invalid, "duration of negative id");
    REQUIRE(b.addTask(-1) == -1);
    REQUIRE(snap(b) == base);
    REQUIRE(b.earliestFinish(n) == -1 && b.earliestFinish(-1) == -1);
    REQUIRE(snap(b) == base);
    // The same rejections still do nothing after real updates.
    REQUIRE(b.setDuration(1, 6) == status::Ok);
    const Snapshot moved = snap(b);
    REQUIRE(!(moved == base));
    REQUIRE(b.addEdge(4, 1) == status::Cycle);
    REQUIRE(snap(b) == moved);
}

// --------------------------------------------- 5. seeded differential
bool reaches(const DiGraph &g, NodeId from, NodeId to) {
    std::vector<char> seen(g.noVertices(), 0);
    std::vector<NodeId> st{from};
    seen[from] = 1;
    while (!st.empty()) {
        NodeId x = st.back(); st.pop_back();
        if (x == to) return true;
        for (NodeId y : g.outNeighbours(x)) if (!seen[y]) { seen[y] = 1; st.push_back(y); }
    }
    return false;
}

void runDifferential(unsigned seed, int steps, int startTasks, int maxW) {
    std::mt19937 rng(seed);
    StructureB b;
    DiGraph shadow;
    for (int i = 0; i < startTasks; ++i) {
        Weight w = rng() % (maxW + 1);
        REQUIRE(b.addTask(w) == shadow.addVertex(w));
    }
    std::uint64_t okInsert = 0, okDelete = 0, okDur = 0, rejected = 0;
    for (int step = 0; step < steps; ++step) {
        int n = shadow.noVertices();
        int op = static_cast<int>(rng() % 100);
        NodeId a = static_cast<NodeId>(rng() % n), c = static_cast<NodeId>(rng() % n);
        if (op < 40) {                                       // edge insertion (may be rejected)
            status want;
            if (a == c) want = status::Cycle;
            else if (shadow.hasEdge(a, c)) want = status::Duplicate;
            else want = reaches(shadow, c, a) ? status::Cycle : status::Ok;
            status got = b.addEdge(a, c);
            REQUIRE(got == want);
            if (got == status::Ok) { REQUIRE(shadow.addEdge(a, c) == status::Ok); ++okInsert; } else ++rejected;
        } else if (op < 70) {                                // deletion: prefer existing edges
            if (!shadow.outNeighbours(a).empty() && rng() % 4) {
                const auto &outs = shadow.outNeighbours(a);
                c = outs[rng() % outs.size()];
            }
            status want = shadow.hasEdge(a, c) ? status::Ok : status::Invalid;
            status got = b.removeEdge(a, c);
            REQUIRE(got == want);
            if (got == status::Ok) { REQUIRE(shadow.removeEdge(a, c) == status::Ok); ++okDelete; } else ++rejected;
        } else if (op < 95) {                                // duration update
            Weight w = (rng() % 10 == 0) ? -1 : static_cast<Weight>(rng() % (maxW + 1));
            status got = b.setDuration(a, w);
            REQUIRE(got == (w < 0 ? status::Invalid : status::Ok));
            if (got == status::Ok) { REQUIRE(shadow.setWeight(a, w) == status::Ok); ++okDur; } else ++rejected;
        } else if (n < 60) {                                 // grow
            Weight w = rng() % (maxW + 1);
            REQUIRE(b.addTask(w) == shadow.addVertex(w));
        }

        // Full recomputation on the shadow graph with an independently produced order.
        std::vector<NodeId> order, cyc;
        Counters scratch;
        REQUIRE(dfs_order(shadow, order, cyc, scratch));
        std::vector<Weight> ef;
        std::vector<NodeId> pred;
        cp::computeFull(shadow, order, ef, pred);

        std::string why;
        if (!b.checkInvariants(&why)) { std::printf("FAIL seed %u step %d: %s\n", seed, step, why.c_str()); std::exit(1); }
        for (NodeId v = 0; v < shadow.noVertices(); ++v) {
            REQUIRE(b.earliestFinish(v) == ef[v]);
            REQUIRE(b.pathPredecessor(v) == pred[v]);        // same deterministic tie rule as full pass
        }
        REQUIRE(b.criticalLen() == cp::length(ef));
        requireValidPath(b, &shadow);
        REQUIRE(b.noEdges() == shadow.noEdges() && b.noTasks() == shadow.noVertices());
        // top-k by EF has the same multiset of EF values as full recomputation.
        int k = static_cast<int>(rng() % (shadow.noVertices() + 3));
        auto topB = b.top_k_critical(k);
        auto topFull = cp::topKByEF(ef, k);
        REQUIRE(topB == topFull);
    }
    REQUIRE(okInsert > 0 && okDelete > 0 && okDur > 0 && rejected > 0);  // every op kind exercised
}

}  // namespace

int main() {
    testIndexedHeapExplicit();
    testTiedPredecessorDeletion();
    testTopKDistinct();
    testRejectedOperations();
    for (unsigned s = 1; s <= 12; ++s) runDifferential(s, 3000, 6 + static_cast<int>(s), 1 + static_cast<int>(s % 4));
    runDifferential(20260928u, 8000, 20, 3);                 // project seed, tie-heavy small weights
    runDifferential(777u, 4000, 30, 0);                      // all-zero start weights, zero-heavy
    std::puts("PASS verification: heap H1-H3, tied pred, top-k distinct, rejected ops, differential");
}
