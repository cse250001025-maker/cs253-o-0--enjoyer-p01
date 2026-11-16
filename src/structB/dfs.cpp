#include "struct_b.hpp"

#include <algorithm>
#include <utility>

/*
    initialize(): prepare search state and establish an order using DFS.
    dfsOrder(): use an explicit DFS stack to produce an order or a simple cycle.
*/

namespace bo {

bool IncrementalTopo::initialize(std::vector<NodeId> &cycle){
    ready = false;
    cycle.clear();
    order_at.clear();
    int n = graph.noVertices();
    pos.assign(n, -1);
    forward_seen.assign(n, 0);
    backward_seen.assign(n, 0);
    parent.assign(n, -1);
    forward_set.clear();
    backward_set.clear();
    st.clear();
    slots.clear();
    epoch = 0;
    std::vector<NodeId> new_order;
    if(!dfsOrder(new_order, cycle)){
        return false;
    }
    order_at = std::move(new_order);
    for(int i = 0; i<n; i++){
        pos[order_at[i]] = i;
    }
    ready = true;
    return true;
}

bool IncrementalTopo::dfsOrder(std::vector<NodeId> &new_order, std::vector<NodeId> &cycle){
    return dfs_order(graph, new_order, cycle, count);
}

bool dfs_order(const DiGraph &graph, std::vector<NodeId> &new_order,
               std::vector<NodeId> &cycle, Counters &count){
    int n = graph.noVertices();
    new_order.clear();
    new_order.reserve(n);
    cycle.clear();
    // 0 = unvisited, 1 = active, 2 = finished.
    std::vector<unsigned char> color(n, 0);
    std::vector<NodeId> parent(n, -1);
    struct Frame {
        NodeId v;
        std::size_t next;
    };
    std::vector<Frame> dfs_stack;
    dfs_stack.reserve(n);
    for(NodeId root = 0; root<n; root++){
        if(color[root]!=0) continue;
        color[root] = 1;
        count.v_visited++;
        dfs_stack.push_back({root, 0});
        while(!dfs_stack.empty()){
            NodeId u = dfs_stack.back().v;
            const auto &out = graph.outNeighbours(u);
            if(dfs_stack.back().next==out.size()){
                color[u] = 2;
                new_order.push_back(u);
                dfs_stack.pop_back();
                continue;
            }
            NodeId v = out[dfs_stack.back().next];
            dfs_stack.back().next++;
            count.edge_scan++;
            if(color[v]==0){
                parent[v] = u;
                color[v] = 1;
                count.v_visited++;
                dfs_stack.push_back({v, 0});
            }
            else if(color[v]==1){
                // v is an ancestor of u on the active DFS path.
                NodeId x = u;
                while(x!=v){
                    cycle.push_back(x);
                    x = parent[x];
                }
                cycle.push_back(v);
                std::reverse(cycle.begin(), cycle.end());
                cycle.push_back(v);
                new_order.clear();
                return false;
            }
        }
    }
    std::reverse(new_order.begin(), new_order.end());
    return true;
}
} // namespace bo