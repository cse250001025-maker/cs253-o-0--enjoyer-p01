// Tests for include/indexed_heap.hpp (H1-H3), include/binary_heap.hpp and
// include/critical_path.hpp (C1-C4, incremental == full, top-k by ef).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <numeric>
#include <random>
#include <string>

#include "binary_heap.hpp"
#include "critical_path.hpp"
#include "indexed_heap.hpp"

#define REQUIRE(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); std::exit(1); } } while (0)

using namespace bo;

static void testIndexedHeap(unsigned seed) {
    std::mt19937 rng(seed);
    const int N = 64;
    std::uint64_t ops = 0;
    IndexedMaxHeap h(N, &ops);
    std::map<NodeId, Weight> ref;  // model; H3: size == pushes - pops - removals
    std::size_t pushes = 0, pops = 0, removals = 0;
    for (int step = 0; step < 20000; ++step) {
        NodeId id = static_cast<NodeId>(rng() % N);
        Weight k = static_cast<Weight>(rng() % 50);
        switch (rng() % 5) {
        case 0: {
            bool ok = h.push(id, k);
            REQUIRE(ok == !ref.count(id));
            if (ok) { ref[id] = k; ++pushes; }
            break; }
        case 1: case 2: {  // update: raises and lowers
            bool ok = h.update(id, k);
            REQUIRE(ok == (ref.count(id) > 0));
            if (ok) ref[id] = k;
            break; }
        case 3: {
            if (ref.empty()) break;
            Weight best = -1; NodeId bid = -1;
            for (auto& [i, kk] : ref) if (kk > best) { best = kk; bid = i; }  // smallest id wins ties
            REQUIRE(h.topKey() == best && h.topId() == bid);
            REQUIRE(h.pop() == bid);
            ref.erase(bid); ++pops;
            break; }
        default: {
            bool ok = h.remove(id);
            REQUIRE(ok == (ref.count(id) > 0));
            if (ok) { ref.erase(id); ++removals; }
            break; }
        }
        REQUIRE(h.size() == ref.size());
        REQUIRE(h.size() == pushes - pops - removals);       // H3
        std::string why;
        REQUIRE(h.checkInvariants(&why));                      // H1, H2
        for (auto& [i, kk] : ref) REQUIRE(h.contains(i) && h.key(i) == kk);
    }
    REQUIRE(ops > 0);
    // Out-of-range / empty behaviour
    REQUIRE(!h.push(-1, 1) && !h.push(N, 1) && !h.update(N, 1) && !h.remove(-1) && !h.contains(N));
    IndexedMaxHeap e(3);
    bool threw = false;
    try { e.pop(); } catch (const std::logic_error&) { threw = true; }
    REQUIRE(threw);
}

static void testBinaryHeap() {
    struct Gt { bool operator()(int a, int b) const { return a > b; } };
    std::uint64_t ops = 0;
    BinaryHeap<int, Gt> h(Gt{}, &ops);
    std::mt19937 rng(7);
    std::vector<int> xs;
    for (int i = 0; i < 500; ++i) { int x = static_cast<int>(rng() % 100); xs.push_back(x); h.push(x); REQUIRE(h.checkHeapOrder()); }
    REQUIRE(ops == 500);
    std::sort(xs.rbegin(), xs.rend());
    for (int x : xs) REQUIRE(h.pop() == x);
    REQUIRE(h.empty() && ops == 1000);
    h.build({3, 9, 1, 7});
    REQUIRE(h.checkHeapOrder() && h.top() == 9 && ops == 1000);  // build counts nothing
}

static void testCriticalPath(unsigned seed) {
    std::mt19937 rng(seed);
    const int N = 40;
    // Random labelling: perm[i] is the vertex at topological slot i, so label order != topo order.
    std::vector<NodeId> order(N);
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), rng);
    std::vector<NodeId> pos(N);
    for (int i = 0; i < N; ++i) pos[order[i]] = i;

    DiGraph g;
    std::vector<Weight> ef, pred_unused;
    std::vector<NodeId> pred;
    for (int i = 0; i < N; ++i) { g.addVertex(rng() % 10); cp::extendForNewVertex(g.getWeight(i), ef, pred); }
    Counters c;
    std::string why;
    for (int step = 0; step < 6000; ++step) {
        std::vector<NodeId> seeds;
        int op = static_cast<int>(rng() % 3);
        NodeId a = static_cast<NodeId>(rng() % N), b = static_cast<NodeId>(rng() % N);
        if (op == 0) {
            if (pos[a] > pos[b]) std::swap(a, b);
            if (g.addEdge(a, b) == status::Ok) seeds.push_back(b);
        } else if (op == 1) {
            if (g.removeEdge(a, b) == status::Ok) seeds.push_back(b);
        } else {
            g.setWeight(a, static_cast<Weight>(rng() % 10));
            seeds.push_back(a);
        }
        cp::propagate(g, pos, seeds, ef, pred, &c);
        REQUIRE(cp::check(g, ef, pred, &why));
        // incremental == full
        std::vector<Weight> ef2; std::vector<NodeId> pred2;
        cp::computeFull(g, order, ef2, pred2);
        REQUIRE(ef == ef2);
        // C2, C3, C4
        Weight L = cp::length(ef);
        REQUIRE(L == *std::max_element(ef.begin(), ef.end()));
        auto p = cp::path(ef, pred);
        REQUIRE(!p.empty());
        Weight sum = 0;
        for (std::size_t i = 0; i < p.size(); ++i) {
            sum += g.getWeight(p[i]);
            if (i) REQUIRE(g.hasEdge(p[i - 1], p[i]));
        }
        REQUIRE(sum == L);
        REQUIRE(g.inNeighbours(p.front()).empty() || ef[p.front()] == g.getWeight(p.front()) + ef[pred[p.front()]]);
        // top-k by ef: sorted descending, same multiset as sorting ef
        int k = static_cast<int>(rng() % (N + 5));
        auto top = cp::topKByEF(ef, k, &c);
        std::vector<Weight> sorted = ef;
        std::sort(sorted.rbegin(), sorted.rend());
        REQUIRE(top.size() == static_cast<std::size_t>(std::min(k, N)));
        for (std::size_t i = 0; i < top.size(); ++i) REQUIRE(ef[top[i]] == sorted[i]);
    }
    REQUIRE(c.cp_v_updated > 0 && c.heap_ops > 0 && c.v_visited > 0 && c.edge_scan > 0);
    REQUIRE(cp::topKByEF(ef, 0).empty() && cp::topKByEF(ef, -3).empty());
    REQUIRE(cp::path({}, {}).empty() && cp::length({}) == 0);
}

int main() {
    for (unsigned s = 1; s <= 5; ++s) { testIndexedHeap(s); testCriticalPath(s); }
    testBinaryHeap();
    std::puts("PASS shared heaps + critical-path engine");
}
