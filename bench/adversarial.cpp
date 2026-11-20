// Paired production updates with setup/checking outside the measured intervals.
#include "../adversary/workloads.hpp"
#include "../src/structA/struct_a.hpp"
#include "../src/structB/structure_b_graph.hpp"
#include <chrono>
#include <iostream>
#include <memory>

void require(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
int main() {
    try {
        std::cout << "family,k,n,m0,updates,rep,seed,backend,total_ns,cp_vertices,search_vertices,edge_scans,heap_ops,counters_on\n";
        for (const std::string family : {"chain_reorder", "chain_propagate", "diamond_toggle"})
            for (int k : {64, 256, 1024})
                for (int rep = 0; rep < 5; ++rep) {
                    unsigned seed = 20260928 + rep;
                    auto w = adversary::generate(family, k, seed);
                    bo::StructureA a(w.initial);
                    bo::StructureB b(w.initial);
                    a.reset(); b.reset();
                    long long times[2] = {0,0};
                    for (auto op : w.updates) {
                        bo::status status[2];
                        bo::BuildGraph* graphs[] = {&a,&b};
                        for (int turn = 0; turn < 2; ++turn) {
                            int i = (turn+rep)%2;
                            auto start = std::chrono::steady_clock::now();
                            status[i] = op.kind == 'E' ? graphs[i]->addEdge(op.u, op.v)
                                                     : graphs[i]->setDuration(op.u, op.weight);
                            times[i] += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::steady_clock::now()-start).count();
                        }
                        require(status[0] == bo::status::Ok && status[1] == status[0], "update rejected");
                        require(a.criticalLen() == b.criticalLen(), "critical length mismatch");
                        for (int v = 0; v < w.initial.noVertices(); ++v)
                            require(a.earliestFinish(v) == b.earliestFinish(v), "EF mismatch");
                    }
                    std::string why;
                    require(a.checkInvariants(&why), "A: "+why);
                    require(b.checkInvariants(&why), "B: "+why);
                    int i = 0;
                    for (bo::BuildGraph* g : std::vector<bo::BuildGraph*>{&a,&b}) {
                        auto c = g->counters();
                        // A counts both scheduling passes in v_visited, but
                        // cp_v_updated counts only its forward pass. B counts
                        // one propagation pop in each. Remove scheduling work
                        // before reporting the ordering/search vertex visits.
                        const auto cp_visits = c.cp_v_updated * (i==0 ? 2 : 1);
                        require(c.v_visited >= cp_visits, "invalid counter split");
                        std::cout << family << ',' << k << ',' << w.initial.noVertices() << ','
                            << w.initial.noEdges() << ',' << w.updates.size() << ',' << rep << ','
                            << seed << ',' << (i==0 ? "A" : "B") << ',' << times[i] << ','
                            << c.cp_v_updated << ',' << c.v_visited-cp_visits << ','
                            << c.edge_scan << ',' << c.heap_ops << ",1\n";
                        ++i;
                    }
                }
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
