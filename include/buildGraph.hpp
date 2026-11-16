
#ifndef ONCE3
#define ONCE3

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "types.hpp"

/* buildGraph.hpp defines the common interface.
An interface is an agreement about which operations an implementation must provid */

namespace bo
{

    class BuildGraph
    {
    public:
        virtual ~BuildGraph() = default; // • Virtual Destructor (virtual ~BuildGraph() = default;): This ensures that if you delete (GraphA) through a BuildGraph* pointer, It cleans up its memory properly without leaking.

        virtual const char *name() = 0; // "A", "B" or "oracle"

        virtual NodeId addTask(Weight w) = 0;           // new isolated task; -1 if w < 0
        virtual status addEdge(NodeId u, NodeId v) = 0; // u must finish before v
        virtual status removeEdge(NodeId u, NodeId v) = 0;
        virtual status setDuration(NodeId v, Weight w) = 0;

        virtual int noTasks() = 0;
        virtual int noEdges() = 0;
        virtual std::vector<NodeId> topo_order() = 0;          // any valid order
        virtual Weight earliestFinish(NodeId v) = 0;
        // Compatibility for existing tests and callers using the old spelling.
        Weight earliest_finish(NodeId v) { return earliestFinish(v); }          // -1 if v is out of range
        virtual Weight criticalLen() = 0;                      // 0 for an empty graph
        virtual std::vector<NodeId> criticalPath() = 0;        // any valid critical path
        virtual std::vector<NodeId> top_k_critical(int k) = 0; // largest ef first

        // instrumentation and testing
        virtual Counters &counters() = 0;
        // Counters only; fresh factory instances create empty graphs.
        virtual void reset() = 0;
        virtual bool checkInvariants(std::string *why) = 0; // tests only; complexity depends on implementation
    };
    std::unique_ptr<BuildGraph> make_structA();
    std::unique_ptr<BuildGraph> make_structB();
    std::unique_ptr<BuildGraph> make_oracle();
}
#endif