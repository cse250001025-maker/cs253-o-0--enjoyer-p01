#include "struct_b.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace struct_b {

IncrementalTopo::IncrementalTopo(int vertex_count)
    : n_(vertex_count) {

    if (n_ < 0) {
        throw std::invalid_argument("negative vertex count");
    }

    out_.resize(n_);
    in_.resize(n_);
    order_.resize(n_);
    pos_.resize(n_);

    forward_seen_.assign(n_, 0);
    backward_seen_.assign(n_, 0);
    search_parent_.assign(n_, -1);

    // An empty graph accepts any permutation.
    std::iota(order_.begin(), order_.end(), 0);
    std::iota(pos_.begin(), pos_.end(), 0);
}

void IncrementalTopo::check_vertex(Vertex v) const {
    if (v < 0 || v >= n_) {
        throw std::out_of_range("vertex ID outside [0, n)");
    }
}

void IncrementalTopo::require_ready() const {
    if (!ready_) {
        throw std::logic_error(
            "graph has no valid order; initialize with a DAG first"
        );
    }
}

void IncrementalTopo::add_edge_unchecked(Vertex u, Vertex v) {
    out_[u].push_back(v);
    in_[v].push_back(u);
    ++edge_count_;
}

void IncrementalTopo::begin_search() {
    if (epoch_ == std::numeric_limits<std::uint64_t>::max()) {
        std::fill(forward_seen_.begin(), forward_seen_.end(), 0);
        std::fill(backward_seen_.begin(), backward_seen_.end(), 0);
        epoch_ = 1;
    } else {
        ++epoch_;
    }
}

const std::vector<Vertex>& IncrementalTopo::order() const {
    require_ready();
    return order_;
}

int IncrementalTopo::position(Vertex v) const {
    check_vertex(v);
    require_ready();
    return pos_[v];
}

int IncrementalTopo::vertex_count() const noexcept {
    return n_;
}

std::size_t IncrementalTopo::edge_count() const noexcept {
    return edge_count_;
}

bool IncrementalTopo::validate() const {
    if (!ready_) {
        return false;
    }

    if (order_.size() != static_cast<std::size_t>(n_) ||
        pos_.size() != static_cast<std::size_t>(n_)) {
        return false;
    }

    std::vector<unsigned char> seen(n_, 0);

    for (int i = 0; i < n_; ++i) {
        Vertex v = order_[i];

        if (v < 0 || v >= n_ || seen[v]) {
            return false;
        }

        seen[v] = 1;

        if (pos_[v] != i) {
            return false;
        }
    }

    std::size_t counted_edges = 0;

    for (Vertex u = 0; u < n_; ++u) {
        for (Vertex v : out_[u]) {
            if (v < 0 || v >= n_ || pos_[u] >= pos_[v]) {
                return false;
            }

            ++counted_edges;
        }
    }

    return counted_edges == edge_count_;
}

} // namespace struct_b