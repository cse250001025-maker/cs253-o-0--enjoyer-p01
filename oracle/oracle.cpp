#include "oracle.hpp"

#include <algorithm>
#include <limits>

namespace bo { 

// ----------------------------------------------------------------------------
// Naive O(V^2) Topological Sort (Linear Scan for In-Degree 0)
// ----------------------------------------------------------------------------
bool naive_topological_sort(int n,
                           const std::vector<std::vector<NodeId>>& out,
                           const std::vector<std::vector<NodeId>>& in,
                           std::vector<NodeId>& order,
                           Counters* count) {
    order.clear();
    if (n < 0 || out.size() != static_cast<size_t>(n) ||
        in.size() != static_cast<size_t>(n)) return false;
    std::vector<int> indeg(n, 0);
    for (const auto& neighbours : out) {
        for (NodeId v : neighbours) {
            if (count) ++count->edge_scan;
            if (v < 0 || v >= n) return false;
            ++indeg[v];
        }
    }
    if (n == 0) return true;
    order.reserve(n);

    std::vector<bool> removed(n, false);

    for (int step = 0; step < n; ++step) {
        int pick = -1;
        // Brute-force linear scan over all vertices to find one with in-degree 0
        for (int v = 0; v < n; ++v) {
            if (count) ++count->v_visited;
            if (!removed[v] && indeg[v] == 0) {
                pick = v;
                break;
            }
        }

        if (pick == -1) {
            // No vertex with in-degree 0 remains, but not all vertices removed -> Cycle!
            return false;
        }

        removed[pick] = true;
        order.push_back(pick);

        for (NodeId w : out[pick]) {
            if (count) ++count->edge_scan;
            --indeg[w];
        }
    }

    return static_cast<int>(order.size()) == n;
}

// ----------------------------------------------------------------------------
// Strict Simple Cycle Validator
// ----------------------------------------------------------------------------
bool validate_simple_cycle(int n,
                          const std::vector<std::vector<NodeId>>& out,
                          const std::vector<NodeId>& cycle,
                          std::string* why) {
    auto fail = [&](const std::string& msg) {
        if (why) *why = msg;
        return false;
    };

    if (n < 0 || out.size() != static_cast<size_t>(n))
        return fail("Invalid graph size");
    if (cycle.empty()) return fail("Cycle is empty");
    if (cycle.size() < 2) return fail("Cycle must contain at least 2 entries (v0, ..., v0)");

    // Must close on itself
    if (cycle.front() != cycle.back()) {
        return fail("Cycle does not close: front (" + std::to_string(cycle.front()) +
                    ") != back (" + std::to_string(cycle.back()) + ")");
    }

    size_t k = cycle.size() - 1; // number of edges
    // Check all intermediate vertices are distinct (no sub-cycles, no chain nodes)
    std::vector<bool> seen(n, false);
    for (size_t i = 0; i < k; ++i) {
        NodeId v = cycle[i];
        if (v < 0 || v >= n) {
            return fail("Vertex " + std::to_string(v) + " out of valid range [0, " + std::to_string(n) + ")");
        }
        if (seen[v]) {
            return fail("Duplicate vertex " + std::to_string(v) + " in cycle path (not a simple cycle)");
        }
        seen[v] = true;
    }

    // Verify every edge exists in the graph
    for (size_t i = 0; i < k; ++i) {
        NodeId u = cycle[i];
        NodeId v = cycle[i + 1];
        bool edge_exists = false;
        for (NodeId nxt : out[u]) {
            if (nxt == v) {
                edge_exists = true;
                break;
            }
        }
        if (!edge_exists) {
            return fail("Edge (" + std::to_string(u) + " -> " + std::to_string(v) + ") does not exist in graph");
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Invariants T1 & T2 Validator
// ----------------------------------------------------------------------------
bool validate_topological_order(int n,
                               const std::vector<std::vector<NodeId>>& out,
                               const std::vector<NodeId>& order,
                               std::string* why) {
    auto fail = [&](const std::string& msg) {
        if (why) *why = msg;
        return false;
    };

    if (n < 0 || out.size() != static_cast<size_t>(n))
        return fail("Invalid graph size");
    if (static_cast<int>(order.size()) != n) {
        return fail("T1 violation: order size " + std::to_string(order.size()) + " != V (" + std::to_string(n) + ")");
    }

    std::vector<int> pos(n, -1);
    for (int i = 0; i < n; ++i) {
        NodeId v = order[i];
        if (v < 0 || v >= n) return fail("T1 violation: invalid node id " + std::to_string(v));
        if (pos[v] != -1) return fail("T1 violation: duplicate node id " + std::to_string(v));
        pos[v] = i;
    }

    for (int u = 0; u < n; ++u) {
        for (NodeId v : out[u]) {
            if (v < 0 || v >= n) return fail("Invalid edge endpoint");
            if (pos[u] >= pos[v]) {
                return fail("T2 violation: edge " + std::to_string(u) + " -> " + std::to_string(v) +
                            " violates order (pos[" + std::to_string(u) + "]=" + std::to_string(pos[u]) +
                            " >= pos[" + std::to_string(v) + "]=" + std::to_string(pos[v]) + ")");
            }
        }
    }
    return true;
}

// ----------------------------------------------------------------------------
// Simple Cycle Extraction using 3-Color DFS
// ----------------------------------------------------------------------------
bool extract_simple_cycle(int n,
                          const std::vector<std::vector<NodeId>>& out,
                          std::vector<NodeId>& cycle) {
    cycle.clear();
    if (n < 0 || out.size() != static_cast<size_t>(n)) return false;
    for (const auto& edges : out)
        for (NodeId v : edges) if (v < 0 || v >= n) return false;
    std::vector<int> color(n, 0);  // 0: White, 1: Grey, 2: Black
    struct Frame { NodeId vertex; size_t next; };
    std::vector<Frame> stack;
    std::vector<int> active_position(n, -1);

    for (int s = 0; s < n; ++s) {
        if (color[s] != 0) continue;
        color[s] = 1;
        active_position[s] = 0;
        stack.push_back({s, 0});
        while (!stack.empty()) {
            NodeId u = stack.back().vertex;
            if (stack.back().next == out[u].size()) {
                color[u] = 2;
                active_position[u] = -1;
                stack.pop_back();
                continue;
            }
            NodeId v = out[u][stack.back().next++];
            if (color[v] == 1) {
                // A grey vertex is on the active path. Its suffix is the
                // simple cycle; ancestors before v belong only to the lead-in.
                for (size_t i = static_cast<size_t>(active_position[v]); i < stack.size(); ++i)
                    cycle.push_back(stack[i].vertex);
                cycle.push_back(v);
                return true;
            }
            if (color[v] == 0) {
                color[v] = 1;
                active_position[v] = static_cast<int>(stack.size());
                stack.push_back({v, 0});
            }
        }
    }
    return false;
}

// ============================================================================
// OracleGraph Implementation
// ============================================================================

OracleGraph::OracleGraph() = default;

void OracleGraph::reset() {
    counters_ = Counters{};
}

NodeId OracleGraph::addTask(Weight w) {
    if (w < 0 || W_.size() >= static_cast<size_t>(std::numeric_limits<NodeId>::max())) return -1;
    NodeId id = static_cast<NodeId>(W_.size());
    W_.push_back(w);
    out_.emplace_back();
    in_.emplace_back();
    full_recompute();
    return id;
}

bool OracleGraph::hasEdge(NodeId u, NodeId v) const {
    if (!valid(u) || !valid(v)) return false;
    for (NodeId x : out_[u]) {
        if (x == v) return true;
    }
    return false;
}

bool OracleGraph::reaches(NodeId from, NodeId to) {
    if (!valid(from) || !valid(to)) return false;
    if (from == to) return true;
    std::vector<bool> seen(W_.size(), false);
    std::vector<NodeId> q;
    q.push_back(from);
    seen[from] = true;

    for (size_t head = 0; head < q.size(); ++head) {
        NodeId curr = q[head];
        ++counters_.v_visited;
        if (curr == to) return true;
        for (NodeId nxt : out_[curr]) {
            ++counters_.edge_scan;
            if (!seen[nxt]) {
                seen[nxt] = true;
                q.push_back(nxt);
            }
        }
    }
    return false;
}

status OracleGraph::addEdge(NodeId u, NodeId v) {
    // Exact precedence specified in INTERFACE.md:
    // 1. u or v not in [0, V): Invalid
    if (!valid(u) || !valid(v)) return status::Invalid;
    // 2. u == v: Cycle (Self-loops are cycles)
    if (u == v) return status::Cycle;
    // 3. edge exists: Duplicate
    if (hasEdge(u, v)) return status::Duplicate;
    // 4. v already reaches u: Cycle
    if (reaches(v, u)) return status::Cycle;

    // Insert edge
    out_[u].push_back(v);
    in_[v].push_back(u);
    ++edges_;

    // Full recomputation ground-truth
    full_recompute();
    return status::Ok;
}

status OracleGraph::removeEdge(NodeId u, NodeId v) {
    if (!valid(u) || !valid(v) || !hasEdge(u, v)) return status::Invalid;

    auto it_out = std::find(out_[u].begin(), out_[u].end(), v);
    if (it_out != out_[u].end()) out_[u].erase(it_out);

    auto it_in = std::find(in_[v].begin(), in_[v].end(), u);
    if (it_in != in_[v].end()) in_[v].erase(it_in);

    --edges_;
    full_recompute();
    return status::Ok;
}

status OracleGraph::setDuration(NodeId v, Weight w) {
    if (!valid(v) || w < 0) return status::Invalid;
    W_[v] = w;
    full_recompute();
    return status::Ok;
}

int OracleGraph::noTasks() { return static_cast<int>(W_.size()); }
int OracleGraph::noEdges() { return edges_; }

std::vector<NodeId> OracleGraph::topo_order() { return order_; }

Weight OracleGraph::earliestFinish(NodeId v) {
    if (!valid(v)) return -1;
    return ef_[v];
}

Weight OracleGraph::criticalLen() { return critical_length_; }

std::vector<NodeId> OracleGraph::criticalPath() { return critical_path_; }

std::vector<NodeId> OracleGraph::top_k_critical(int k) {
    if (k <= 0) return {};
    std::vector<NodeId> ids(W_.size());
    for (size_t i = 0; i < ids.size(); ++i) ids[i] = static_cast<NodeId>(i);

    // Sort by descending earliest finish time
    std::sort(ids.begin(), ids.end(), [this](NodeId a, NodeId b) {
        if (ef_[a] != ef_[b]) return ef_[a] > ef_[b];
        return a < b;
    });

    if (k > 0 && static_cast<size_t>(k) < ids.size()) {
        ids.resize(k);
    }
    return ids;
}

void OracleGraph::full_recompute() {
    int n = static_cast<int>(W_.size());
    order_.clear();
    ef_.assign(n, 0);
    critical_length_ = 0;
    critical_path_.clear();

    if (n == 0) return;

    // 1. Run naive O(V^2) topological sort
    bool ok = naive_topological_sort(n, out_, in_, order_, &counters_);
    if (!ok) return;

    counters_.v_reordered += n;

    // 2. Relax outgoing edges in topological order, keeping the maximum.
    // Before u is processed ef_[u] holds ES(u); afterwards it holds EF(u).
    // As in INTERFACE.md, all path sums must fit Weight.
    std::vector<NodeId> parent(n, -1);
    NodeId end_node = -1;
    for (NodeId u : order_) {
        ef_[u] += W_[u];
        ++counters_.v_visited;
        ++counters_.cp_v_updated;
        critical_length_ = std::max(critical_length_, ef_[u]);
        if (out_[u].empty() && (end_node == -1 || ef_[u] > ef_[end_node]))
            end_node = u;
        for (NodeId v : out_[u]) {
            ++counters_.edge_scan;
            if (parent[v] == -1 || ef_[u] > ef_[v]) {
                ef_[v] = ef_[u];
                parent[v] = u;
            }
        }
    }

    // 3. Follow tight predecessor edges. Keeping zero-length predecessors
    // gives a complete source-to-sink path even when every duration is zero.
    for (NodeId u = end_node; u != -1; u = parent[u])
        critical_path_.push_back(u);
    std::reverse(critical_path_.begin(), critical_path_.end());
}

bool OracleGraph::checkInvariants(std::string* why) {
    auto fail = [&](const std::string& msg) {
        if (why) *why = msg;
        return false;
    };

    int n = static_cast<int>(W_.size());
    int sum_out = 0, sum_in = 0;

    // G1 - G4
    for (int v = 0; v < n; ++v) {
        if (W_[v] < 0) return fail("G4: negative weight at " + std::to_string(v));
        sum_out += out_[v].size();
        sum_in += in_[v].size();

        for (size_t i = 0; i < out_[v].size(); ++i) {
            NodeId u = out_[v][i];
            if (!valid(u)) return fail("G1: out-neighbour out of range");
            if (u == v) return fail("G2: self-loop at " + std::to_string(v));
            for (size_t j = i + 1; j < out_[v].size(); ++j) {
                if (out_[v][j] == u) return fail("G2: duplicate edge (" + std::to_string(v) + "->" + std::to_string(u) + ")");
            }
            if (std::find(in_[u].begin(), in_[u].end(), v) == in_[u].end()) {
                return fail("G1: edge missing from in-list");
            }
        }
    }
    if (sum_out != edges_ || sum_in != edges_) {
        return fail("G3: degree sums differ from E");
    }

    // G5: Graph must be acyclic
    std::vector<NodeId> test_order;
    if (!naive_topological_sort(n, out_, in_, test_order)) {
        return fail("G5: graph contains a cycle");
    }

    // T1 & T2
    if (!validate_topological_order(n, out_, order_, why)) {
        return false;
    }

    // C1: ef(v) = w(v) + max(0, max over in-neighbours)
    for (int v = 0; v < n; ++v) {
        Weight max_p = 0;
        for (NodeId p : in_[v]) {
            if (ef_[p] > max_p) max_p = ef_[p];
        }
        if (ef_[v] != W_[v] + max_p) {
            return fail("C1: ef violation at " + std::to_string(v));
        }
    }

    // C2: criticalLen() = max over v of ef(v)
    Weight expected_len = 0;
    for (int v = 0; v < n; ++v) {
        if (ef_[v] > expected_len) expected_len = ef_[v];
    }
    if (critical_length_ != expected_len) {
        return fail("C2: criticalLen mismatch");
    }

    // C3 & C4: Critical path validation
    if (n == 0) {
        if (!critical_path_.empty()) return fail("C3: non-empty path for empty graph");
    } else {
        if (critical_path_.empty()) return fail("C3: empty critical path");
        Weight path_weight = 0;
        for (size_t i = 0; i < critical_path_.size(); ++i) {
            NodeId u = critical_path_[i];
            path_weight += W_[u];
            if (i > 0) {
                NodeId prev = critical_path_[i - 1];
                if (!hasEdge(prev, u)) return fail("C3: path edge missing (" + std::to_string(prev) + "->" + std::to_string(u) + ")");
                if (ef_[u] != ef_[prev] + W_[u]) return fail("C3: tight edge condition failed");
            } else {
                if (ef_[u] != W_[u]) return fail("C3: path does not start at root with ef == weight");
            }
        }
        if (path_weight != critical_length_) {
            return fail("C4: critical path weight sum (" + std::to_string(path_weight) +
                        ") != criticalLen (" + std::to_string(critical_length_) + ")");
        }
    }

    return true;
}

std::unique_ptr<BuildGraph> make_oracle() {
    return std::make_unique<OracleGraph>();
}

}  // namespace bo
