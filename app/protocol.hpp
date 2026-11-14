// app/protocol.hpp : text protocol of ./bin/run_ops.
// The grammar is specified in INTERFACE.md section 10.

#ifndef ONCE4
#define ONCE4

#include <string>
#include <climits>
#include "buildGraph.hpp"

namespace bo::app{
    enum class Kind { Skip, Task, Edge, Del, Dur, QLen, QPath, QOrder, QEf, QTopk, QCheck, Bad };

    struct Command {
        Kind kind = Kind::Skip;
        long long a = 0;
        long long b = 0;
    };
    Command parseLine(std::string& line);

    std::string execute(BuildGraph& g, Command& c);
    bool isUpdate(Kind k);
}
#endif