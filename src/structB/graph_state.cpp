#include "struct_b.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

/*
    IncrementalTopo(): connect shared objects and prepare per-vertex storage.
    requireReady(): reject operations before successful initialization.
    addTask(): add an isolated vertex and extend the order and search arrays.
    beginSearch(): clear temporary buffers and advance the search epoch.
    order(): return the maintained order without copying it.
    position(): return a valid vertex's position or throw for an invalid ID.
    validate(): check the permutation, inverse positions, and edge directions.
*/

namespace bo {

IncrementalTopo::IncrementalTopo(DiGraph &graph, Counters &count): graph(graph), count(count){
    int n = graph.noVertices();
    pos.assign(n, -1);
    forward_seen.assign(n, 0);
    backward_seen.assign(n, 0);
    parent.assign(n, -1);
    order_at.reserve(n);
}

void IncrementalTopo::requireReady() const{
    if(!ready){
        throw std::logic_error(
            "initialize the topological order first"
        );
    }
}

NodeId IncrementalTopo::addTask(Weight w){
    requireReady();
    if(w<0) return -1;
    NodeId v = graph.addVertex(w);
    if(v<0) return -1;
    pos.push_back(static_cast<int>(order_at.size()));
    order_at.push_back(v);
    forward_seen.push_back(0);
    backward_seen.push_back(0);
    parent.push_back(-1);
    return v;
}

void IncrementalTopo::beginSearch(){
    forward_set.clear();
    backward_set.clear();
    st.clear();
    slots.clear();
    if(epoch==std::numeric_limits<std::uint64_t>::max()){
        std::fill(forward_seen.begin(), forward_seen.end(), 0);
        std::fill(backward_seen.begin(), backward_seen.end(), 0);
        epoch = 1;
    }
    else{
        epoch++;
    }
}

const std::vector<NodeId>& IncrementalTopo::order() const{
    requireReady();
    return order_at;
}

int IncrementalTopo::position(NodeId v) const{
    requireReady();
    if(v<0 || static_cast<std::size_t>(v)>=pos.size()){
        throw std::out_of_range("invalid vertex ID");
    }
    return pos[v];
}

bool IncrementalTopo::validate() const{
    if(!ready) return false;
    int n = graph.noVertices();
    if(order_at.size()!=static_cast<std::size_t>(n) ||
       pos.size()!=static_cast<std::size_t>(n)){
        return false;
    }

    std::vector<unsigned char> seen(n, 0);
    for(int i = 0; i<n; i++){
        NodeId v = order_at[i];
        if(v<0 || v>=n || seen[v]) return false;
        if(pos[v]!=i) return false;
        seen[v] = 1;
    }

    std::size_t edges = 0;
    for(NodeId u = 0; u<n; u++){
        for(NodeId v : graph.outNeighbours(u)){ //graph.hpp needs outNeighbours datamember
            if(v<0 || v>=n) return false;
            if(pos[u]>=pos[v]) return false;

            edges++;
        }
    }

    return edges==static_cast<std::size_t>(graph.noEdges());
}

} // namespace bo