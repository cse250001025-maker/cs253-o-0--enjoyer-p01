// Adapters for the production ordering kernels and edge-update paths.
#pragma once

#include "graph.hpp"
#include "timer.hpp"
#include "../src/structA/struct_a.hpp"
#include "../src/structB/structure_b_graph.hpp"

namespace bench {

inline constexpr const char* kBackendName = "real_structures";

struct TimedUpdate {
    bo::status result;
    int64_t total_ns;
    int64_t order_ns;
    int64_t critical_path_ns;
};

struct Backend {
    static bo::DiGraph load(const Graph& input) {
        bo::DiGraph graph;
        for (int v = 0; v < input.n; ++v) {
            if (graph.addVertex(input.dur[v]) != v)
                throw std::logic_error("could not load benchmark vertex");
        }
        for (int u = 0; u < input.n; ++u) {
            for (int v : input.out[u]) {
                if (graph.addEdge(u, v) != bo::status::Ok)
                    throw std::logic_error("could not load benchmark edge");
            }
        }
        return graph;
    }

    // These instances are used exclusively for ordering. Their scheduling caches
    // are never queried. They start with the same order as the complete instances.
    static bo::status orderOnly(bo::StructureA& a, int u, int v) {
        return a.insertEdgeAndOrder(u, v);
    }
    static bo::status orderOnly(bo::StructureB& b, int u, int v) {
        return b.topo.addEdge(u, v, b.cycle);
    }
    static const std::vector<bo::NodeId>& order(const bo::StructureA& a) {
        return a.current_topo_order;
    }
    static const std::vector<bo::NodeId>& order(const bo::StructureB& b) {
        return b.topo.order();
    }

    template<class Structure>
    static TimedUpdate completeUpdate(Structure& graph, int u, int v) {
        using Clock = std::chrono::steady_clock;
        const auto begin = Clock::now();
        auto boundary = begin;
        const auto result = graph.insertEdgeWithMaintenance(u, v, [&] { boundary = Clock::now(); });
        const auto end = Clock::now();
        const auto order = std::chrono::duration_cast<std::chrono::nanoseconds>(boundary - begin);
        const auto total = std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin);
        return {result, total.count(), order.count(), (total - order).count()};
    }
};

}  // namespace bench
