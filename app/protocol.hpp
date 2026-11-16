#ifndef BO_PROTOCOL_HPP
#define BO_PROTOCOL_HPP
#include <string>
#include "buildGraph.hpp"
namespace bo::app
{
    enum class Kind
    {
        Skip,
        Task,
        Edge,
        Del,
        Dur,
        QLen,
        QPath,
        QOrder,
        QEf,
        QTopk,
        QCheck,
        Bad
    };
    struct Command
    {
        Kind kind = Kind::Skip;
        long long a = 0, b = 0;
    };
    Command parseLine(const std::string &line);
    std::string execute(BuildGraph &g, const Command &c);
    bool isUpdate(Kind k);
}
#endif
