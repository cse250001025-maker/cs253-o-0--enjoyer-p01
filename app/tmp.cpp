// app/protocol.cpp : parsing and execution of run_ops commands (owner: Darshik).
#include "protocol.hpp" 

#include <cerrno>
#include <cstdlib>
#include <limits>
#include <vector>

namespace bo::app {
namespace {

std::vector<std::string> tokens(const std::string& line) {
  std::vector<std::string> t;
  std::size_t i = 0, n = line.size();
  while (i < n) {
    while (i < n && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
    if (i >= n || line[i] == '#') break;
    std::size_t j = i;
    while (j < n && line[j] != ' ' && line[j] != '\t' && line[j] != '\r' && line[j] != '#') ++j;
    t.push_back(line.substr(i, j - i));
    i = j;
  }
  return t;
}

bool to_ll(const std::string& s, long long* out) {
  if (s.empty()) return false;
  errno = 0;
  char* end = nullptr;
  long long x = std::strtoll(s.c_str(), &end, 10);
  if (errno != 0 || *end != '\0') return false;
  *out = x;
  return true;
}

bool fits_id(long long x) {
  return x >= 0 && x <= std::numeric_limits<NodeId>::max();
}

void append_list(std::string& s, const std::vector<NodeId>& v) {
  for (NodeId x : v) { s += ' '; s += std::to_string(x); }
}

}  // namespace

Command parse_line(const std::string& line) {
  std::vector<std::string> t = tokens(line);
  Command c;
  if (t.empty()) return c;                       // Skip
  c.kind = Kind::Bad;
  long long a = 0, b = 0;
  const std::string& op = t[0];
  if (op == "T" && t.size() == 2 && to_ll(t[1], &a)) {
    c.kind = Kind::Task; c.a = a;
  } else if ((op == "E" || op == "D") && t.size() == 3 && to_ll(t[1], &a) && to_ll(t[2], &b)) {
    if (fits_id(a) && fits_id(b)) { c.kind = op == "E" ? Kind::Edge : Kind::Del; c.a = a; c.b = b; }
  } else if (op == "W" && t.size() == 3 && to_ll(t[1], &a) && to_ll(t[2], &b)) {
    if (fits_id(a)) { c.kind = Kind::Dur; c.a = a; c.b = b; }
  } else if (op == "Q" && t.size() >= 2) {
    const std::string& q = t[1];
    if (q == "LEN" && t.size() == 2) c.kind = Kind::QLen;
    else if (q == "PATH" && t.size() == 2) c.kind = Kind::QPath;
    else if (q == "ORDER" && t.size() == 2) c.kind = Kind::QOrder;
    else if (q == "CHECK" && t.size() == 2) c.kind = Kind::QCheck;
    else if (q == "EF" && t.size() == 3 && to_ll(t[2], &a) && fits_id(a)) { c.kind = Kind::QEf; c.a = a; }
    else if (q == "TOPK" && t.size() == 3 && to_ll(t[2], &a) && a >= 0 &&
             a <= std::numeric_limits<int>::max()) { c.kind = Kind::QTopk; c.a = a; }
  }
  return c;
}

bool is_update(Kind k) {
  return k == Kind::Task || k == Kind::Edge || k == Kind::Del || k == Kind::Dur;
}

std::string execute(BuildGraph& g, const Command& c) {
  switch (c.kind) {
    case Kind::Skip: return "";
    case Kind::Bad:  return "BAD";
    case Kind::Task: return g.add_task(c.a) < 0 ? "BAD" : "OK";
    case Kind::Edge: return to_string(g.add_edge(static_cast<NodeId>(c.a), static_cast<NodeId>(c.b)));
    case Kind::Del:  return to_string(g.remove_edge(static_cast<NodeId>(c.a), static_cast<NodeId>(c.b)));
    case Kind::Dur:  return to_string(g.set_duration(static_cast<NodeId>(c.a), c.b));
    case Kind::QLen: return "LEN " + std::to_string(g.critical_length());
    case Kind::QPath: { std::string s = "PATH"; append_list(s, g.critical_path()); return s; }
    case Kind::QOrder: { std::string s = "ORDER"; append_list(s, g.topo_order()); return s; }
    case Kind::QEf: {
      Weight x = g.earliest_finish(static_cast<NodeId>(c.a));
      return x < 0 ? "BAD" : "EF " + std::to_string(x);
    }
    case Kind::QTopk: { std::string s = "TOPK"; append_list(s, g.top_k_critical(static_cast<int>(c.a))); return s; }
    case Kind::QCheck: {
      std::string why;
      return g.check_invariants(&why) ? "CHECK OK" : "CHECK FAIL " + why;
    }
  }
  return "BAD";
}

}  // namespace bo::app
