#include "../include/buildGraph.hpp"
#include "../include/graph.hpp"
#include "../app/protocol.hpp"
#include <cassert>
#include <iostream>
#include <random>

int main() {
    bo::DiGraph storage;
    storage.addVertex(1);
    storage.addVertex(2);
    assert(storage.addEdge(0, 1) == bo::status::Ok);
    assert(storage.addEdge(0, 1) == bo::status::Duplicate);
    assert(storage.noEdges() == 1);
    assert(storage.addEdge(0, 0) == bo::status::Invalid);
    assert(storage.checkInvariants(nullptr));
    assert(storage.removeEdge(0, 1) == bo::status::Ok);
    assert(storage.checkInvariants(nullptr));

    auto a = bo::make_structA(), b = bo::make_structB(), oracle = bo::make_oracle();
    std::mt19937 rng(253);
    for (int round = 0; round < 5; ++round) {
        a = bo::make_structA(); b = bo::make_structB(); oracle = bo::make_oracle();
        for (int i = 0; i < 24; ++i) {
            bo::Weight w = i == 0 ? 3000000000LL : rng() % 10;
            assert(a->addTask(w) == i);
            assert(b->addTask(w) == i);
            assert(oracle->addTask(w) == i);
        }
        for (int step = 0; step < 1000; ++step) {
            int u = static_cast<int>(rng() % 26) - 1;
            int v = static_cast<int>(rng() % 26) - 1;
            int op = rng() % 3;
            bo::Weight w = static_cast<int>(rng() % 15) - 1;
            auto apply = [&](bo::BuildGraph& g) {
                if (op == 0) return g.addEdge(u, v);
                if (op == 1) return g.removeEdge(u, v);
                return g.setDuration(u, w);
            };
            auto expected = apply(*oracle);
            assert(apply(*a) == expected);
            assert(apply(*b) == expected);
            for (auto* g : {a.get(), b.get()}) {
                assert(g->noEdges() == oracle->noEdges());
                assert(g->criticalLen() == oracle->criticalLen());
                for (int id = -1; id <= 24; ++id)
                    assert(g->earliest_finish(id) == oracle->earliest_finish(id));
                std::string why;
                assert(g->checkInvariants(&why));
            }
        }
    }
    a = bo::make_structA(); b = bo::make_structB(); oracle = bo::make_oracle();
    for (auto* g : {a.get(), b.get(), oracle.get()}) {
        for (const auto& entry : {
            std::pair<const char*, const char*>{"T 3", "OK"}, {"T 2", "OK"},
            {"T 4", "OK"}, {"E 0 1", "OK"}, {"E 1 2", "OK"},
            {"E 2 0", "CYCLE"}, {"E 0 1", "DUP"}, {"Q LEN", "LEN 9"},
            {"Q PATH", "PATH 0 1 2"}, {"Q CHECK", "CHECK OK"},
            {"Q EF 1", "EF 5"}, {"Q TOPK 2", "TOPK 2 1"},
            {"E 2147483648 0", "BAD"}, {"T -1", "BAD"},
            {"W 0 9223372036854775808", "BAD"}, {"nonsense", "BAD"},
            {"# comment", ""}}) {
            std::string line = entry.first;
            auto command = bo::app::parseLine(line);
            assert(bo::app::execute(*g, command) == entry.second);
        }
    }
    std::cout << "ALL INTEGRATION TESTS PASSED (5000 seeded differential updates)\n";
}
