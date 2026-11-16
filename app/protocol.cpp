#include "protocol.hpp"
#include <charconv>
#include <limits>
#include <sstream>
#include <vector>
namespace bo::app
{
    namespace
    {
        bool number(const std::string &s, long long &x)
        {
            auto r = std::from_chars(s.data(), s.data() + s.size(), x);
            return r.ec == std::errc() && r.ptr == s.data() + s.size();
        }
        bool id(long long x) { return x >= 0 && x <= std::numeric_limits<NodeId>::max(); }
        std::string list(const char *prefix, const std::vector<NodeId> &xs)
        {
            std::string s(prefix);
            for (auto x : xs)
                s += " " + std::to_string(x);
            return s;
        }
    }
    Command parseLine(const std::string &line)
    {
        std::istringstream in(line.substr(0, line.find('#')));
        std::vector<std::string> t;
        for (std::string s; in >> s;)
            t.push_back(s);
        Command c;
        if (t.empty())
            return c;
        c.kind = Kind::Bad;
        if (t[0] == "T" && t.size() == 2 && number(t[1], c.a) && c.a >= 0)
            c.kind = Kind::Task;
        else if ((t[0] == "E" || t[0] == "D" || t[0] == "W") && t.size() == 3 && number(t[1], c.a) && number(t[2], c.b) && id(c.a))
        {
            if (t[0] == "W" && c.b >= 0)
                c.kind = Kind::Dur;
            else if (t[0] != "W" && id(c.b))
                c.kind = t[0] == "E" ? Kind::Edge : Kind::Del;
        }
        else if (t[0] == "Q" && t.size() >= 2)
        {
            if (t.size() == 2)
            {
                if (t[1] == "LEN")
                    c.kind = Kind::QLen;
                else if (t[1] == "PATH")
                    c.kind = Kind::QPath;
                else if (t[1] == "ORDER")
                    c.kind = Kind::QOrder;
                else if (t[1] == "CHECK")
                    c.kind = Kind::QCheck;
            }
            else if (t.size() == 3 && number(t[2], c.a) && id(c.a))
            {
                if (t[1] == "EF")
                    c.kind = Kind::QEf;
                else if (t[1] == "TOPK")
                    c.kind = Kind::QTopk;
            }
        }
        return c;
    }
    bool isUpdate(Kind k) { return k == Kind::Task || k == Kind::Edge || k == Kind::Del || k == Kind::Dur; }
    std::string execute(BuildGraph &g, const Command &c)
    {
        switch (c.kind)
        {
        case Kind::Skip:
            return "";
        case Kind::Bad:
            return "BAD";
        case Kind::Task:
            return g.addTask(c.a) < 0 ? "BAD" : "OK";
        case Kind::Edge:
            return toString(g.addEdge(static_cast<NodeId>(c.a), static_cast<NodeId>(c.b)));
        case Kind::Del:
            return toString(g.removeEdge(static_cast<NodeId>(c.a), static_cast<NodeId>(c.b)));
        case Kind::Dur:
            return toString(g.setDuration(static_cast<NodeId>(c.a), c.b));
        case Kind::QLen:
            return "LEN " + std::to_string(g.criticalLen());
        case Kind::QPath:
            return list("PATH", g.criticalPath());
        case Kind::QOrder:
            return list("ORDER", g.topo_order());
        case Kind::QEf:
        {
            auto x = g.earliestFinish(static_cast<NodeId>(c.a));
            return x < 0 ? "BAD" : "EF " + std::to_string(x);
        }
        case Kind::QTopk:
            return list("TOPK", g.top_k_critical(static_cast<int>(c.a)));
        case Kind::QCheck:
        {
            std::string why;
            return g.checkInvariants(&why) ? "CHECK OK" : "CHECK FAIL " + why;
        }
        }
        return "BAD";
    }
}
