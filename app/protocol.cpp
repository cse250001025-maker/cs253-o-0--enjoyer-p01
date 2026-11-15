#include "protocol.hpp"

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <vector>

namespace bo::app {
    std::vector<std::string> tokens (std::string& line) {
        std::vector<std::string> t;
        int i = 0, n = line.size();
        while (i < n) {
            while (i < n && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
            if (i >= n || line[i] == '#') break;
            int j = i;
            while (j < n && line[j] != ' ' && line[j] != '\t' && line[j] != '\r' && line[j] != '#') ++j;
            t.push_back(line.substr(i, j - i));
            i = j;
        }
        return t;
    }

    bool to_ll(std::string& s, long long* out) {
        if (s.empty()) return 0;
        errno = 0;
        char* end = nullptr;
        long long x = std::strtoll(s.c_str(), &end, 10);
        if (errno != 0 || *end != '\0') return 0;
        *out = x;
        return 1;
    }

    bool fitsId(long long x) {
        return x >= 0 && x <= std::numeric_limits<NodeId>::max();
    }

    void appendList(std::string& s, const std::vector<NodeId>& v) {
        for (NodeId x : v) { 
            s += ' '; 
            s += std::to_string(x);
        }
    }

    Command parseLine(std::string& line) {
        std::vector<std::string> t = tokens(line); 
        // split the input into tokens {"E", "2", "5"}
        Command c;
        if (t.empty()) return c;
        // in c.kind default value is Skip, so by default if nothing is given then no operation is performed on the thing
        c.kind = Kind::Bad; // Set Bad as the default status
        long long a = 0, b = 0;
        std::string op = t[0];
        // Now identify the operation
        if (op == "T" && t.size() == 2 && to_ll(t[1], &a)) {
            c.kind = Kind::Task; 
            c.a = a;
        } else if ((op == "E" || op == "D") && t.size() == 3 && to_ll(t[1], &a) && to_ll(t[2], &b)) {
            if (fitsId(a) & fitsId(b)) {
                c.kind = op == "E" ? Kind::Edge : Kind::Del;
                c.a = a;
                c.b = b;
            }
        } else if (op == "W" && t.size() == 3 && to_ll(t[1], &a) && to_ll(t[2], &b)) {
            if (fitsId(a)) {
                c.kind = Kind::Dur;
                c.a = a;
                c.b = b;
            }
        } else if (op == "Q" && t.size() >= 2) {
            // All query commands identify with Q - second token identifies what the query is
            /*  Q LEN	QLen	Get critical path length
                Q PATH	QPath	Get critical path
                Q ORDER	QOrder	Get topological order
                Q CHECK	QCheck	Check graph invariants
                Q EF 3	QEf	Earliest finish of task 3
                Q TOPK 5	QTopk	Get top 5 critical tasks */
            std::string q = t[1];
            if (q == "LEN" && t.size() == 2) c.kind = Kind::QLen;
            else if (q == "PATH" && t.size() == 2) c.kind = Kind::QPath;
            else if (q == "ORDER" && t.size() == 2) c.kind = Kind::QOrder;
            else if (q == "CHECK" && t.size() == 2) c.kind = Kind::QCheck;
            else if (q == "TOPK" && t.size() == 3 && to_ll(t[2], &a) && a >= 0 && a <= INT_MAX) {
                c.kind = Kind::QTopk;
                c.a = a;
            }
            else if (q == "EF" && t.size() == 3 && to_ll(t[2], &a) && fitsId(a)) {
                c.kind = Kind::QEf;
                c.a = a;
            }
        }
        return c;
    } 

    bool isUpdate(Kind k) {
        return k == Kind::Task || k == Kind::Edge || k == Kind::Del || k == Kind::Dur;
    }

    std::string execute(BuildGraph& g, Command& c) {
        switch (c.kind) {
            case Kind::Skip: return "";
            case Kind::Bad:  return "BAD";
            case Kind::Task: return g.addTask(c.a) < 0 ? "BAD" : "OK";
            case Kind::Edge: return toString(g.addEdge((int)(c.a), (int)(c.b)));
            case Kind::Del:  return toString(g.removeEdge((int)(c.a), (int)(c.b)));
            case Kind::Dur:  return toString(g.setDuration((int)(c.a), c.b));
            case Kind::QLen: return "LEN " + std::to_string(g.criticalLen());
            case Kind::QPath: { 
                std::string s = "PATH"; 
                appendList(s, g.criticalPath()); 
                return s;
            }
            case Kind::QOrder: { 
                std::string s = "ORDER"; 
                appendList(s, g.topo_order()); 
                return s;
            }
            case Kind::QEf: {
                Weight x = g.earliest_finish((int)(c.a));
                return x < 0 ? "BAD" : "EF " + std::to_string(x);
            }
            case Kind::QTopk: { 
                std::string s = "TOPK"; 
                appendList(s, g.top_k_critical((int)(c.a))); 
                return s;
            }
            case Kind::QCheck: {
                std::string why;
                return g.checkInvariants(&why) ? "CHECK OK" : "CHECK FAIL " + why;
            }
        }
        return "BAD";
    }
}
