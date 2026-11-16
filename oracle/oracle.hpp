#ifndef BO_ORACLE_HPP
#define BO_ORACLE_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../include/buildGraph.hpp"

namespace bo {

// ============================================================================
// Standalone Oracle Verification Utilities
// ============================================================================

// Naive O(V^2) topological sort: repeatedly scans all vertices linearly
// to find an unpicked vertex with in-degree 0.
// Returns true if a full topological order was found; false if a cycle exists.
bool naive_topological_sort(int n,
                           const std::vector<std::vector<NodeId>>& out,
                           const std::vector<std::vector<NodeId>>& in,
                           std::vector<NodeId>& order,
                           Counters* count = nullptr);

// Strict Simple Cycle Validator:
// Accepts ONLY an elementary simple cycle: v0 -> v1 -> ... -> vk-1 -> v0.
// Rejects dangling chain vertices, self-loops (unless k=1), and sub-cycles.
bool validate_simple_cycle(int n,
                          const std::vector<std::vector<NodeId>>& out,
                          const std::vector<NodeId>& cycle,
                          std::string* why = nullptr);

// Invariant T1 & T2 validator for any topological order
bool validate_topological_order(int n,
                               const std::vector<std::vector<NodeId>>& out,
                               const std::vector<NodeId>& order,
                               std::string* why = nullptr);

// Independent simple cycle extractor using iterative 3-color DFS back-edge detection.
// Searches all components and avoids recursive-stack overflow on long chains.
// Returns true and fills cycle with a pure simple cycle if one exists.
bool extract_simple_cycle(int n,
                          const std::vector<std::vector<NodeId>>& out,
                          std::vector<NodeId>& cycle);

// ============================================================================
// OracleGraph: Reference BuildGraph implementation with full recomputation
// ============================================================================
class OracleGraph : public BuildGraph {
public:
    OracleGraph();
    ~OracleGraph() override = default;

    const char* name() override {
        return "oracle";
    }

    NodeId addTask(Weight w) override;
    status addEdge(NodeId u, NodeId v) override;
    status removeEdge(NodeId u, NodeId v) override;
    status setDuration(NodeId v, Weight w) override;

    int noTasks() override;
    int noEdges() override;
    std::vector<NodeId> topo_order() override;
    Weight earliestFinish(NodeId v) override;
    Weight criticalLen() override;
    std::vector<NodeId> criticalPath() override;
    std::vector<NodeId> top_k_critical(int k) override;

    Counters& counters() override {
        return counters_;
    }
    void reset() override; // Counters only; obtain an empty graph from make_oracle().
    bool checkInvariants(std::string* why) override;

private:
    bool valid(NodeId v) const {
        return v >= 0 && v < static_cast<int>(W_.size());
    }
    bool hasEdge(NodeId u, NodeId v) const;
    bool reaches(NodeId from, NodeId to);
    void full_recompute();

    std::vector<Weight> W_;
    std::vector<std::vector<NodeId>> out_;
    std::vector<std::vector<NodeId>> in_;
    int edges_ = 0;

    std::vector<NodeId> order_;
    std::vector<Weight> ef_;
    Weight critical_length_ = 0;
    std::vector<NodeId> critical_path_;

    Counters counters_;
};

// Factory function used by app/main.cpp and test harnesses
std::unique_ptr<BuildGraph> make_oracle();

}  // namespace bo

#endif  // BO_ORACLE_HPP
