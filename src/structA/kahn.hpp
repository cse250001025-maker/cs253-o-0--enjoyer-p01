#ifndef BO_KAHN_HPP
#define BO_KAHN_HPP

#include <algorithm>
#include <functional>
#include <string>
#include <stdexcept>
#include <vector>

#include "../../include/graph.hpp"
#include "../structB/min_heap.hpp"

namespace bo {

enum class KahnMode { Queue, MinHeap };

// Residual vertices may include a tail leaving a cycle. Walking residual
// incoming edges must eventually repeat; keep only that repeated segment.
inline std::vector<NodeId> residual_cycle(const DiGraph &graph,
                                         const std::vector<int> &indeg,
                                         Counters &count){
    NodeId x = -1;
    for(NodeId v = 0; v<graph.noVertices(); v++){
        if(indeg[v]>0){ x = v; break; }
    }
    if(x==-1) return {};
    std::vector<int> pos(graph.noVertices(), -1);
    std::vector<NodeId> path;
    while(pos[x]==-1){
        pos[x] = static_cast<int>(path.size());
        path.push_back(x);
        count.v_visited++;
        NodeId next = -1;
        for(NodeId p : graph.inNeighbours(x)){
            count.edge_scan++;
            if(indeg[p]>0){ next = p; break; }
        }
        if(next==-1) throw std::logic_error("invalid Kahn residual");
        x = next;
    }
    std::vector<NodeId> cycle(path.begin()+pos[x], path.end());
    std::reverse(cycle.begin(), cycle.end());
    cycle.push_back(cycle.front());
    return cycle;
}

// On failure order is the processed prefix and cycle is a closed simple cycle.
// The input graph is read-only, including when it is cyclic.
inline bool kahn_order(const DiGraph &graph, std::vector<NodeId> &order,
                       std::vector<NodeId> &cycle, Counters &count, KahnMode mode){
    int n = graph.noVertices();
    order.clear();
    cycle.clear();
    order.reserve(n);
    std::vector<int> indeg(n, 0);
    for(NodeId u = 0; u<n; u++){
        for(NodeId v : graph.outNeighbours(u)){
            indeg[v]++;
            count.edge_scan++;
        }
    }
    MinHeap<NodeId, std::less<NodeId>> heap(std::less<NodeId>{}, count);
    std::vector<NodeId> queue;
    queue.reserve(n);
    auto push = [&](NodeId v){
        if(mode==KahnMode::MinHeap) heap.push(v);
        else queue.push_back(v);
    };
    for(NodeId v = 0; v<n; v++) if(indeg[v]==0) push(v);
    std::size_t head = 0;
    while(mode==KahnMode::MinHeap ? !heap.empty() : head<queue.size()){
        NodeId u = mode==KahnMode::MinHeap ? heap.pop() : queue[head++];
        order.push_back(u);
        count.v_visited++;
        for(NodeId v : graph.outNeighbours(u)){
            count.edge_scan++;
            if(--indeg[v]==0) push(v);
        }
    }
    if(order.size()!=static_cast<std::size_t>(n)){
        cycle = residual_cycle(graph, indeg, count);
        return false;
    }
    count.v_reordered += n; // A's documented full-recomputation convention.
    return true;
}

inline bool kahn_queue(const DiGraph &graph, std::vector<NodeId> &order,
                       std::vector<NodeId> &cycle, Counters &count){
    return kahn_order(graph, order, cycle, count, KahnMode::Queue);
}

inline bool kahn_heap(const DiGraph &graph, std::vector<NodeId> &order,
                      std::vector<NodeId> &cycle, Counters &count){
    return kahn_order(graph, order, cycle, count, KahnMode::MinHeap);
}

inline std::string cycle_string(const std::vector<NodeId> &cycle){
    std::string result;
    for(NodeId v : cycle){
        if(!result.empty()) result += " -> ";
        result += std::to_string(v);
    }
    return result;
}

} // namespace bo
#endif
