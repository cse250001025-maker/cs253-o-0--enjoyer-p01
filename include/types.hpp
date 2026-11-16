#ifndef ONCE
#define ONCE

#include <cstdint>

namespace bo
{
    typedef std::int64_t Weight; // Tasks duration
    typedef std::int32_t NodeId; // dense vertex id, 0,..., v - 1

    enum class status
    {
        Ok,
        Duplicate,
        Invalid,
        Cycle
    };

    inline const char *toString(status s)
    {
        switch (s)
        {
        case status::Ok:
            return "OK";
        case status::Duplicate:
            return "DUP";
        case status::Invalid:
            return "BAD";
        case status::Cycle:
            return "CYCLE";
        }
        return "BAD";
    }

    struct Counters
    {
        std::uint64_t v_visited = 0;    // ~ delta_V
        std::uint64_t edge_scan = 0;    // ~ delta_E
        std::uint64_t v_reordered = 0;  // vertices whose topological position changed
        std::uint64_t cp_v_updated = 0; // vertices whose ef was recomputed
        std::uint64_t heap_ops = 0;     // push + pop + update-key on BinaryHeap
    };
}

#endif