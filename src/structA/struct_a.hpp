#ifndef BO_STRUCTURE_A_HPP
#define BO_STRUCTURE_A_HPP

#include "../../include/buildGraph.hpp"
#include "../../include/graph.hpp"
#include "../../include/types.hpp"
#include <vector>
#include <string>
#include <algorithm>
#include <utility>
#include <stdexcept>

namespace bo {

class StructureA : public BuildGraph {
private:
    DiGraph graph;
    Counters perf_counters;
    
    // Cached results so getters do not recompute after every query.
    std::vector<NodeId> current_topo_order;
    std::vector<Weight> earliest_start;
    std::vector<Weight> latest_start;
    std::vector<Weight> slack_values;
    std::vector<NodeId> current_critical_path;
    std::string last_cycle;
    Weight max_critical_length = 0;
    
    bool changed = true; // True if graph was modified and needs recomputation

    // ---------------------------------------------------------
    // Internal Min-Heap for Lexicographical Kahn's
    // ---------------------------------------------------------
    class min_heap {
    private:
        std::vector<NodeId> heap_data;
        Counters& counters;

        void sift_up(int index) {
            while (index > 0) {
                int parent = (index - 1) / 2;
                if (heap_data[parent] > heap_data[index]) {
                    std::swap(heap_data[parent], heap_data[index]);
                    index = parent;
                } else {
                    break;
                }
            }
        }

        void sift_down(int index) {
            int size = heap_data.size();
            while (true) {
                int left = 2 * index + 1;
                int right = 2 * index + 2;
                int smallest = index;

                if (left < size && heap_data[left] < heap_data[smallest]) smallest = left;
                if (right < size && heap_data[right] < heap_data[smallest]) smallest = right;

                if (smallest != index) {
                    std::swap(heap_data[index], heap_data[smallest]);
                    index = smallest;
                } else {
                    break;
                }
            }
        }

    public:
        min_heap(Counters& c) : counters(c) {}

        void push(NodeId v) {
            heap_data.push_back(v);
            counters.heap_ops++;
            sift_up(heap_data.size() - 1);
        }

        NodeId pop() {
            NodeId min_val = heap_data[0];
            heap_data[0] = heap_data.back();
            heap_data.pop_back();
            counters.heap_ops++;
            if (!heap_data.empty()) sift_down(0);
            return min_val;
        }

        bool is_empty() const { return heap_data.empty(); }
    };

    // ---------------------------------------------------------
    // Core Logic: Kahn's Algorithm & Cycle Extraction
    // ---------------------------------------------------------
    
    // Returns true if DAG, false if Cycle. 
    // If Cycle, populates 'why' with the simple cycle trace.
    bool kahns_algo(std::string* why) {
        int total_vertices = graph.noVertices();
        if (total_vertices == 0) return true;

        std::vector<int> working_in_degree(total_vertices, 0);
        min_heap ready_heap(perf_counters);
        std::vector<NodeId> topo;
        topo.reserve(total_vertices);

        // Calculate initial in-degrees
        for (int u = 0; u < total_vertices; u++) {
            const auto& out_edges = graph.outNeighbours(u); 
            for (NodeId v : out_edges) {
                working_in_degree[v]++;
                perf_counters.edge_scan++;
            }
        }

        for (int i = 0; i < total_vertices; i++) {
            if (working_in_degree[i] == 0) ready_heap.push(i);
        }

        while (!ready_heap.is_empty()) {
            NodeId u = ready_heap.pop();
            topo.push_back(u);
            perf_counters.v_visited++;

            const auto& out_edges = graph.outNeighbours(u);
            for (NodeId v : out_edges) {
                working_in_degree[v]--;
                perf_counters.edge_scan++;
                if (working_in_degree[v] == 0) {
                    ready_heap.push(v);
                }
            }
        }

        if (topo.size() == (size_t)total_vertices) {
            current_topo_order = std::move(topo);
            perf_counters.v_reordered += total_vertices;
            return true;
        }

        // Cycle detected. Extract simple cycle via backward walk.
        if (why != nullptr) {
            *why = extract_simple_cycle(working_in_degree);
        }
        return false;
    }

    std::string extract_simple_cycle(const std::vector<int>& working_in_degree) {
        int total_vertices = graph.noVertices();
        int start_node = -1;
        
        for (int i = 0; i < total_vertices; i++) {
            if (working_in_degree[i] > 0) { start_node = i; break; }
        }
        if (start_node == -1) return "CYCLE";

        std::vector<NodeId> path;
        std::vector<int> position_in_path(total_vertices, -1);
        int current_node = start_node;

        while (true) {
            position_in_path[current_node] = path.size();
            path.push_back(current_node);
            perf_counters.v_visited++;

            int next_node = -1;
            const auto& in_edges = graph.inNeighbours(current_node);
            for (NodeId prev : in_edges) {
                perf_counters.edge_scan++;
                if (working_in_degree[prev] > 0) {
                    next_node = prev;
                    break;
                }
            }

            if (next_node == -1) return "CYCLE";

            if (position_in_path[next_node] != -1) {
                // Incoming edges walk backward, so reverse the cycle before printing it.
                std::vector<NodeId> cycle_nodes(
                    path.begin() + position_in_path[next_node], path.end());
                std::reverse(cycle_nodes.begin(), cycle_nodes.end());

                std::string cycle_str;
                for (NodeId node : cycle_nodes) {
                    cycle_str += std::to_string(node) + " -> ";
                }
                cycle_str += std::to_string(cycle_nodes.front());
                return cycle_str;
            }
            current_node = next_node;
        }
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
            if (slack_values[u] == 0 && earliest_start[u] == 0) {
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

public:
    StructureA() {}

    // ---------------------------------------------------------
    // Inherited Interface Implementations
    // ---------------------------------------------------------
    
    const char* name() override {
        static char n[] = "A";
        return n;
    }

    NodeId addTask(Weight w) override {
        NodeId id = graph.addVertex(w);
        if (id != -1) changed = true;
        return id;
    }

    status addEdge(NodeId u, NodeId v) override {
        last_cycle.clear();
        if (!graph.valid(u) || !graph.valid(v)) return status::Invalid;
        if (u == v) {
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

        // Successfully added and topologically sorted
        compute_critical_path();
        changed = false;
        return status::Ok;
    }

    status removeEdge(NodeId u, NodeId v) override {
        status s = graph.removeEdge(u, v);
        if (s == status::Ok) changed = true;
        return s;
    }

    status setDuration(NodeId v, Weight w) override {
        status s = graph.setWeight(v, w);
        if (s == status::Ok) changed = true;
        return s;
    }

    const std::string& lastCycle() const { return last_cycle; }

    int noTasks() override { return graph.noVertices(); }
    int noEdges() override { return graph.noEdges(); }

    std::vector<NodeId> topo_order() override {
        update_internal_state_if_needed();
        return current_topo_order;
    }

    Weight earliest_finish(NodeId v) override {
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
            return ef_a > ef_b; 
        });
        
        if (result.size() > static_cast<size_t>(k)) result.resize(k);
        return result;
    }

    Counters& counters() override {
        return perf_counters;
    }

    void reset() override {
        graph = DiGraph();
        perf_counters = Counters();
        current_topo_order.clear();
        current_critical_path.clear();
        last_cycle.clear();
        earliest_start.clear();
        latest_start.clear();
        slack_values.clear();
        max_critical_length = 0;
        changed = true;
    }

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
                earliest_finish(v) != earliest_finish(previous) + graph.getWeight(v)) {
                if (why) *why = "C3: Critical path edge or EF recurrence is invalid";
                return false;
            }
        }

        if (earliest_finish(current_critical_path.back()) != max_critical_length ||
            path_weight != max_critical_length) {
            if (why) *why = "C4: Critical path weight does not equal critical length";
            return false;
        }
        return true;
    }
};

} // namespace bo
#endif
