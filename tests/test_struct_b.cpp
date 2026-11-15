#include "../src/structB/struct_b.hpp"

#include <cassert>
#include <iostream>
#include <random>
#include <vector>

/*
    reaches(): check whether a path exists using a simple traversal.
    validCycle(): check a reported cycle against the proposed insertion.
    testBasic(): check task addition, reordering, and rejected operations.
    testInitialCycle(): check DFS cycle extraction excludes a leading chain.
    testRandom(): compare random insertion results with reachability checks.
*/

namespace {

bool reaches(bo::DiGraph &graph, bo::NodeId source,
             bo::NodeId target){
    std::vector<unsigned char> seen(graph.noVertices(), 0);
    std::vector<bo::NodeId> st;

    seen[source] = 1;
    st.push_back(source);

    while(!st.empty()){
        bo::NodeId u = st.back();
        st.pop_back();

        if(u==target) return true;

        for(bo::NodeId v : graph.outNeighbours(u)){
            if(seen[v]) continue;

            seen[v] = 1;
            st.push_back(v);
        }
    }

    return false;
}

bool validCycle(bo::DiGraph &graph,
                const std::vector<bo::NodeId> &cycle,
                bo::NodeId u, bo::NodeId v){
    if(cycle.size()<2 || cycle.front()!=cycle.back()){
        return false;
    }

    // Our insertion cycle is v -> ... -> u -> v.
    if(cycle.front()!=v || cycle[cycle.size()-2]!=u){
        return false;
    }

    std::vector<unsigned char> seen(graph.noVertices(), 0);

    for(std::size_t i = 0; i+1<cycle.size(); i++){
        bo::NodeId x = cycle[i];
        bo::NodeId y = cycle[i+1];

        if(x<0 || x>=graph.noVertices() || seen[x]){
            return false;
        }

        seen[x] = 1;

        // Only the closing edge is the proposed, unstored edge.
        if(i+2<cycle.size() && !graph.hasEdge(x, y)){
            return false;
        }
    }

    return true;
}

void testBasic(){
    bo::DiGraph graph;
    bo::Counters count;
    bo::IncrementalTopo topo(graph, count);
    std::vector<bo::NodeId> cycle;

    assert(topo.initialize(cycle));
    assert(topo.order().empty());
    assert(topo.validate());

    assert(topo.addTask(-1)==-1);

    for(int i = 0; i<4; i++){
        assert(topo.addTask(1)==i);
    }

    assert(topo.validate());

    // Initially [0, 1, 2, 3]; this insertion requires a reorder.
    assert(topo.addEdge(3, 1, cycle)==bo::status::Ok);
    assert(topo.position(3)<topo.position(1));
    assert(topo.validate());

    auto old_order = topo.order();
    int old_edges = graph.noEdges();

    assert(topo.addEdge(1, 3, cycle)==bo::status::Cycle);
    assert(validCycle(graph, cycle, 1, 3));
    assert(topo.order()==old_order);
    assert(graph.noEdges()==old_edges);
    assert(!graph.hasEdge(1, 3));

    assert(topo.addEdge(3, 1, cycle)==bo::status::Duplicate);
    assert(cycle.empty());

    assert(topo.addEdge(-1, 0, cycle)==bo::status::Invalid);
    assert(cycle.empty());

    assert(topo.addEdge(2, 2, cycle)==bo::status::Cycle);
    assert(validCycle(graph, cycle, 2, 2));

    assert(topo.order()==old_order);
    assert(graph.noEdges()==old_edges);
    assert(topo.validate());
}

void testInitialCycle(){
    bo::DiGraph graph;

    for(int i = 0; i<5; i++) graph.addVertex(1);

    // Leading chain: 0 -> 1 -> 2; actual cycle: 2 -> 3 -> 4 -> 2.
    assert(graph.addEdge(0, 1)==bo::status::Ok);
    assert(graph.addEdge(1, 2)==bo::status::Ok);
    assert(graph.addEdge(2, 3)==bo::status::Ok);
    assert(graph.addEdge(3, 4)==bo::status::Ok);
    assert(graph.addEdge(4, 2)==bo::status::Ok);

    bo::Counters count;
    bo::IncrementalTopo topo(graph, count);
    std::vector<bo::NodeId> cycle;

    assert(!topo.initialize(cycle));
    assert(!topo.validate());

    assert(cycle.size()==4);
    assert(cycle.front()==cycle.back());

    std::vector<unsigned char> seen(5, 0);

    for(std::size_t i = 0; i+1<cycle.size(); i++){
        bo::NodeId u = cycle[i];
        bo::NodeId v = cycle[i+1];

        assert(u>=2 && u<=4);
        assert(!seen[u]);
        assert(graph.hasEdge(u, v));

        seen[u] = 1;
    }
}

void testRandom(){
    std::mt19937 rng(253);

    for(int run = 0; run<100; run++){
        bo::DiGraph graph;
        bo::Counters count;
        bo::IncrementalTopo topo(graph, count);
        std::vector<bo::NodeId> cycle;

        assert(topo.initialize(cycle));

        int n = 20;

        for(int i = 0; i<n; i++){
            assert(topo.addTask(1)==i);
        }

        for(int step = 0; step<200; step++){
            int u = static_cast<int>(rng()%n);
            int v = static_cast<int>(rng()%n);

            bo::status expected = bo::status::Ok;

            if(u==v){
                expected = bo::status::Cycle;
            }
            else if(graph.hasEdge(u, v)){
                expected = bo::status::Duplicate;
            }
            else if(reaches(graph, v, u)){
                expected = bo::status::Cycle;
            }

            auto old_order = topo.order();
            int old_edges = graph.noEdges();

            bo::status result = topo.addEdge(u, v, cycle);

            assert(result==expected);
            assert(topo.validate());

            if(result==bo::status::Ok){
                assert(graph.hasEdge(u, v));
                assert(graph.noEdges()==old_edges+1);
                assert(cycle.empty());
            }
            else{
                assert(topo.order()==old_order);
                assert(graph.noEdges()==old_edges);

                if(result==bo::status::Cycle){
                    assert(validCycle(graph, cycle, u, v));
                }
                else{
                    assert(cycle.empty());
                }
            }
        }
    }
}

}

int main(){
    testBasic();
    testInitialCycle();
    testRandom();

    std::cout<<"STRUCTURE B TESTS PASSED\n";
}