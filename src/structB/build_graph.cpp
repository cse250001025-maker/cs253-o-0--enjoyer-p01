#include "struct_b.hpp"
#include "../../include/buildGraph.hpp"
#include "../../bench/critical_path.hpp"
#include <stdexcept>

namespace bo {
namespace {
// Application adapter: retain B's incremental order and reuse the available
// full critical-path engine. Incremental critical-path propagation is separate work.
class StructureB final : public BuildGraph {
    DiGraph graph;
    Counters count;
    IncrementalTopo topo{graph, count};
    std::vector<NodeId> cycle;
    bench::CriticalPathResult cp;
    bool dirty = true;

    void refresh() {
        if (!dirty) return;
        bench::Graph snapshot(graph.noVertices());
        for (NodeId u = 0; u < graph.noVertices(); ++u) {
            snapshot.dur[u] = graph.getWeight(u);
            for (NodeId v : graph.outNeighbours(u)) snapshot.add_edge(u, v);
        }
        cp = bench::critical_path(snapshot, topo.order());
        if (!cp.ok) throw std::logic_error(cp.error);
        count.cp_v_updated += graph.noVertices();
        count.v_visited += 2ULL * graph.noVertices();
        count.edge_scan += 2ULL * graph.noEdges();
        for (NodeId u : cp.path) count.edge_scan += graph.outNeighbours(u).size();
        dirty = false;
    }

public:
    StructureB() { topo.initialize(cycle); }
    const char* name() override { return "B"; }
    NodeId addTask(Weight w) override {
        NodeId v = topo.addTask(w);
        if (v >= 0) dirty = true;
        return v;
    }
    status addEdge(NodeId u, NodeId v) override {
        status s = topo.addEdge(u, v, cycle);
        if (s == status::Ok) dirty = true;
        return s;
    }
    status removeEdge(NodeId u, NodeId v) override {
        status s = graph.removeEdge(u, v);
        if (s == status::Ok) dirty = true;
        return s;
    }
    status setDuration(NodeId v, Weight w) override {
        status s = graph.setWeight(v, w);
        if (s == status::Ok) dirty = true;
        return s;
    }
    int noTasks() override { return graph.noVertices(); }
    int noEdges() override { return graph.noEdges(); }
    std::vector<NodeId> topo_order() override { return topo.order(); }
    Weight earliest_finish(NodeId v) override {
        if (!graph.valid(v)) return -1;
        refresh();
        return cp.ef[v];
    }
    Weight criticalLen() override { refresh(); return cp.project_duration; }
    std::vector<NodeId> criticalPath() override { refresh(); return cp.path; }
    std::vector<NodeId> top_k_critical(int k) override {
        if (k <= 0) return {};
        refresh();
        auto ids = topo.order();
        std::sort(ids.begin(), ids.end(), [this](NodeId a, NodeId b) {
            return cp.ef[a] != cp.ef[b] ? cp.ef[a] > cp.ef[b] : a < b;
        });
        if (ids.size() > static_cast<std::size_t>(k)) ids.resize(k);
        return ids;
    }
    Counters& counters() override { return count; }
    void reset() override {
        graph = DiGraph{};
        count = Counters{};
        topo.initialize(cycle);
        cp = {};
        dirty = true;
    }
    bool checkInvariants(std::string* why) override {
        if (!graph.checkInvariants(why)) return false;
        if (!topo.validate()) {
            if (why) *why = "T1/T2/T3: invalid incremental order";
            return false;
        }
        refresh();
        Weight length = 0, path_weight = 0;
        for (NodeId v = 0; v < noTasks(); ++v) {
            Weight start = 0;
            for (NodeId p : graph.inNeighbours(v)) start = std::max(start, cp.ef[p]);
            if (cp.ef[v] != start + graph.getWeight(v)) {
                if (why) *why = "C1: invalid earliest finish";
                return false;
            }
            length = std::max(length, cp.ef[v]);
        }
        for (std::size_t i = 0; i < cp.path.size(); ++i) {
            NodeId v = cp.path[i];
            if (!graph.valid(v) || (i && (!graph.hasEdge(cp.path[i-1], v) ||
                cp.ef[v] != cp.ef[cp.path[i-1]] + graph.getWeight(v)))) {
                if (why) *why = "C3: invalid critical path";
                return false;
            }
            path_weight += graph.getWeight(v);
        }
        if (length != cp.project_duration || path_weight != length ||
            (noTasks() && cp.path.empty())) {
            if (why) *why = "C2/C4: invalid critical length";
            return false;
        }
        return true;
    }
};
}
std::unique_ptr<BuildGraph> make_structB() { return std::make_unique<StructureB>(); }
}
