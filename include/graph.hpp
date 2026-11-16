#ifndef ONCE2
#define ONCE2

#include "types.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace bo {

    class DiGraph {
        private:
            std::vector<Weight> W;
            std::vector<std::vector<NodeId>> out, in;
            int edges = 0;

            bool setError(std::string* why, const std::string& message) const {
                if (why != nullptr) {
                    *why = message;
                }
                return 0;
            }


            static void eraseOne(std::vector<NodeId>& a, NodeId v) {
                for (std::size_t i = 0; i < a.size(); ++i) {
                    if (a[i] == v) {
                        a[i] = a.back();
                        a.pop_back();
                        return;
                    }
                }
            }

        public:
            const std::vector<NodeId>& outNeighbours(NodeId v) const { return out.at(v); }
            const std::vector<NodeId>& inNeighbours(NodeId v) const { return in.at(v); }
            Weight getWeight(NodeId v) const { return W.at(v); }

            bool valid(NodeId v) const
            {
                return v >= 0 && static_cast<std::size_t>(v) < W.size();
            }

            NodeId addVertex(Weight w)
            {
                if (w < 0) return -1;
                W.push_back(w);
                out.emplace_back();
                in.emplace_back();
                return (W.size() - 1);
            }

            bool hasEdge(NodeId u, NodeId v) const
            {
                if (!valid(u) || !valid(v)) return 0;
                auto& o = out[u];
                auto& i = in[v];
                if (o.size() <= i.size()) {
                    for (NodeId x : o) if (x == v) return 1;
                } else {
                    for (NodeId x : i) if (x == u) return 1;
                }
                return 0;
            }

            status addEdge(NodeId u, NodeId v)
            {
                if (!valid(u) || !valid(v) || u == v) return status::Invalid;
                if (hasEdge(u, v)) return status::Duplicate;
                out[u].push_back(v);
                in[v].push_back(u);
                ++edges;                
                return status::Ok;
            }

            status removeEdge(NodeId u, NodeId v)
            {
                if (!valid(u) || !valid(v) || !hasEdge(u,v)) return status::Invalid;
                eraseOne(out[u], v);
                eraseOne(in[v], u);
                --edges;
                return status::Ok;
            }

            status setWeight(NodeId v, Weight w)
            {
                if (!valid(v) || w < 0) return status::Invalid;
                W[v] = w;
                return status::Ok;
            }
            int noVertices() const { return static_cast<int>(W.size()); }
            int noEdges() const { return edges; }

            bool checkInvariants(std::string* why) const {
                // what the checkInvariants is doing is checking the validity of the constructed graph

                // G1: Edge consistency	Every u → v in out[u] must also appear as u in in[v], and vice versa
                // G2: No invalid edges	No self-loops or duplicate edges
                // G3: Edge count consistency	Total outgoing edges and incoming edges must each equal edges
                // G4: Valid weights	All task durations must be nonnegative
                int sum_out = 0;
                int sum_in = 0;
                int tot_vx = noVertices();

                for (int v = 0; v < tot_vx; ++v) {
                    if (W[v] < 0) {
                        return setError(why, "G4: negative weight at " + std::to_string(v));
                    }
                    int out_count = out[v].size();
                    int in_count = in[v].size();
                    sum_out += out_count;
                    sum_in += in_count;

                    for (int i = 0; i < out_count; ++i) {
                        int s = out[v][i];

                        if (!valid(s)) {
                            return setError(why, "G1: out-neighbour out of range");
                        }
                        if (s == v) {
                            return setError(why, "G2: self-loop at " + std::to_string(v));
                        }

                        for (int j = i + 1; j < out_count; ++j) {
                            if (out[v][j] == s) {
                                return setError(why, "G2: duplicate edge from " + std::to_string(v));
                            }
                        }

                        // Ensure v appears in s's incoming edge list
                        bool found = 0;
                        for (std::size_t k = 0; k < in[s].size(); ++k) {
                            if (in[s][k] == v) {
                                found = 1;
                                break;
                            }
                        }
                        if (!found) {
                            return setError(why, "G1: edge missing from in-list");
                        }
                    }

                    // Check all of the incoming edges to vertex v
                    for (int i = 0; i < in_count; ++i) {
                        int p = in[v][i];

                        if (!valid(p)) {
                            return setError(why, "G1: in-neighbour out of range");
                        }
                        // Make sure that v must appear in the p's out adjacency list
                        bool found = 0;
                        for (std::size_t k = 0; k < out[p].size(); ++k) {
                            if (out[p][k] == v) {
                                found = 1;
                                break;
                            }
                        }
                        if (!found) {
                            return setError(why, "G1: edge missing from out-list");
                        }
                    }
                }
                if ((sum_out != edges) || sum_in != (edges)) {
                    return setError(why, "G3: degree sums differ from E");
                }
                return 1;
            }

    };
}
#endif
