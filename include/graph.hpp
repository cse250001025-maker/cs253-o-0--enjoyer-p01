#ifndef ONCE2
#define ONCE2
#include "types.hpp"
#include <algorithm>
#include <limits>
#include <string>
#include <vector>
namespace bo
{
    // Storage only: BuildGraph implementations are responsible for cycle rejection.
    class DiGraph
    {
        std::vector<Weight> weights_;
        std::vector<std::vector<NodeId>> out_, in_;
        int edges_ = 0;

        bool setError(std::string *why, const char *message) const
        {
            if (why)
                *why = message;
            return false;
        }

    public:
        bool valid(NodeId v) const { return v >= 0 && static_cast<std::size_t>(v) < weights_.size(); }
        NodeId addVertex(Weight w)
        {
            if (w < 0 || weights_.size() >= static_cast<std::size_t>(std::numeric_limits<NodeId>::max()))
                return -1;
            weights_.push_back(w);
            try
            {
                out_.emplace_back();
            }
            catch (...)
            {
                weights_.pop_back();
                throw;
            }
            try
            {
                in_.emplace_back();
            }
            catch (...)
            {
                out_.pop_back();
                weights_.pop_back();
                throw;
            }
            return static_cast<NodeId>(weights_.size() - 1);
        }
        int noVertices() const {
            return static_cast<int>(weights_.size());
        }
        int noEdges() const {
            return edges_;
        }

        Weight getWeight(NodeId v) const {
            return valid(v) ? weights_[v] : -1;
        }
        const std::vector<NodeId> &outNeighbours(NodeId v) const { return out_.at(v); }
        const std::vector<NodeId> &inNeighbours(NodeId v) const { return in_.at(v); }
        bool hasEdge(NodeId u, NodeId v) const
        {
            if (!valid(u) || !valid(v))
                return false;
            if (out_[u].size() <= in_[v].size())
                return std::find(out_[u].begin(), out_[u].end(), v) != out_[u].end();
            return std::find(in_[v].begin(), in_[v].end(), u) != in_[v].end();
        }
        status addEdge(NodeId u, NodeId v)
        {
            if (!valid(u) || !valid(v) || u == v)
                return status::Invalid;
            if (hasEdge(u, v))
                return status::Duplicate;
            if (edges_ == std::numeric_limits<int>::max())
                return status::Invalid;
            out_[u].push_back(v);
            try
            {
                in_[v].push_back(u);
            }
            catch (...)
            {
                out_[u].pop_back();
                throw;
            }
            ++edges_;
            return status::Ok;
        }
        status removeEdge(NodeId u, NodeId v)
        {
            if (!hasEdge(u, v))
                return status::Invalid;
            out_[u].erase(std::find(out_[u].begin(), out_[u].end(), v));
            in_[v].erase(std::find(in_[v].begin(), in_[v].end(), u));
            --edges_;
            return status::Ok;
        }
        status setWeight(NodeId v, Weight w)
        {
            if (!valid(v) || w < 0)
                return status::Invalid;
            weights_[v] = w;
            return status::Ok;
        }
        // O(V+E) time and auxiliary storage; acyclicity is checked by the order engine.
        bool checkInvariants(std::string *why) const
        {
            const int n = noVertices();
            if (out_.size() != weights_.size() || in_.size() != weights_.size())
                return setError(why, "G1: storage sizes");

            std::vector<std::vector<NodeId>> expected(n);
            std::vector<NodeId> seen(n, -1);
            std::size_t edges = 0;
            for (NodeId u = 0; u < n; ++u)
            {
                if (weights_[u] < 0)
                    return setError(why, "G4: negative duration");
                for (NodeId v : out_[u])
                {
                    if (!valid(v) || u == v || seen[v] == u)
                        return setError(why, "G2: invalid or duplicate edge");
                    seen[v] = u;
                    expected[v].push_back(u);
                    ++edges;
                }
            }
            std::fill(seen.begin(), seen.end(), -1);
            for (NodeId v = 0; v < n; ++v)
            {
                if (in_[v].size() != expected[v].size())
                    return setError(why, "G1: degree mismatch");
                for (NodeId u : expected[v])
                    seen[u] = v;
                for (NodeId u : in_[v])
                {
                    if (!valid(u) || seen[u] != v)
                        return setError(why, "G1: reciprocal adjacency mismatch");
                    seen[u] = -1;
                }
            }
            if (edges != static_cast<std::size_t>(edges_))
                return setError(why, "G3: edge count");
            if (why)
                why->clear();
            return true;
        }
    };
}
#endif
