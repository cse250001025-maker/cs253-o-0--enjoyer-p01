// bench/counters.hpp -- operation counters for the Analyst (bench/) module.
//
// Usage inside any structure under study:
//     #include "../../bench/counters.hpp"
//     BENCH_COUNT(edges_scanned, 1);
//
// Build with -DBENCH_NO_COUNTERS to compile every counter out (timing runs). In that mode
// BENCH_COUNT expands to an *unevaluated* expression: it still has to type-check (so a typo in
// a field name is caught in both builds, and variables used only for counting do not trigger
// "unused" warnings) but it generates no code and its arguments are never evaluated. Do not
// put side effects in the arguments of BENCH_COUNT.
//
// The counters are a single process-wide object and are NOT thread-safe; the harness is
// single-threaded. The count `n` must be non-negative (it is converted to uint64_t).
#pragma once
#include <cstdint>

namespace bench {

struct Counters {
    uint64_t vertices_processed = 0;  // vertices dequeued / popped / finished
    uint64_t edges_scanned = 0;       // adjacency-list entries examined
    uint64_t edges_relaxed = 0;       // ES / LS updates in the critical-path passes
    uint64_t heap_push = 0;
    uint64_t heap_pop = 0;
    uint64_t heap_update = 0;         // indexed key changes
    uint64_t heap_remove = 0;         // explicit indexed removals (not pop)
    uint64_t heap_compare = 0;        // key comparisons made inside the heap
    uint64_t affected_vertices = 0;   // incremental update: |deltaF| + |deltaB|
    uint64_t affected_edges = 0;      // incremental update: edges scanned in the region

    void reset() { *this = Counters{}; }
};

inline Counters& global() {
    static Counters c;
    return c;
}

#ifdef BENCH_NO_COUNTERS
inline constexpr bool kCountersEnabled = false;
#else
inline constexpr bool kCountersEnabled = true;
#endif

}  // namespace bench

#ifdef BENCH_NO_COUNTERS
// Unevaluated operand of sizeof: type-checked, never executed, no code generated.
#define BENCH_COUNT(field, n) ((void)sizeof(::bench::global().field += static_cast<uint64_t>(n)))
#else
#define BENCH_COUNT(field, n) (::bench::global().field += static_cast<uint64_t>(n))
#endif
