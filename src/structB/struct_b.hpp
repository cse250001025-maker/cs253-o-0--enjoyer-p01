#ifndef BO_STRUCT_B_HPP
#define BO_STRUCT_B_HPP

#include <cstdint>
#include <vector>

#include "../../include/graph.hpp"
#include "../../include/types.hpp"


/*
    IncrementalTopo(): connect the engine to the shared graph and counters.
    initialize(): use iterative DFS to get an order or report a cycle.
    addTask(): add an isolated task and append it to the maintained order.
    addEdge(): insert an edge, if acyclic and repair the order when needed.
    order(): return the maintained topological order.
    position(): return the position of a vertex in the maintained order.
    validate(): check the order, inverse positions, and dependency constraints.

    requireReady(): reject operations if no valid order has been established.
    beginSearch(): start a new search and reset reusable search buffers.
    dfsOrder(): compute reverse DFS finish order or extract a back-edge cycle.
    searchForward(): find vertices reachable from v in the interval and detect reaching u.
    searchBackward(): find vertices that reach u within the affected interval.
    reorderAffected(): reassign affected positions with backward vertices before forward vertices.
    buildCycle(): reconstruct the path v to u and close it with the proposed edge u to v.
*/

namespace bo {

// Static production DFS kernel for file loading and benchmark adapters.
// On failure order is empty and cycle contains only a closed simple cycle.
bool dfs_order(const DiGraph &graph, std::vector<NodeId> &order,
               std::vector<NodeId> &cycle, Counters &count);

class IncrementalTopo {
public:
    IncrementalTopo(DiGraph &graph, Counters &count);
    bool initialize(std::vector<NodeId> &cycle);
    NodeId addTask(Weight w);
    status addEdge(NodeId u, NodeId v, std::vector<NodeId> &cycle);
    const std::vector<NodeId>& order() const;
    int position(NodeId v) const;
    bool validate() const;

private:
    DiGraph &graph;
    Counters &count;
    bool ready = false;
    std::vector<NodeId> order_at;
    std::vector<int> pos;
    std::uint64_t epoch = 0;
    std::vector<std::uint64_t> forward_seen;
    std::vector<std::uint64_t> backward_seen;
    std::vector<NodeId> parent;
    std::vector<NodeId> forward_set;
    std::vector<NodeId> backward_set;
    std::vector<NodeId> st;
    std::vector<int> slots;
    void requireReady() const;
    void beginSearch();
    bool dfsOrder(std::vector<NodeId> &new_order,
                  std::vector<NodeId> &cycle);
    bool searchForward(NodeId u, NodeId v, std::vector<NodeId> &cycle);
    void searchBackward(NodeId u, int left);
    void reorderAffected();
    void buildCycle(NodeId u, NodeId v, std::vector<NodeId> &cycle) const;
};

} 

#endif