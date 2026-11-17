// include/critical_path.hpp -- shared critical-path engine (INTERFACE.md section 2, C1-C4).
// Definitions in src/critical/critical_path.cpp.
//
// State is a pair of vectors indexed by NodeId:
//   ef[v]   earliest finish: ef(v) = w(v) + max(0, max over in-neighbours p of ef(p))     (C1)
//   pred[v] an in-neighbour p with ef(p) == max over in-neighbours, or -1 if v has none   (C3)
//
// This header is about EF values ("largest ef first"). It has NOTHING to do with slack.
// The zero-slack "bottleneck" report is bench::top_k_bottlenecks in bench/critical_path.hpp
// and deliberately lives only there.
//
// Counters (optional, may be nullptr), per INTERFACE.md section 6:
//   v_visited / edge_scan   vertices visited / adjacency entries examined
//   cp_v_updated            vertices whose ef value actually changed
//   heap_ops                pushes/pops on BinaryHeap
// Sums of durations must fit in int64 (no overflow policy; see PROJECT_STATUS.md).
#ifndef BO_CRITICAL_PATH_HPP
#define BO_CRITICAL_PATH_HPP

#include <vector>

#include "graph.hpp"
#include "types.hpp"

namespace bo {
namespace cp {

// Full pass, Theta(V + E). `order` must be a valid topological order of g (T1, T2).
// Resizes and overwrites ef and pred. Used by Structure A.
void computeFull(const DiGraph& g, const std::vector<NodeId>& order,
                 std::vector<Weight>& ef, std::vector<NodeId>& pred, Counters* c = nullptr);

// Incremental pass. Precondition: ef/pred were correct (C1) for the graph before the update and
// sized g.noVertices() (a vertex added since then must already have an entry: call
// extendForNewVertex first); `pos` is the inverse of a valid topological order of the CURRENT g.
// `seeds` are the vertices whose in-edges or duration changed (head of an added/removed edge,
// or the vertex whose duration changed). Recomputes seeds and, transitively, only vertices
// whose ef changed, in topological order via a BinaryHeap keyed on pos.
// Cost O((delta_V + delta_E) log delta_V). Returns the number of vertices whose ef changed.
// Used by Structure B.
std::size_t propagate(const DiGraph& g, const std::vector<NodeId>& pos,
                      const std::vector<NodeId>& seeds,
                      std::vector<Weight>& ef, std::vector<NodeId>& pred, Counters* c = nullptr);

// Append the entry for a freshly added isolated vertex of weight w.
void extendForNewVertex(Weight w, std::vector<Weight>& ef, std::vector<NodeId>& pred);

// max over v of ef[v]; 0 when empty (C2). O(V).
Weight length(const std::vector<Weight>& ef);

// One critical path (C3, C4) by walking pred from a vertex with maximal ef. Empty if no vertices.
std::vector<NodeId> path(const std::vector<Weight>& ef, const std::vector<NodeId>& pred);

// Largest-ef-first: min(k, V) vertex ids sorted by ef descending, ties by smaller id.
// Heapify O(V) + k pops O(k log V). k <= 0 gives an empty vector.
// (Not the zero-slack bottleneck report; see header comment.)
std::vector<NodeId> topKByEF(const std::vector<Weight>& ef, int k, Counters* c = nullptr);

// Checks C1 and C3 against the graph. O(V + E). Writes the reason to *why on failure.
bool check(const DiGraph& g, const std::vector<Weight>& ef, const std::vector<NodeId>& pred,
           std::string* why = nullptr);

}  // namespace cp
}  // namespace bo
#endif
