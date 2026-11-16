#include "../src/structA/struct_a.hpp"
#include "../src/structB/structure_b_graph.hpp"
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>

#define CHECK(x) do { if(!(x)) throw std::runtime_error(std::string(__func__)+":"+std::to_string(__LINE__)+": "+#x); } while(false)

using bo::DiGraph;
using bo::NodeId;
using bo::Weight;
using bo::status;

bool same(const bo::Counters &a, const bo::Counters &b){
    return a.v_visited==b.v_visited && a.edge_scan==b.edge_scan &&
        a.v_reordered==b.v_reordered && a.cp_v_updated==b.cp_v_updated && a.heap_ops==b.heap_ops;
}

void validOrder(const DiGraph &graph, const std::vector<NodeId> &order){
    CHECK(order.size()==static_cast<std::size_t>(graph.noVertices()));
    std::vector<int> pos(order.size(), -1);
    for(std::size_t i = 0; i<order.size(); i++){
        CHECK(graph.valid(order[i]));
        CHECK(pos[order[i]]==-1);
        pos[order[i]] = static_cast<int>(i);
    }
    for(NodeId u = 0; u<graph.noVertices(); u++){
        for(NodeId v : graph.outNeighbours(u)) CHECK(pos[u]<pos[v]);
    }
}

void validCycle(const DiGraph &graph, const std::vector<NodeId> &cycle,
                NodeId proposed_u = -1, NodeId proposed_v = -1){
    CHECK(cycle.size()>=2 && cycle.front()==cycle.back());
    std::vector<unsigned char> seen(graph.noVertices(), 0);
    int proposed = 0;
    for(std::size_t i = 0; i+1<cycle.size(); i++){
        NodeId u = cycle[i], v = cycle[i+1];
        CHECK(graph.valid(u) && graph.valid(v) && !seen[u]);
        seen[u] = 1;
        if(u==proposed_u && v==proposed_v) proposed++;
        else CHECK(graph.hasEdge(u, v));
    }
    if(proposed_u!=-1) CHECK(proposed==1);
}

void testKernels(){
    DiGraph graph;
    for(int i = 0; i<4; i++) graph.addVertex(1);
    CHECK(graph.addEdge(0, 1)==status::Ok);
    std::vector<NodeId> order, cycle;
    bo::Counters count;
    CHECK(bo::kahn_queue(graph, order, cycle, count));
    CHECK((order==std::vector<NodeId>{0, 2, 3, 1}));
    CHECK(count.heap_ops==0);
    CHECK(bo::kahn_heap(graph, order, cycle, count));
    CHECK((order==std::vector<NodeId>{0, 1, 2, 3}));
    CHECK(bo::dfs_order(graph, order, cycle, count));
    validOrder(graph, order);
    CHECK(cycle.empty());
    bo::StructureA queue_a(bo::KahnMode::Queue);
    for(int i = 0; i<2; i++) queue_a.addTask(1);
    CHECK(queue_a.addEdge(0,1)==status::Ok);
    CHECK(queue_a.addTask(1)==2);
    CHECK((queue_a.topo_order()==std::vector<NodeId>{0,2,1}));

    // A low-id tail can be left in the Kahn residual without being in the cycle.
    DiGraph residual;
    for(int i = 0; i<7; i++) residual.addVertex(1);
    for(auto edge : {std::pair<int,int>{3,4}, {4,5}, {5,3}, {3,0}, {0,1}, {1,2}}){
        CHECK(residual.addEdge(edge.first, edge.second)==status::Ok);
    }
    for(auto kernel : {bo::kahn_queue, bo::kahn_heap, bo::dfs_order}){
        CHECK(!kernel(residual, order, cycle, count));
        validCycle(residual, cycle);
        for(NodeId v : cycle) CHECK(v>=3 && v<=5);
    }
}

template<class Graph>
void compareSchedule(Graph &actual, const DiGraph &expected){
    // Independent reference: repeated linear scan, then outgoing relaxations.
    int n = expected.noVertices();
    std::vector<int> indeg(n);
    std::vector<unsigned char> done(n, 0);
    std::vector<NodeId> order;
    std::vector<Weight> es(n, 0), ef(n), ls(n);
    Weight length = 0;
    for(NodeId v = 0; v<n; v++) indeg[v] = static_cast<int>(expected.inNeighbours(v).size());
    for(int step = 0; step<n; step++){
        NodeId u = -1;
        for(NodeId v = 0; v<n; v++) if(!done[v] && indeg[v]==0){ u = v; break; }
        CHECK(u!=-1);
        done[u] = 1;
        order.push_back(u);
        ef[u] = es[u]+expected.getWeight(u);
        length = std::max(length, ef[u]);
        for(NodeId v : expected.outNeighbours(u)){
            es[v] = std::max(es[v], ef[u]);
            indeg[v]--;
        }
    }
    for(NodeId v = 0; v<n; v++) ls[v] = length-expected.getWeight(v);
    for(int i = n-1; i>=0; i--){
        NodeId u = order[i];
        for(NodeId v : expected.outNeighbours(u)) ls[u] = std::min(ls[u], ls[v]-expected.getWeight(u));
    }
    auto before = actual.counters();
    CHECK(actual.noTasks()==n && actual.noEdges()==expected.noEdges());
    CHECK(actual.criticalLen()==length);
    validOrder(expected, actual.topo_order());
    for(NodeId v = 0; v<n; v++){
        CHECK(actual.earliest_finish(v)==ef[v]);
        CHECK(actual.earliestStart(v)==es[v]);
        CHECK(actual.latestStart(v)==ls[v]);
        CHECK(actual.slack(v)==ls[v]-es[v]);
    }
    CHECK(actual.earliestStart(-1)==-1 && actual.latestStart(n)==-1 && actual.slack(n)==-1);
    auto path = actual.criticalPath();
    CHECK(path.empty()==(n==0));
    Weight sum = 0;
    std::vector<unsigned char> seen(n, 0);
    for(std::size_t i = 0; i<path.size(); i++){
        NodeId v = path[i];
        CHECK(expected.valid(v) && !seen[v]);
        seen[v] = 1;
        CHECK(ls[v]==es[v]);
        sum += expected.getWeight(v);
        if(i==0) CHECK(es[v]==0);
        else {
            CHECK(expected.hasEdge(path[i-1], v));
            CHECK(ef[path[i-1]]==es[v]);
        }
    }
    CHECK(sum==length);
    for(int k : {-1, 0, 1, 5, n+2}){
        auto top = actual.top_k_critical(k);
        CHECK(top.size()==static_cast<std::size_t>(std::max(0, std::min(k, n))));
        std::vector<Weight> values = ef;
        std::sort(values.begin(), values.end(), std::greater<Weight>());
        std::fill(seen.begin(), seen.end(), 0);
        for(std::size_t i = 0; i<top.size(); i++){
            CHECK(expected.valid(top[i]) && !seen[top[i]]);
            seen[top[i]] = 1;
            CHECK(ef[top[i]]==values[i]);
        }
    }
    std::string why;
    CHECK(actual.checkInvariants(&why));
    CHECK(same(before, actual.counters()));
}

bool reaches(const DiGraph &graph, NodeId start, NodeId target){
    std::vector<NodeId> stack{start};
    std::vector<unsigned char> seen(graph.noVertices(), 0);
    seen[start] = 1;
    while(!stack.empty()){
        NodeId u = stack.back(); stack.pop_back();
        if(u==target) return true;
        for(NodeId v : graph.outNeighbours(u)){
            if(!seen[v]){ seen[v] = 1; stack.push_back(v); }
        }
    }
    return false;
}

template<class Graph>
void testUpdates(){
    Graph actual;
    DiGraph expected;
    compareSchedule(actual, expected);
    for(int i = 0; i<7; i++){
        Weight w = i==0 ? 3000000000LL : i;
        CHECK(actual.addTask(w)==expected.addVertex(w));
    }
    for(auto edge : {std::pair<int,int>{0,2}, {1,2}, {2,3}, {2,4}, {3,5}, {4,5}}){
        CHECK(actual.addEdge(edge.first, edge.second)==status::Ok);
        CHECK(expected.addEdge(edge.first, edge.second)==status::Ok);
    }
    compareSchedule(actual, expected);
    // A shared successor must be recomputed after all affected predecessors.
    for(Weight value : {0LL, 100LL, 2LL}){
        CHECK(actual.setDuration(0, value)==expected.setWeight(0, value));
        compareSchedule(actual, expected);
    }
    CHECK(actual.removeEdge(0,2)==expected.removeEdge(0,2));
    compareSchedule(actual, expected);
    CHECK(actual.removeEdge(2,4)==expected.removeEdge(2,4));
    compareSchedule(actual, expected);
    CHECK(actual.setDuration(6, 1000)==expected.setWeight(6,1000));
    compareSchedule(actual, expected); // Global deadline changes disconnected slack.

    auto order = actual.topo_order();
    auto path = actual.criticalPath();
    CHECK(actual.addEdge(5,1)==status::Cycle);
    validCycle(expected, actual.lastCycleVertices(), 5,1);
    CHECK(actual.topo_order()==order && actual.criticalPath()==path);
    CHECK(actual.addEdge(-1,-1)==status::Invalid);
    CHECK(actual.addEdge(0,0)==status::Cycle);
    validCycle(expected, actual.lastCycleVertices(), 0,0);
    CHECK(actual.addEdge(1,2)==status::Duplicate);
    CHECK(actual.removeEdge(0,6)==status::Invalid);
    CHECK(actual.setDuration(0,-1)==status::Invalid);
    compareSchedule(actual, expected);
    actual.reset();
    CHECK(same(actual.counters(), bo::Counters{}));
    compareSchedule(actual, expected);
    CHECK(same(actual.counters(), bo::Counters{}));
    CHECK(actual.addTask(4)==expected.addVertex(4));
    CHECK(actual.addEdge(7,0)==expected.addEdge(7,0));
    compareSchedule(actual, expected);

    // Deleting a chosen tied predecessor must repair the path even with equal EF.
    Graph tied;
    DiGraph tie_graph;
    for(int i = 0; i<4; i++){ tied.addTask(i==3 ? 1 : 0); tie_graph.addVertex(i==3 ? 1 : 0); }
    for(auto edge : {std::pair<int,int>{0,2}, {1,2}, {2,3}}){
        CHECK(tied.addEdge(edge.first,edge.second)==status::Ok);
        CHECK(tie_graph.addEdge(edge.first,edge.second)==status::Ok);
    }
    CHECK(tied.removeEdge(0,2)==tie_graph.removeEdge(0,2));
    compareSchedule(tied, tie_graph);

    Graph zero;
    DiGraph zero_graph;
    for(int i = 0; i<4; i++){ zero.addTask(0); zero_graph.addVertex(0); }
    for(int i = 3; i>0; i--){
        CHECK(zero.addEdge(i,i-1)==status::Ok);
        CHECK(zero_graph.addEdge(i,i-1)==status::Ok);
    }
    compareSchedule(zero, zero_graph);
}

template<class Graph>
void testRandom(unsigned seed, int operations){
    Graph actual;
    DiGraph expected;
    std::mt19937 rng(seed);
    for(int i = 0; i<24; i++){
        Weight w = rng()%8;
        actual.addTask(w); expected.addVertex(w);
    }
    for(int step = 0; step<operations; step++){
        NodeId u = static_cast<int>(rng()%27)-1, v = static_cast<int>(rng()%27)-1;
        auto old_order = actual.topo_order();
        status want, got;
        int op = rng()%3;
        if(op==0){
            want = status::Ok;
            if(!expected.valid(u) || !expected.valid(v)) want = status::Invalid;
            else if(u==v) want = status::Cycle;
            else if(expected.hasEdge(u,v)) want = status::Duplicate;
            else if(reaches(expected,v,u)) want = status::Cycle;
            got = actual.addEdge(u,v);
            CHECK(got==want);
            if(want==status::Ok) CHECK(expected.addEdge(u,v)==status::Ok);
            if(want==status::Cycle) validCycle(expected,actual.lastCycleVertices(),u,v);
        }
        else if(op==1){
            want = expected.removeEdge(u,v);
            got = actual.removeEdge(u,v);
        }
        else {
            Weight w = static_cast<int>(rng()%12)-1;
            want = expected.setWeight(v,w);
            got = actual.setDuration(v,w);
        }
        if(got!=want) throw std::runtime_error("seed="+std::to_string(seed)+" step="+std::to_string(step));
        if(want!=status::Ok) CHECK(actual.topo_order()==old_order);
        compareSchedule(actual, expected);
        if(step%97==0){ actual.reset(); CHECK(same(actual.counters(),bo::Counters{})); }
    }
}

void testLarge(){
    const int n = 100000;
    DiGraph graph;
    for(int i = 0; i<n; i++) graph.addVertex(1);
    for(int i = 0; i+1<n; i++) CHECK(graph.addEdge(i,i+1)==status::Ok);
    bo::StructureA a(graph);
    bo::StructureB b(graph);
    CHECK(a.criticalLen()==n && b.criticalLen()==n);
    CHECK(a.criticalPath().size()==n && b.criticalPath().size()==n);
    CHECK(b.setDuration(0,0)==status::Ok);
    CHECK(b.criticalLen()==n-1 && b.earliest_finish(n-1)==n-1);
    auto order = b.topo_order();
    CHECK(b.addEdge(n-1,n-4)==status::Cycle);
    validCycle(graph,b.lastCycleVertices(),n-1,n-4);
    CHECK(b.lastCycleVertices().size()==5 && b.topo_order()==order);

    // Iterative initial DFS must report only the last four vertices, not the chain.
    CHECK(graph.addEdge(n-1,n-4)==status::Ok);
    std::vector<NodeId> result, cycle;
    bo::Counters count;
    for(auto kernel : {bo::kahn_queue,bo::kahn_heap,bo::dfs_order}){
        CHECK(!kernel(graph,result,cycle,count));
        validCycle(graph,cycle);
        CHECK(cycle.size()==5);
        for(NodeId v : cycle) CHECK(v>=n-4);
    }
    // Many insertions move the whole chain inside the affected interval.
    DiGraph reorder;
    const int k = 2000, satellites = 100;
    for(int i = 0; i<k+satellites; i++) reorder.addVertex(1);
    for(int i = 0; i+1<k; i++) reorder.addEdge(i,i+1);
    bo::Counters c;
    bo::IncrementalTopo topo(reorder,c);
    CHECK(topo.initialize(cycle));
    // Ascending task ids appended at runtime make every satellite start after 0.
    for(int i = 0; i<satellites; i++) CHECK(topo.addTask(1)==k+satellites+i);
    c = {};
    for(int i = 0; i<satellites; i++){
        CHECK(topo.addEdge(k+satellites+i,0,cycle)==status::Ok);
        CHECK(topo.validate());
    }
    CHECK(c.v_reordered>=static_cast<std::uint64_t>(k)*satellites);
}

int main(int argc, char**){
    try {
        testKernels();
        testUpdates<bo::StructureA>();
        testUpdates<bo::StructureB>();
        for(unsigned seed : {253U, 7U, 20260928U}){
            testRandom<bo::StructureA>(seed, 10000);
            testRandom<bo::StructureB>(seed, 10000);
        }
        if(argc==1) testLarge();
        std::cout<<"WORKER 2 TESTS PASSED: kernels, schedules, reset, rollback, 60000 updates"
                 <<(argc==1 ? ", 100000-target chain and large reorders" : " (small suite)")<<'\n';
        return 0;
    }
    catch(const std::exception &e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
