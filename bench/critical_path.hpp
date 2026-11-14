// bench/critical_path.hpp -- critical path of a task DAG (INTERFACE.md: critical_path).
//
// Forward pass : relax outgoing edges in topological order, keeping the maximum
//                  ES[v] = max over prerequisites u of EF[u],  EF[u] = ES[u] + dur[u]
// Backward pass: relax incoming edges in reverse topological order, keeping the minimum
//                  LF[u] = min over dependents v of LS[v],     LS[u] = LF[u] - dur[u]
// slack[v] = LS[v] - ES[v]; v is critical exactly when slack[v] == 0.
// Total cost Theta(V + E). No shortest-path routine, no recursion. Durations are int64; the
// an unrepresentable path length is rejected with an error before addition.
//
// Duplicate edges are harmless (they relax the same values twice). Zero-duration tasks are
// allowed; a task with slack 0 lies on at least one longest source->sink path.
//
// Representative path (assumption, to be confirmed in INTERFACE.md): a maximal path
// source -> sink made only of critical tasks and critical edges (EF[u] == ES[v]); among all
// such paths the lexicographically smallest id sequence, found greedily (smallest critical
// source, then smallest critical dependent at each step).
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <limits>
#include <utility>
#include <vector>

#include "binary_heap.hpp"
#include "counters.hpp"
#include "graph.hpp"

namespace bench {

struct CriticalPathResult {
    bool ok = false;
    std::string error;  // set when ok == false (invalid order); never a default result
    int64_t project_duration = 0;
    std::vector<int64_t> es, ef, ls, slack;
    std::vector<int> critical_tasks;  // ascending ids
    std::vector<int> path;            // representative critical path
};

// Returns "" when `order` is a valid topological order of g and every duration is nonnegative;
// otherwise a message saying what is wrong. Cost Theta(V + E); not counted in any counter.
inline std::string validate_order(const Graph& g, const std::vector<int>& order) {
    const int n = g.n;
    if (n < 0 || g.out.size() != static_cast<size_t>(n) || g.in.size() != static_cast<size_t>(n)) return "invalid graph dimensions";
    if (static_cast<int>(g.dur.size()) != n) return "duration vector does not have one entry per task";
    for (int v = 0; v < n; ++v)
        if (g.dur[v] < 0) return "negative duration";
    if (static_cast<int>(order.size()) != n) return "order does not contain every task exactly once";
    std::vector<int> pos(n, -1);
    for (int i = 0; i < n; ++i) {
        int v = order[i];
        if (v < 0 || v >= n || pos[v] != -1) return "order is not a permutation of the tasks";
        pos[v] = i;
    }
    for (int u = 0; u < n; ++u)
        for (int v : g.out[u])
            if (v < 0 || v >= n || pos[u] >= pos[v]) return "invalid dependency or order";
    // Validate reverse adjacency too: the backward pass must use the same edges.
    std::vector<std::vector<int>> expected(n);
    for (int u = 0; u < n; ++u)
        for (int v : g.out[u]) expected[v].push_back(u);
    // Compare multisets in linear time without depending on adjacency ordering.
    std::vector<int64_t> counts(n, 0);
    for (int v = 0; v < n; ++v) {
        for (int u : expected[v]) ++counts[u];
        for (int u : g.in[v]) {
            if (u < 0 || u >= n) return "invalid incoming dependency";
            --counts[u];
        }
        for (int u : expected[v]) if (counts[u] != 0) return "adjacency lists disagree";
        for (int u : g.in[v]) if (counts[u] != 0) return "adjacency lists disagree";
    }
    return "";
}

// Same result as critical_path() but WITHOUT validating its input: the caller guarantees
// validate_order(g, order).empty(). Exists so the benchmark can time the two passes alone;
// application code should call critical_path().
inline CriticalPathResult critical_path_unchecked(const Graph& g, const std::vector<int>& order) {
    CriticalPathResult r;
    const int n = g.n;

    r.es.assign(n, 0);
    r.ef.assign(n, 0);
    r.ls.assign(n, 0);
    r.slack.assign(n, 0);

    // Forward pass.
    int64_t L = 0;
    for (int u : order) {
        BENCH_COUNT(vertices_processed, 1);
        if (g.dur[u] > std::numeric_limits<int64_t>::max() - r.es[u]) {
            CriticalPathResult failed;
            failed.error = "critical path duration exceeds int64 range";
            return failed;
        }
        r.ef[u] = r.es[u] + g.dur[u];
        L = std::max(L, r.ef[u]);
        for (int v : g.out[u]) {
            BENCH_COUNT(edges_relaxed, 1);
            r.es[v] = std::max(r.es[v], r.ef[u]);
        }
    }
    r.project_duration = L;

    // Backward pass (reverse topological order), LF starts at L for every task.
    std::vector<int64_t> lf(n, L);
    for (int i = n - 1; i >= 0; --i) {
        int u = order[i];
        BENCH_COUNT(vertices_processed, 1);
        r.ls[u] = lf[u] - g.dur[u];
        for (int p : g.in[u]) {
            BENCH_COUNT(edges_relaxed, 1);
            lf[p] = std::min(lf[p], r.ls[u]);
        }
    }

    for (int v = 0; v < n; ++v) {
        r.slack[v] = r.ls[v] - r.es[v];
        if (r.slack[v] == 0) r.critical_tasks.push_back(v);  // ascending by construction
    }

    // Representative path.
    int cur = -1;
    for (int v : r.critical_tasks)
        if (g.in[v].empty()) {
            cur = v;
            break;
        }
    while (cur != -1) {
        r.path.push_back(cur);
        int next = -1;
        for (int w : g.out[cur])
            if (r.slack[w] == 0 && r.ef[cur] == r.es[w] && (next == -1 || w < next)) next = w;
        cur = next;
    }
    r.ok = true;
    return r;
}

// Critical path of g given a topological order. An invalid order or a negative duration yields
// ok == false with an explanatory error -- never a default or partial result.
inline CriticalPathResult critical_path(const Graph& g, const std::vector<int>& order) {
    std::string err = validate_order(g, order);
    if (!err.empty()) {
        CriticalPathResult r;
        r.error = std::move(err);
        return r;
    }
    return critical_path_unchecked(g, order);
}

// Interface query: all tasks ranked by earliest finish, distinct from duration bottlenecks.
inline std::vector<int> top_k_critical(const CriticalPathResult& r, size_t k) {
    if (!r.ok) return {};
    struct Higher {
        const std::vector<int64_t>* ef;
        bool operator()(int a, int b) const {
            return (*ef)[a] != (*ef)[b] ? (*ef)[a] > (*ef)[b] : a < b;
        }
    };
    BinaryHeap<int, Higher> heap{Higher{&r.ef}};
    std::vector<int> ids;
    for (size_t v = 0; v < r.ef.size(); ++v) ids.push_back(static_cast<int>(v));
    heap.build(std::move(ids));
    std::vector<int> result;
    while (result.size() < k && !heap.empty()) result.push_back(heap.pop());
    return result;
}

// Bottleneck report: the k critical tasks with the longest durations (ties: smaller id first),
// taken from a max-heap built over the critical tasks. Cost O(c + k log c), c = #critical tasks.
inline std::vector<int> top_k_bottlenecks(const Graph& g, const CriticalPathResult& r, size_t k) {
    struct Higher {
        const std::vector<int64_t>* dur;
        bool operator()(int a, int b) const {
            return (*dur)[a] != (*dur)[b] ? (*dur)[a] > (*dur)[b] : a < b;
        }
    };
    BinaryHeap<int, Higher> heap{Higher{&g.dur}};
    heap.build(r.critical_tasks);
    std::vector<int> top;
    while (top.size() < k && !heap.empty()) top.push_back(heap.pop());
    return top;
}

}  // namespace bench
