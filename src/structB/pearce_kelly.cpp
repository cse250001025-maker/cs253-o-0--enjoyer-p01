#include "struct_b.hpp"

#include <algorithm>

/*
    addEdge(): validate an insertion, reject cycles, and repair the order.
    searchForward(): explore descendants of v inside the affected interval.
    searchBackward(): explore ancestors of u inside the affected interval.
    reorderAffected(): place backward vertices before forward vertices.
    buildCycle(): reconstruct the cycle closed by the proposed edge.
*/

namespace bo {

status IncrementalTopo::addEdge(NodeId u, NodeId v, std::vector<NodeId> &cycle){
    cycle.clear();
    requireReady();
    int n = graph.noVertices();
    if(u<0 || u>=n || v<0 || v>=n){
        return status::Invalid;
    }
    if(u==v){
        cycle.push_back(u);
        cycle.push_back(u);
        return status::Cycle;
    }
    if(graph.hasEdge(u, v)){
        return status::Duplicate;
    }
    // The existing order already satisfies this dependency.
    if(pos[u]<pos[v]){
        return graph.addEdge(u, v);
    }
    beginSearch();
    if(!searchForward(u, v, cycle)){
        return status::Cycle;
    }
    searchBackward(u, pos[v]);

    // Search succeeded, so inserting this edge cannot create a cycle.
    status result = graph.addEdge(u, v);
    if(result!=status::Ok){
        return result;
    }
    reorderAffected();
    return status::Ok;
}
bool IncrementalTopo::searchForward(
    NodeId u, NodeId v, std::vector<NodeId> &cycle){
    int right = pos[u];
    forward_seen[v] = epoch;
    parent[v] = -1;
    st.push_back(v);
    while(!st.empty()){
        NodeId x = st.back();
        st.pop_back();
        count.v_visited++;
        forward_set.push_back(x);
        if(x==u){
            buildCycle(u, v, cycle);
            return false;
        }
        for(NodeId y : graph.outNeighbours(x)){
            count.edge_scan++;
            if(pos[y]>right || forward_seen[y]==epoch){
                continue;
            }
            forward_seen[y] =epoch;
            parent[y] = x;
            st.push_back(y);
        }
    }
    return true;
}

void IncrementalTopo::searchBackward(NodeId u, int left){
    st.clear();
    backward_seen[u] = epoch;
    st.push_back(u);
    while(!st.empty()){
        NodeId x = st.back();
        st.pop_back();
        count.v_visited++;
        backward_set.push_back(x);
        for(NodeId y : graph.inNeighbours(x)){
            count.edge_scan++;
            if(pos[y]<left || backward_seen[y]==epoch){
                continue;
            }
            backward_seen[y] = epoch;
            st.push_back(y);
        }
    }
}

void IncrementalTopo::reorderAffected(){
    auto by_position = [this](NodeId a, NodeId b){
        return pos[a]<pos[b];
    };

    std::sort(backward_set.begin(), backward_set.end(), by_position);
    std::sort(forward_set.begin(), forward_set.end(), by_position);
    slots.clear();
    for(NodeId v : backward_set){
        slots.push_back(pos[v]);
    }
    for(NodeId v : forward_set){
        slots.push_back(pos[v]);
    }
    std::sort(slots.begin(), slots.end());
    std::size_t i = 0;
    // Ancestors of u must precede descendants of v.
    for(NodeId v : backward_set){
        int p = slots[i++];
        if(pos[v]!=p) count.v_reordered++;
        pos[v] = p;
        order_at[p] = v;
    }
    for(NodeId v : forward_set){
        int p = slots[i++];
        if(pos[v]!=p) count.v_reordered++;
        pos[v] = p;
        order_at[p] = v;
    }
}

void IncrementalTopo::buildCycle(
    NodeId u, NodeId v, std::vector<NodeId> &cycle) const{
    cycle.clear();
    NodeId x = u;
    while(x!=v){
        cycle.push_back(x);
        x = parent[x];
    }
    cycle.push_back(v);
    std::reverse(cycle.begin(), cycle.end());
    // The proposed edge u -> v closes the existing path v -> ... -> u.
    cycle.push_back(v);
}

} // namespace bo