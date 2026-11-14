#ifndef ONCE
#define ONCE

#include <cstdint>

namespace bo {
    typedef Weight int; // Tasks duration
    typedef NodeId int; // dense vertex id, 0,..., v - 1

    enum class status {Ok, Duplicate, Invlaid, Cycle};

    char* toString(status s)
    {
        switch(s){
            case status::Ok: return "Ok";
            case status::Duplicate: return "DUP";
            case status::Invalid: return "BAD";
            case status::Cycle: return "CYCLE";
        }
        return "BAD"
    }

    struct Counters {
        int v_visited    = 0;  // ~ delta_V
        int edge_scan = 0;  // ~ delta_E
        int v_reordered  = 0;  // vertices whose topological position changed
        int cp_v_updated = 0;  // vertices whose ef was recomputed
        int heap_ops = 0;  // push + pop + update-key on BinaryHeap
    };
}

#endif 