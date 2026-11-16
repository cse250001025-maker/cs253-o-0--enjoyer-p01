#ifndef BO_STRUCTURE_B_GRAPH_HPP
#define BO_STRUCTURE_B_GRAPH_HPP

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include "struct_b.hpp"
#include "min_heap.hpp"
#include "../../include/buildGraph.hpp"

namespace bo {

class StructureB final : public BuildGraph {
    DiGraph graph;
    Counters count;
    IncrementalTopo topo{graph, count};
    std::vector<NodeId> cycle;
    std::vector<Weight> ef;
    std::vector<NodeId> pred;
    std::vector<std::uint64_t> queued;
    std::uint64_t epoch = 0;
    mutable std::vector<Weight> latest;
    mutable bool latest_dirty = true;

    Weight maxFinish() const {
        return ef.empty() ? 0 : *std::max_element(ef.begin(), ef.end());
    }

    void initializeFinish(){
        int n = graph.noVertices();
        ef.resize(n);
        pred.assign(n, -1);
        queued.assign(n, 0);
        for(NodeId v = 0; v<n; v++) ef[v] = graph.getWeight(v);
        // Relax outgoing edges in DFS topological order, keeping the maximum.
        for(NodeId u : topo.order()){
            count.v_visited++;
            count.cp_v_updated++;
            for(NodeId v : graph.outNeighbours(u)){
                count.edge_scan++;
                Weight candidate = ef[u]+graph.getWeight(v);
                if(candidate>ef[v] || (candidate==ef[v] && (pred[v]==-1 || u<pred[v]))){
                    ef[v] = candidate;
                    pred[v] = u;
                }
            }
        }
    }

    void propagate(NodeId start){
        if(epoch==std::numeric_limits<std::uint64_t>::max()){
            std::fill(queued.begin(), queued.end(), 0);
            epoch = 1;
        }
        else epoch++;
        auto before = [this](NodeId a, NodeId b){ return topo.position(a)<topo.position(b); };
        MinHeap<NodeId, decltype(before)> heap(before, count);
        auto push = [&](NodeId v){
            if(queued[v]==epoch) return;
            queued[v] = epoch;
            heap.push(v);
        };
        push(start);
        while(!heap.empty()){
            NodeId v = heap.pop();
            count.v_visited++;
            count.cp_v_updated++;
            Weight best = 0;
            NodeId bp = -1;
            // Re-relax incoming dependencies for increases AND decreases.
            // Heap order settles changed predecessors before their successors.
            for(NodeId p : graph.inNeighbours(v)){
                count.edge_scan++;
                if(bp==-1 || ef[p]>best || (ef[p]==best && p<bp)){
                    best = ef[p];
                    bp = p;
                }
            }
            Weight value = best+graph.getWeight(v);
            pred[v] = bp; // Repair a removed tied predecessor even if EF stays equal.
            if(value==ef[v]) continue;
            ef[v] = value;
            for(NodeId next : graph.outNeighbours(v)){
                count.edge_scan++;
                push(next);
            }
        }
        latest_dirty = true;
    }

    // Latest times depend on the global deadline; even an isolated new longest
    // task may change every slack. This explicit query costs O(V+E), then O(1)
    // while cached. Query work does not modify cumulative update counters.
    void refreshLatest() const {
        if(!latest_dirty) return;
        Weight length = maxFinish();
        latest.resize(ef.size());
        for(NodeId v = 0; v<graph.noVertices(); v++) latest[v] = length-graph.getWeight(v);
        const auto &order = topo.order();
        for(std::size_t i = order.size(); i>0; i--){
            NodeId u = order[i-1];
            for(NodeId v : graph.outNeighbours(u)){
                latest[u] = std::min(latest[u], latest[v]-graph.getWeight(u));
            }
        }
        latest_dirty = false;
    }

public:
    StructureB(): StructureB(DiGraph{}) {}
    explicit StructureB(const DiGraph &initial): graph(initial){
        if(!topo.initialize(cycle)) throw std::invalid_argument("cyclic initial graph; use dfs_order for trace");
        initializeFinish();
    }
    // The engine holds references to this object's graph and counters.
    StructureB(const StructureB&) = delete;
    StructureB& operator=(const StructureB&) = delete;
    StructureB(StructureB&&) = delete;
    StructureB& operator=(StructureB&&) = delete;

    const char* name() override { return "B"; }
    NodeId addTask(Weight w) override {
        NodeId v = topo.addTask(w);
        if(v>=0){
            ef.push_back(w);
            pred.push_back(-1);
            queued.push_back(0);
            count.cp_v_updated++;
            latest_dirty = true;
        }
        return v;
    }
    status addEdge(NodeId u, NodeId v) override {
        status s = topo.addEdge(u, v, cycle);
        if(s==status::Ok) propagate(v);
        return s;
    }
    status removeEdge(NodeId u, NodeId v) override {
        status s = graph.removeEdge(u, v);
        if(s==status::Ok) propagate(v);
        return s;
    }
    status setDuration(NodeId v, Weight w) override {
        status s = graph.setWeight(v, w);
        if(s==status::Ok) propagate(v);
        return s;
    }
    int noTasks() override { return graph.noVertices(); }
    int noEdges() override { return graph.noEdges(); }
    std::vector<NodeId> topo_order() override { return topo.order(); }
    Weight earliestFinish(NodeId v) override { return graph.valid(v) ? ef[v] : -1; }
    Weight criticalLen() override { return maxFinish(); }
    Weight earliestStart(NodeId v) const { return graph.valid(v) ? ef[v]-graph.getWeight(v) : -1; }
    Weight latestStart(NodeId v) const {
        if(!graph.valid(v)) return -1;
        refreshLatest();
        return latest[v];
    }
    Weight slack(NodeId v) const {
        if(!graph.valid(v)) return -1;
        refreshLatest();
        return latest[v]-earliestStart(v);
    }
    const std::vector<NodeId>& lastCycleVertices() const { return cycle; }

    std::vector<NodeId> criticalPath() override {
        if(ef.empty()) return {};
        NodeId v = static_cast<NodeId>(std::max_element(ef.begin(), ef.end())-ef.begin());
        std::vector<NodeId> path;
        while(v!=-1){
            path.push_back(v);
            v = pred[v];
        }
        std::reverse(path.begin(), path.end());
        return path;
    }
    std::vector<NodeId> top_k_critical(int k) override {
        if(k<=0) return {};
        auto ids = topo.order();
        std::sort(ids.begin(), ids.end(), [this](NodeId a, NodeId b){
            return ef[a]!=ef[b] ? ef[a]>ef[b] : a<b;
        });
        if(ids.size()>static_cast<std::size_t>(k)) ids.resize(k);
        return ids;
    }
    Counters& counters() override { return count; }
    void reset() override { count = Counters{}; }

    bool checkInvariants(std::string* why) override {
        auto fail = [&](const char* message){ if(why) *why = message; return false; };
        if(!graph.checkInvariants(why)) return false;
        if(!topo.validate()) return fail("T1-T4: invalid incremental order");
        if(ef.size()!=static_cast<std::size_t>(graph.noVertices()) || pred.size()!=ef.size()){
            return fail("C1: cache size mismatch");
        }
        for(NodeId v = 0; v<graph.noVertices(); v++){
            Weight best = 0;
            for(NodeId p : graph.inNeighbours(v)) best = std::max(best, ef[p]);
            if(ef[v]!=best+graph.getWeight(v)) return fail("C1: invalid earliest finish");
            if(pred[v]==-1){
                if(!graph.inNeighbours(v).empty()) return fail("C3: missing path predecessor");
            }
            else if(!graph.valid(pred[v]) || !graph.hasEdge(pred[v], v) || ef[pred[v]]!=best){
                return fail("C3: invalid path predecessor");
            }
        }
        return true;
    }
};

} // namespace bo
#endif
