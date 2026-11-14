#ifndef BO_ORACLE_HPP
#define BO_ORACLE_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Define project types safely per INTERFACE.md specifications without modifying include/types.hpp
#ifndef ONCE
#define ONCE
namespace bo {
    using Weight = int64_t;
    using NodeId = int32_t;
    enum class status { Ok, Duplicate, Invalid, Cycle, Invlaid = Invalid };

    struct Counters {
        int v_visited    = 0;
        int edge_scan    = 0;
        int v_reordered  = 0;
        int cp_v_updated = 0;
        int heap_ops     = 0;
    };

    inline const char* toString(status s) {
        switch (s) {
            case status::Ok: return "Ok";
            case status::Duplicate: return "DUP";
            case status::Invalid: return "BAD";
            case status::Cycle: return "CYCLE";
        }
        return "BAD";
    }
}
#endif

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
                           std::vector<NodeId>& order);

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

// Ground-truth simple cycle extractor using 3-color DFS back-edge detection.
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

    char* name() override {
        return const_cast<char*>("oracle");
    }

    NodeId addTask(Weight w) override;
    status addEdge(NodeId u, NodeId v) override;
    status removeEdge(NodeId u, NodeId v) override;
    status setDuration(NodeId v, Weight w) override;

    int noTasks() override;
    int noEdges() override;
    std::vector<NodeId> topo_order() override;
    Weight earliest_finish(NodeId v) override;
    Weight criticalLen() override;
    std::vector<NodeId> critical_path() override;
    std::vector<NodeId> top_k_critical(int k) override;

    Counters& counters() override {
        return counters_;
    }
    void reset() override;
    bool checkInvariants(std::string* why) override;

private:
    bool valid(NodeId v) const {
        return v >= 0 && v < static_cast<int>(W_.size());
    }
    bool hasEdge(NodeId u, NodeId v) const;
    bool reaches(NodeId from, NodeId to) const;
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
