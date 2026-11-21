// Historical C3 benchmark workloads, retained to reproduce recorded measurements.
// Current assignment generators live in adversary/. AI assistance: TOOLS.md.
#pragma once
#include "../include/graph.hpp"
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace c3_adversary {
struct Update { char kind; int u, v; bo::Weight weight; };
struct Workload { bo::DiGraph initial; std::vector<Update> updates; };

inline Workload generate(const std::string& family, int k, unsigned seed) {
    if (k < 1 || k > 100000)
        throw std::invalid_argument("k must be in [1,100000]");
    Workload w;
    std::mt19937 rng(seed);
    if (family == "diamond_toggle") {
        for (int v = 0; v < 3*k+1; ++v) w.initial.addVertex(1);
        for (int i = 0; i < k; ++i) {
            int a = k+1+i, b = 2*k+1+i;
            w.initial.addEdge(i, a); w.initial.addEdge(i, b);
            w.initial.addEdge(a, i+1); w.initial.addEdge(b, i+1);
        }
        for (int i = 0; i < 32; ++i)
            w.updates.push_back({'W', 0, 0, i%2 ? 1 : 2});
    } else if (family == "chain_reorder" || family == "chain_propagate") {
        const int increment = 1 + rng()%9;
        for (int v = 0; v < 2*k; ++v)
            w.initial.addVertex(v < k ? 1 : bo::Weight(v-k+1)*increment+1);
        for (int v = 1; v < k; ++v) w.initial.addEdge(v-1, v);
        for (int v = k; v < 2*k; ++v)
            w.updates.push_back(family == "chain_reorder"
                ? Update{'E', k-1, v, 0} : Update{'E', v, 0, 0});
    } else throw std::invalid_argument("unknown family");
    return w;
}
}
