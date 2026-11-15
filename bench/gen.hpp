// bench/gen.hpp -- seeded random DAG generators for the experiments.
//
// Every DAG is built against a hidden random ranking `rank` (rank[v] = position in some
// topological order) and every edge goes from lower to higher rank, so the graph is acyclic
// by construction. Vertex ids are a random relabelling, so id order != topological order.
//
// Reproducibility: every random decision is derived from std::mt19937_64 output only (whose
// sequence is fixed by the C++ standard). std::shuffle and the <random> distributions are NOT
// used, because their algorithms are implementation-defined and would give different graphs
// under libstdc++ and libc++. The same (n, m, alpha, seed, max_dur) therefore gives the same
// graph on any conforming toolchain, except that alpha != 0 also goes through std::pow, whose
// last bit may differ between math libraries (alpha == 0 involves no floating point at all).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <random>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

#include "graph.hpp"

namespace bench {

struct GenResult {
    Graph g;
    std::vector<int> rank;  // hidden topological rank of every vertex id
};

inline uint64_t edge_key(int u, int v) { return (static_cast<uint64_t>(u) << 32) | static_cast<uint32_t>(v); }

// Number of distinct edges a DAG on n vertices can have: n(n-1)/2 (every pair, one direction).
inline uint64_t max_dag_edges(int n) {
    return n < 2 ? 0 : static_cast<uint64_t>(n) * static_cast<uint64_t>(n - 1) / 2;
}

// Uniform double in [0, 1) from the top 53 bits of one generator output (portable).
inline double unit_double(std::mt19937_64& rng) { return static_cast<double>(rng() >> 11) * (1.0 / 9007199254740992.0); }

// Fisher-Yates shuffle driven directly by rng() (portable replacement for std::shuffle).
// The modulo bias is below 2^-32 for ranges this small and irrelevant for benchmark inputs.
inline void shuffle_labels(std::vector<int>& a, std::mt19937_64& rng) {
    for (size_t i = a.size(); i > 1; --i) std::swap(a[i - 1], a[static_cast<size_t>(rng() % i)]);
}

// Target in-degree skew: alpha = 0 is uniform; larger alpha concentrates dependencies on a few
// hub tasks (P(rank-from-the-end r) proportional to (r+1)^-alpha). Tail vertices are the hubs so
// they can actually collect many prerequisites. Durations are uniform in [1, max_dur].
//
// Returns up to m distinct edges: m is first clamped to n(n-1)/2, and with a large alpha the hubs
// run out of distinct sources, so the result can contain fewer than m edges (callers must
// record the actual g.m, as bench_main does). Throws std::invalid_argument for n < 0,
// alpha < 0 or non-finite alpha, or max_dur < 1.
inline GenResult skewed_dag(int n, size_t m, double alpha, uint64_t seed, int64_t max_dur = 100) {
    if (n < 0) throw std::invalid_argument("skewed_dag: n must be >= 0");
    if (!std::isfinite(alpha) || alpha < 0) throw std::invalid_argument("skewed_dag: alpha must be finite and >= 0");
    if (max_dur < 1) throw std::invalid_argument("skewed_dag: max_dur must be >= 1");
    std::mt19937_64 rng(seed);
    GenResult r{Graph(n), std::vector<int>(n)};
    std::vector<int> label(n);  // label[position] = vertex id
    std::iota(label.begin(), label.end(), 0);
    shuffle_labels(label, rng);
    for (int p = 0; p < n; ++p) r.rank[label[p]] = p;
    for (int v = 0; v < n; ++v) r.g.dur[v] = 1 + static_cast<int64_t>(rng() % static_cast<uint64_t>(max_dur));
    if (n < 2) return r;  // no edge is possible
    m = static_cast<size_t>(std::min<uint64_t>(m, max_dag_edges(n)));

    // Cumulative weights for the hub distribution over target positions n-1, n-2, ...
    std::vector<double> cum(n);
    double acc = 0;
    for (int i = 0; i < n; ++i) {
        acc += alpha == 0 ? 1.0 : std::pow(i + 1.0, -alpha);
        cum[i] = acc;
    }

    std::unordered_set<uint64_t> seen;
    seen.reserve(m * 2);
    size_t attempts = 0, max_attempts = 50 * m + 1000;
    while (r.g.m < m && attempts++ < max_attempts) {
        int i = static_cast<int>(std::lower_bound(cum.begin(), cum.end(), unit_double(rng) * acc) - cum.begin());
        if (i >= n) i = n - 1;
        int tp = n - 1 - i;  // target position
        if (tp == 0) continue;
        int sp = static_cast<int>(rng() % tp);  // source position < target position
        int u = label[sp], v = label[tp];
        if (!seen.insert(edge_key(u, v)).second) continue;
        r.g.add_edge(u, v);
    }
    return r;
}

inline GenResult random_dag(int n, size_t m, uint64_t seed) { return skewed_dag(n, m, 0.0, seed); }

// Draw one new random acyclic edge (consistent with the hidden ranking) not already in `seen`,
// and insert it into `seen`. `rank` supplies only the vertex count; `label` maps positions to ids
// (see label_from_rank). Uses rejection sampling, so it gets slower as the graph approaches
// completeness. Throws std::length_error when every possible edge is already in `seen`
// (previously this situation looped forever).
inline std::pair<int, int> random_new_edge(const std::vector<int>& rank, const std::vector<int>& label,
                                           std::unordered_set<uint64_t>& seen, std::mt19937_64& rng) {
    const int n = static_cast<int>(rank.size());
    if (seen.size() >= max_dag_edges(n)) throw std::length_error("random_new_edge: no new acyclic edge is left");
    while (true) {
        int a = static_cast<int>(rng() % static_cast<uint64_t>(n));
        int b = static_cast<int>(rng() % static_cast<uint64_t>(n));
        if (a == b) continue;
        if (a > b) std::swap(a, b);  // positions: a < b
        int u = label[a], v = label[b];
        if (seen.insert(edge_key(u, v)).second) return {u, v};
    }
}

inline std::vector<int> label_from_rank(const std::vector<int>& rank) {
    std::vector<int> label(rank.size());
    for (size_t v = 0; v < rank.size(); ++v) label[rank[v]] = static_cast<int>(v);
    return label;
}

inline int max_indegree(const Graph& g) {
    size_t mx = 0;
    for (int v = 0; v < g.n; ++v) mx = std::max(mx, g.in[v].size());
    return static_cast<int>(mx);
}

}  // namespace bench
