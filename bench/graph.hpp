// bench/graph.hpp -- minimal DAG container used by the bench/ module.
// Task ids are 0..n-1 (stable, totally ordered). Durations are nonnegative int64.
//
// Invariants maintained by add_edge(): out[u] contains v exactly as often as in[v] contains u,
// and m == total number of out-list entries. The container itself does NOT reject self-loops,
// duplicate edges or cycles -- generators and callers are responsible for building a DAG
// (critical_path() and the order routines report a cycle instead of assuming there is none).
#pragma once
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace bench {

struct Graph {
    int n = 0;
    std::vector<int64_t> dur;
    std::vector<std::vector<int>> out;  // out[u] = tasks that depend on u
    std::vector<std::vector<int>> in;   // in[v]  = prerequisites of v
    size_t m = 0;

    // A negative task count is treated as 0 (members are initialised in declaration order, so
    // dur/out/in below use the already-clamped n).
    explicit Graph(int n_ = 0) : n(n_ < 0 ? 0 : n_), dur(n, 0), out(n), in(n) {}

    // Precondition: 0 <= u, v < n (checked by assert in debug builds).
    void add_edge(int u, int v) {
        assert(u >= 0 && u < n && v >= 0 && v < n);
        out[u].push_back(v);
        in[v].push_back(u);
        ++m;
    }
};

}  // namespace bench
