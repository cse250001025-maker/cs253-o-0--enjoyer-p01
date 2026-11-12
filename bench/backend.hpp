// bench/backend.hpp -- STAND-IN implementations used only by the benchmark harness.
//
// ===========================  THESE ARE NOT THE PROJECT'S ALGORITHMS  ===========================
// The real Structure A and Structure B are owned by teammates and live in src/structA and
// src/structB. The functions below are generic textbook placeholders (Kahn with a queue, Kahn
// with a heap, iterative DFS, Pearce-Kelly) that exist only so the harness has something to
// call while that work is pending. They are not the teammates' designs, were not written to
// match them, and nothing measured with them says anything about the real structures.
// Results produced with this file must NOT be committed to results/raw or quoted in the report.
//
// Integration seam: bench_main.cpp calls only the entry points below
//     ref::kahn_queue, ref::kahn_heap, ref::dfs_order  (Graph, order&) -> bool
//     ref::IncrementalOrder                            (ctor(Graph), insert(u, v, Stats&))
// plus kBackendName. To integrate, provide the same signatures from the real code, change
// kBackendName, and delete this file; nothing else in bench/ depends on it.
// ================================================================================================
#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "binary_heap.hpp"
#include "counters.hpp"
#include "graph.hpp"

namespace bench {

// Written into the "backend" column of every CSV row and printed by the runner, so that rows
// measured with the stand-ins can never be mistaken for rows measured with the real structures.
inline constexpr const char* kBackendName = "standin";

namespace ref {

// Kahn with an array queue. Returns false if the graph has a cycle (order is then partial).
inline bool kahn_queue(const Graph& g, std::vector<int>& order) {
    std::vector<int> indeg(g.n);
    order.clear();
    order.reserve(g.n);
    for (int v = 0; v < g.n; ++v) {
        indeg[v] = static_cast<int>(g.in[v].size());
        if (indeg[v] == 0) order.push_back(v);
    }
    for (size_t head = 0; head < order.size(); ++head) {
        int u = order[head];
        BENCH_COUNT(vertices_processed, 1);
        for (int v : g.out[u]) {
            BENCH_COUNT(edges_scanned, 1);
            if (--indeg[v] == 0) order.push_back(v);
        }
    }
    return static_cast<int>(order.size()) == g.n;
}

// Kahn with a min-heap on task id: lexicographically smallest topological order.
inline bool kahn_heap(const Graph& g, std::vector<int>& order) {
    struct Smaller {
        bool operator()(int a, int b) const { return a < b; }
    };
    BinaryHeap<int, Smaller> ready;
    std::vector<int> indeg(g.n);
    order.clear();
    order.reserve(g.n);
    for (int v = 0; v < g.n; ++v) {
        indeg[v] = static_cast<int>(g.in[v].size());
        if (indeg[v] == 0) ready.push(v);
    }
    while (!ready.empty()) {
        int u = ready.pop();
        BENCH_COUNT(vertices_processed, 1);
        order.push_back(u);
        for (int v : g.out[u]) {
            BENCH_COUNT(edges_scanned, 1);
            if (--indeg[v] == 0) ready.push(v);
        }
    }
    return static_cast<int>(order.size()) == g.n;
}

// Iterative DFS, reverse finish order. Returns false when a back edge (cycle) is found; `order`
// is then left UNCHANGED (unlike the Kahn variants, which leave a partial order).
inline bool dfs_order(const Graph& g, std::vector<int>& order) {
    std::vector<char> color(g.n, 0);  // 0 white, 1 grey, 2 black
    std::vector<int> stack, next(g.n, 0);
    std::vector<int> finish;
    finish.reserve(g.n);
    for (int s = 0; s < g.n; ++s) {
        if (color[s]) continue;
        color[s] = 1;
        stack.push_back(s);
        while (!stack.empty()) {
            int u = stack.back();
            if (next[u] < static_cast<int>(g.out[u].size())) {
                int v = g.out[u][next[u]++];
                BENCH_COUNT(edges_scanned, 1);
                if (color[v] == 1) return false;
                if (color[v] == 0) {
                    color[v] = 1;
                    stack.push_back(v);
                }
            } else {
                color[u] = 2;
                BENCH_COUNT(vertices_processed, 1);
                finish.push_back(u);
                stack.pop_back();
            }
        }
    }
    order.assign(finish.rbegin(), finish.rend());
    return true;
}

// Pearce-Kelly incremental topological order (stand-in for Structure B).
class IncrementalOrder {
public:
    enum Result { Added, AlreadyPresent, WouldCreateCycle, SelfDependency };
    struct Stats {
        bool reordered = false;
        uint64_t affected_vertices = 0;  // |deltaF| + |deltaB|
        uint64_t affected_edges = 0;     // edges scanned inside the region
    };

    // Throws std::invalid_argument if g has a cycle (there is no order to maintain).
    explicit IncrementalOrder(const Graph& g) : n_(g.n), out_(g.out), in_(g.in) {
        std::vector<int> order;
        if (!kahn_queue(g, order)) throw std::invalid_argument("IncrementalOrder: graph has a cycle");
        ord_.assign(n_, 0);
        at_.assign(n_, 0);
        for (int i = 0; i < n_; ++i) {
            ord_[order[i]] = i;
            at_[i] = order[i];
        }
        visF_.assign(n_, 0);
        visB_.assign(n_, 0);
    }

    const std::vector<int>& order() const { return at_; }
    int position(int v) const { return ord_[v]; }

    Result insert(int u, int v, Stats& st) {
        st = Stats{};
        if (u == v) return SelfDependency;
        for (int w : out_[u])
            if (w == v) return AlreadyPresent;

        if (ord_[u] < ord_[v]) {  // order already respects the edge
            out_[u].push_back(v);
            in_[v].push_back(u);
            return Added;
        }
        const int lb = ord_[v], ub = ord_[u];
        ++stamp_;
        dF_.clear();
        dB_.clear();

        // Forward search from v, restricted to positions < ub. Reaching u means a cycle.
        stack_.assign(1, v);
        visF_[v] = stamp_;
        while (!stack_.empty()) {
            int x = stack_.back();
            stack_.pop_back();
            dF_.push_back(x);
            for (int w : out_[x]) {
                ++st.affected_edges;
                if (w == u) {
                    count(st);
                    return WouldCreateCycle;
                }
                if (ord_[w] < ub && visF_[w] != stamp_) {
                    visF_[w] = stamp_;
                    stack_.push_back(w);
                }
            }
        }
        // Backward search from u, restricted to positions > lb.
        stack_.assign(1, u);
        visB_[u] = stamp_;
        while (!stack_.empty()) {
            int x = stack_.back();
            stack_.pop_back();
            dB_.push_back(x);
            for (int w : in_[x]) {
                ++st.affected_edges;
                if (ord_[w] > lb && visB_[w] != stamp_) {
                    visB_[w] = stamp_;
                    stack_.push_back(w);
                }
            }
        }
        // Reassign: vertices that reach u go first, then those reachable from v,
        // each group keeping its old relative order, into the pooled positions.
        auto by_ord = [&](int a, int b) { return ord_[a] < ord_[b]; };
        std::sort(dB_.begin(), dB_.end(), by_ord);
        std::sort(dF_.begin(), dF_.end(), by_ord);
        pool_.clear();
        for (int x : dB_) pool_.push_back(ord_[x]);
        for (int x : dF_) pool_.push_back(ord_[x]);
        std::sort(pool_.begin(), pool_.end());
        size_t i = 0;
        for (int x : dB_) assign(x, pool_[i++]);
        for (int x : dF_) assign(x, pool_[i++]);

        out_[u].push_back(v);
        in_[v].push_back(u);
        st.reordered = true;
        count(st);
        return Added;
    }

private:
    void assign(int x, int p) {
        ord_[x] = p;
        at_[p] = x;
    }
    void count(Stats& st) {
        st.affected_vertices = dF_.size() + dB_.size();
        BENCH_COUNT(affected_vertices, st.affected_vertices);
        BENCH_COUNT(affected_edges, st.affected_edges);
    }

    int n_;
    std::vector<std::vector<int>> out_, in_;
    std::vector<int> ord_, at_;
    std::vector<int> visF_, visB_;
    int stamp_ = 0;
    std::vector<int> dF_, dB_, pool_, stack_;
};

}  // namespace ref
}  // namespace bench
