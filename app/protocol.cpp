#include "protocol.hpp"

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <vector>

namespace bo {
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

    void appendList(std::string& s, std::vector<NodeId>& v) {
        for (NodeId x : v) { 
            s += ' '; 
            s += std::to_string(x);
        }
    }

    Command parseLine(std::string& line) {
        std::vector<std::string> t = tokens(line);
        Command c;
        if (t.empty()) return c;

        c.kind = Kind::Bad;
        long long a = 0, b = 0;
        std::string& op = t[0];
        // rem
    } 
}