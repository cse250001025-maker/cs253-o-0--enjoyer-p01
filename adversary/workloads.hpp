// The three adversarial targets required by Project 1. AI assistance: TOOLS.md.
#pragma once
#include "../include/graph.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace adversary {
struct Edge { int u, v; };
struct Workload {
    bo::DiGraph initial;
    std::vector<Edge> updates;
};

// The CLI app appends new tasks in ID order: chain first, then satellites.
// Each satellite-to-head insertion moves all k chain vertices and the satellite
// in B. Previously attached satellites remain before the chain.
inline Workload chain_satellites(int k, int satellites) {
    if (k < 1 || k > 100000 || satellites < 0 || satellites > 100000)
        throw std::invalid_argument("require 1 <= chain_size <= 100000 and 0 <= satellite_count <= 100000");
    Workload w;
    for (int v = 0; v < k + satellites; ++v) w.initial.addVertex(1);
    for (int v = 1; v < k; ++v) w.initial.addEdge(v-1, v);
    for (int v = k; v < k + satellites; ++v) w.updates.push_back({v, 0});
    return w;
}

inline Workload generate(const std::string& family, int k) {
    if (k < 1 || k > 100000)
        throw std::invalid_argument("k must be in [1,100000]");
    if (family == "chain_reorder") return chain_satellites(k, k);
    Workload w;
    if (family == "diamond") {
        for (int v = 0; v < 3*k+1; ++v) w.initial.addVertex(1);
        for (int i = 0; i < k; ++i) {
            int a = k+1+i, b = 2*k+1+i;
            w.initial.addEdge(i, a); w.initial.addEdge(i, b);
            w.initial.addEdge(a, i+1); w.initial.addEdge(b, i+1);
        }
    } else if (family == "long_chain_cycle") {
        // k lead-in vertices, then a three-vertex cycle at k,k+1,k+2.
        for (int v = 0; v < k+3; ++v) w.initial.addVertex(1);
        for (int v = 0; v < k+2; ++v) w.initial.addEdge(v, v+1);
        w.updates.push_back({k+2, k});
    } else throw std::invalid_argument("unknown family");
    return w;
}

inline void print_operations(const Workload& w, std::ostream& out) {
    for (int v = 0; v < w.initial.noVertices(); ++v)
        out << "T " << w.initial.getWeight(v) << '\n';
    for (int u = 0; u < w.initial.noVertices(); ++u)
        for (int v : w.initial.outNeighbours(u)) out << "E " << u << ' ' << v << '\n';
    for (auto edge : w.updates) out << "E " << edge.u << ' ' << edge.v << '\n';
    out << "Q LEN\nQ CHECK\n";
}
}
