#ifndef BO_STRUCTURE_A_HPP
#define BO_STRUCTURE_A_HPP

#include "../../include/buildGraph.hpp"
#include "../../include/graph.hpp"
#include "../../include/types.hpp"
#include "kahn.hpp"
#include <vector>
#include <string>
#include <algorithm>
#include <utility>
#include <stdexcept>

namespace bench { struct Backend; }

namespace bo {

class StructureA : public BuildGraph {
private:
    friend struct bench::Backend;

    DiGraph graph;
    Counters perf_counters;

    // Cached results so getters do not recompute after every query.
    std::vector<NodeId> current_topo_order;
    std::vector<Weight> earliest_start;
    std::vector<Weight> latest_start;
    std::vector<Weight> slack_values;
    std::vector<NodeId> current_critical_path;
    std::string last_cycle;
    std::vector<NodeId> last_cycle_vertices;
    KahnMode mode = KahnMode::MinHeap;
    Weight max_critical_length = 0;

    bool changed = true; // True if graph was modified and needs recomputation

    bool kahns_algo(std::string* why) {
        std::vector<NodeId> order, cycle;
        if(!kahn_order(graph, order, cycle, perf_counters, mode)){
            last_cycle_vertices = std::move(cycle);
            if(why) *why = cycle_string(last_cycle_vertices);
            return false;
        }
        current_topo_order = std::move(order);
        return true;
    }

    // ---------------------------------------------------------
    // Core Logic: Critical Path Method
    // ---------------------------------------------------------
    void compute_critical_path() {
        int total_vertices = graph.noVertices();
        if (total_vertices == 0) {
            earliest_start.clear();
            latest_start.clear();
            slack_values.clear();
            max_critical_length = 0;
            current_critical_path.clear();
            return;
        }

        earliest_start.assign(total_vertices, 0);
        latest_start.assign(total_vertices, 0);
        slack_values.assign(total_vertices, 0);
        max_critical_length = 0;

        // Forward Pass: Compute Earliest Start (ES)
        for (NodeId u : current_topo_order) {
            Weight dur_u = graph.getWeight(u);
            perf_counters.cp_v_updated++;
            perf_counters.v_visited++;

            if (earliest_start[u] + dur_u > max_critical_length) {
                max_critical_length = earliest_start[u] + dur_u;
            }

            const auto& out_edges = graph.outNeighbours(u);
            for (NodeId v : out_edges) {
                perf_counters.edge_scan++;
                if (earliest_start[u] + dur_u > earliest_start[v]) {
                    earliest_start[v] = earliest_start[u] + dur_u;
                }
            }
        }

        // Backward Pass: Compute Latest Start (LS)
        for (int i = 0; i < total_vertices; i++) {
            latest_start[i] = max_critical_length - graph.getWeight(i);
        }

        for (int i = total_vertices - 1; i >= 0; i--) {
            NodeId u = current_topo_order[i];
            perf_counters.v_visited++;
            const auto& out_edges = graph.outNeighbours(u);
            for (NodeId v : out_edges) {
                perf_counters.edge_scan++;
                if (latest_start[v] - graph.getWeight(u) < latest_start[u]) {
                    latest_start[u] = latest_start[v] - graph.getWeight(u);
                }
            }
        }

        for (NodeId u = 0; u < total_vertices; ++u) {
            slack_values[u] = latest_start[u] - earliest_start[u];
        }

        // Reconstruct one valid critical path (where Slack == 0)
        current_critical_path.clear();
        NodeId current_critical_node = -1;

        // Find start of critical path
        for (NodeId u : current_topo_order) {
            if (slack_values[u] == 0 && graph.inNeighbours(u).empty()) {
                current_critical_node = u;
                break;
            }
        }

        while (current_critical_node != -1) {
            current_critical_path.push_back(current_critical_node);
            NodeId next_critical_node = -1;
            const auto& out_edges = graph.outNeighbours(current_critical_node);
            for (NodeId v : out_edges) {
                perf_counters.edge_scan++;
                if (slack_values[v] == 0 &&
                    earliest_start[v] == earliest_start[current_critical_node] + graph.getWeight(current_critical_node)) {
                    next_critical_node = v;
                    break;
                }
            }
            current_critical_node = next_critical_node;
        }
    }

    void update_internal_state_if_needed() {
        if (!changed) return;
        std::string dummy_why;
        if (kahns_algo(&dummy_why)) {
            compute_critical_path();
        }
        changed = false;
    }

    status insertEdgeAndOrder(NodeId u, NodeId v) {
        last_cycle.clear();
        last_cycle_vertices.clear();
        if (!graph.valid(u) || !graph.valid(v)) return status::Invalid;
        if (u == v) {
            last_cycle_vertices = {u, u};
            last_cycle = std::to_string(u) + " -> " + std::to_string(u);
            return status::Cycle;
        }
        if (graph.hasEdge(u, v)) return status::Duplicate;

        // Structure A handles cycles by inserting, checking, and rolling back if failed.
        status added = graph.addEdge(u, v);
        if (added != status::Ok) return added;

        std::string why;
        if (!kahns_algo(&why)) {
            // Cycle detected. Keep its trace and roll back the edge insertion.
            last_cycle = why;
            graph.removeEdge(u, v);
            return status::Cycle;
        }

        return status::Ok;
    }

    template<class BeforeCriticalPath>
    status insertEdgeWithMaintenance(NodeId u, NodeId v, BeforeCriticalPath before_critical_path) {
        status result = insertEdgeAndOrder(u, v);
        if (result == status::Ok) {
            before_critical_path();
            compute_critical_path();
            changed = false;
        }
        return result;
    }

public:
    StructureA() = default;
    explicit StructureA(KahnMode mode): mode(mode) {}

    // Load a static DAG once instead of doing V full passes while adding tasks.
    explicit StructureA(const DiGraph &initial, KahnMode mode = KahnMode::MinHeap)
        : graph(initial), mode(mode) {
        std::string why;
        if(!kahns_algo(&why)) throw std::invalid_argument("cyclic initial graph: "+why);
        compute_critical_path();
        changed = false;
    }

    // ---------------------------------------------------------
    // Inherited Interface Implementations
    // ---------------------------------------------------------

    const char* name() override {
        static char n[] = "A";
        return n;
    }

    NodeId addTask(Weight w) override {
        NodeId id = graph.addVertex(w);
        if(id!=-1){
            // The new id is larger than all existing ids and has no incident edges.
            if(mode==KahnMode::MinHeap) current_topo_order.push_back(id);
            else {
                std::string why;
                if(!kahns_algo(&why)) throw std::logic_error("isolated task created a cycle");
            }
            compute_critical_path();
            changed = false;
        }
        return id;
    }

    status addEdge(NodeId u, NodeId v) override {
        return insertEdgeWithMaintenance(u, v, [] {});
    }

    status removeEdge(NodeId u, NodeId v) override {
        status s = graph.removeEdge(u, v);
        if(s==status::Ok){
            std::string why;
            if(!kahns_algo(&why)) throw std::logic_error("deletion created a cycle");
            compute_critical_path();
            changed = false;
        }
        return s;
    }

    status setDuration(NodeId v, Weight w) override {
        status s = graph.setWeight(v, w);
        if(s==status::Ok){
            compute_critical_path();
            changed = false;
        }
        return s;
    }

    const std::string& lastCycle() const { return last_cycle; }
    const std::vector<NodeId>& lastCycleVertices() const { return last_cycle_vertices; }
    Weight earliestStart(NodeId v) const { return graph.valid(v) ? earliest_start[v] : -1; }
    Weight latestStart(NodeId v) const { return graph.valid(v) ? latest_start[v] : -1; }
    Weight slack(NodeId v) const { return graph.valid(v) ? slack_values[v] : -1; }

    int noTasks() override { return graph.noVertices(); }
    int noEdges() override { return graph.noEdges(); }

    std::vector<NodeId> topo_order() override {
        update_internal_state_if_needed();
        return current_topo_order;
    }

    Weight earliestFinish(NodeId v) override {
        if (!graph.valid(v)) return -1;
        update_internal_state_if_needed();
        // ef(v) = earliest_start(v) + duration(v)
        return earliest_start[v] + graph.getWeight(v);
    }

    Weight criticalLen() override {
        update_internal_state_if_needed();
        return max_critical_length;
    }

    std::vector<NodeId> criticalPath() override {
        update_internal_state_if_needed();
        return current_critical_path;
    }

    std::vector<NodeId> top_k_critical(int k) override {
        if (k <= 0) return {};
        update_internal_state_if_needed();
        std::vector<NodeId> result = current_topo_order;

        // Sort descending by earliest finish time (ef)
        std::sort(result.begin(), result.end(), [this](NodeId a, NodeId b) {
            Weight ef_a = earliest_start[a] + graph.getWeight(a);
            Weight ef_b = earliest_start[b] + graph.getWeight(b);
            return ef_a!=ef_b ? ef_a>ef_b : a<b;
        });

        if (result.size() > static_cast<size_t>(k)) result.resize(k);
        return result;
    }

    Counters& counters() override {
        return perf_counters;
    }

    // reset() is instrumentation-only; use a fresh instance for an empty graph.
    void reset() override { perf_counters = Counters{}; }

    bool checkInvariants(std::string* why) override {
        update_internal_state_if_needed();

        // First check base graph invariants
        if (!graph.checkInvariants(why)) return false;

        // Structure A specific: topo_order is a permutation of 0..V-1 (Invariant T1)
        if (current_topo_order.size() != (size_t)graph.noVertices()) {
            if (why) *why = "T1: Topo order size mismatch";
            return false;
        }

        std::vector<int> position(graph.noVertices(), -1);
        for (size_t i = 0; i < current_topo_order.size(); ++i) {
            NodeId v = current_topo_order[i];
            if (!graph.valid(v) || position[v] != -1) {
                if (why) *why = "T1: Topo order is not a permutation";
                return false;
            }
            position[v] = static_cast<int>(i);
        }

        for (NodeId u = 0; u < graph.noVertices(); ++u) {
            for (NodeId v : graph.outNeighbours(u)) {
                if (position[u] >= position[v]) {
                    if (why) *why = "T2/G5: Edge violates topological order";
                    return false;
                }
            }
        }

        if (earliest_start.size() != current_topo_order.size() ||
            latest_start.size() != current_topo_order.size() ||
            slack_values.size() != current_topo_order.size()) {
            if (why) *why = "C1: Critical-path cache size mismatch";
            return false;
        }

        Weight checked_critical_length = 0;
        for (NodeId v = 0; v < graph.noVertices(); ++v) {
            Weight expected_start = 0;
            for (NodeId p : graph.inNeighbours(v)) {
                expected_start = std::max(
                    expected_start, earliest_start[p] + graph.getWeight(p));
            }

            if (earliest_start[v] != expected_start ||
                slack_values[v] != latest_start[v] - earliest_start[v] ||
                slack_values[v] < 0) {
                if (why) *why = "C1: Earliest start or slack mismatch";
                return false;
            }

            Weight ef = earliest_start[v] + graph.getWeight(v);
            checked_critical_length = std::max(checked_critical_length, ef);
        }

        if (checked_critical_length != max_critical_length) {
            if (why) *why = "C2: Critical length mismatch";
            return false;
        }

        std::vector<Weight> expected_latest(graph.noVertices());
        for (NodeId v = 0; v < graph.noVertices(); ++v) {
            expected_latest[v] = max_critical_length - graph.getWeight(v);
        }
        for (int i = graph.noVertices() - 1; i >= 0; --i) {
            NodeId u = current_topo_order[i];
            for (NodeId v : graph.outNeighbours(u)) {
                expected_latest[u] = std::min(
                    expected_latest[u], expected_latest[v] - graph.getWeight(u));
            }
            if (latest_start[u] != expected_latest[u]) {
                if (why) *why = "C1: Latest start mismatch";
                return false;
            }
        }

        if (graph.noVertices() == 0) {
            if (!current_critical_path.empty() || max_critical_length != 0) {
                if (why) *why = "C2/C3: Empty graph has a nonempty critical path";
                return false;
            }
            return true;
        }

        if (current_critical_path.empty()) {
            if (why) *why = "C3: Missing critical path";
            return false;
        }

        Weight path_weight = 0;
        for (size_t i = 0; i < current_critical_path.size(); ++i) {
            NodeId v = current_critical_path[i];
            if (!graph.valid(v)) {
                if (why) *why = "C3: Critical path contains an invalid vertex";
                return false;
            }

            if (slack_values[v] != 0) {
                if (why) *why = "C3: Critical path contains a noncritical vertex";
                return false;
            }

            path_weight += graph.getWeight(v);
            if (i == 0) {
                if (earliest_start[v] != 0) {
                    if (why) *why = "C3: Critical path starts after time zero";
                    return false;
                }
                continue;
            }

            NodeId previous = current_critical_path[i - 1];
            if (!graph.hasEdge(previous, v) ||
                earliestFinish(v) != earliestFinish(previous) + graph.getWeight(v)) {
                if (why) *why = "C3: Critical path edge or EF recurrence is invalid";
                return false;
            }
        }

        if (earliestFinish(current_critical_path.back()) != max_critical_length ||
            path_weight != max_critical_length) {
            if (why) *why = "C4: Critical path weight does not equal critical length";
            return false;
        }
        return true;
    }
};

} // namespace bo
#endif
