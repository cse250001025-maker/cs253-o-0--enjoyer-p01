#include "../../include/critical_path.hpp"

#include <algorithm>
#include <string>

#include "../../include/binary_heap.hpp"

namespace bo {
namespace cp {
namespace {

// Recompute ef/pred of v from its in-neighbours. Returns the new ef.
Weight recompute(const DiGraph& g, NodeId v, const std::vector<Weight>& ef, NodeId& predOut,
                 Counters* c) {
    Weight best = 0;
    NodeId who = -1;
    for (NodeId p : g.inNeighbours(v)) {
        if (c) ++c->edge_scan;
        if (who == -1 || ef[p] > best || (ef[p] == best && p < who)) {
            best = ef[p];
            who = p;
        }
    }
    predOut = who;
    return g.getWeight(v) + best;
}

}  // namespace

void computeFull(const DiGraph& g, const std::vector<NodeId>& order, std::vector<Weight>& ef,
                 std::vector<NodeId>& pred, Counters* c) {
    const std::size_t n = static_cast<std::size_t>(g.noVertices());
    ef.assign(n, 0);
    pred.assign(n, -1);
    for (NodeId v : order) {
        if (c) { ++c->v_visited; ++c->cp_v_updated; }
        ef[v] = recompute(g, v, ef, pred[v], c);
    }
}

void extendForNewVertex(Weight w, std::vector<Weight>& ef, std::vector<NodeId>& pred) {
    ef.push_back(w);
    pred.push_back(-1);
}

std::size_t propagate(const DiGraph& g, const std::vector<NodeId>& pos,
                      const std::vector<NodeId>& seeds, std::vector<Weight>& ef,
                      std::vector<NodeId>& pred, Counters* c) {
    struct ByPos {
        const std::vector<NodeId>* pos;
        bool operator()(NodeId a, NodeId b) const { return (*pos)[a] < (*pos)[b]; }
    };
    BinaryHeap<NodeId, ByPos> heap(ByPos{&pos}, c ? &c->heap_ops : nullptr);
    std::vector<char> queued(static_cast<std::size_t>(g.noVertices()), 0);
    for (NodeId s : seeds)
        if (g.valid(s) && !queued[s]) { queued[s] = 1; heap.push(s); }

    std::size_t changed = 0;
    while (!heap.empty()) {
        NodeId u = heap.pop();
        queued[u] = 0;
        if (c) ++c->v_visited;
        NodeId newPred;
        Weight nf = recompute(g, u, ef, newPred, c);
        pred[u] = newPred;  // pred can change even when ef does not (e.g. edge removal)
        if (nf == ef[u]) continue;
        ef[u] = nf;
        ++changed;
        if (c) ++c->cp_v_updated;
        for (NodeId v : g.outNeighbours(u)) {
            if (c) ++c->edge_scan;
            if (!queued[v]) { queued[v] = 1; heap.push(v); }
        }
    }
    return changed;
}

Weight length(const std::vector<Weight>& ef) {
    Weight best = 0;
    for (Weight x : ef) best = std::max(best, x);
    return best;
}

std::vector<NodeId> path(const std::vector<Weight>& ef, const std::vector<NodeId>& pred) {
    if (ef.empty()) return {};
    NodeId v = static_cast<NodeId>(std::max_element(ef.begin(), ef.end()) - ef.begin());
    std::vector<NodeId> out;
    for (; v != -1; v = pred[v]) out.push_back(v);
    std::reverse(out.begin(), out.end());
    return out;
}

std::vector<NodeId> topKByEF(const std::vector<Weight>& ef, int k, Counters* c) {
    if (k <= 0 || ef.empty()) return {};
    struct Higher {
        const std::vector<Weight>* ef;
        bool operator()(NodeId a, NodeId b) const {
            return (*ef)[a] != (*ef)[b] ? (*ef)[a] > (*ef)[b] : a < b;
        }
    };
    std::vector<NodeId> ids(ef.size());
    for (std::size_t i = 0; i < ids.size(); ++i) ids[i] = static_cast<NodeId>(i);
    BinaryHeap<NodeId, Higher> heap(Higher{&ef}, c ? &c->heap_ops : nullptr);
    heap.build(std::move(ids));
    std::vector<NodeId> out;
    const std::size_t want = std::min(static_cast<std::size_t>(k), ef.size());
    while (out.size() < want) out.push_back(heap.pop());
    return out;
}

bool check(const DiGraph& g, const std::vector<Weight>& ef, const std::vector<NodeId>& pred,
           std::string* why) {
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    const NodeId n = g.noVertices();
    if (ef.size() != static_cast<std::size_t>(n) || pred.size() != ef.size())
        return fail("C1: cache size mismatch");
    for (NodeId v = 0; v < n; ++v) {
        Weight best = 0;
        for (NodeId p : g.inNeighbours(v)) best = std::max(best, ef[p]);
        if (ef[v] != best + g.getWeight(v)) return fail("C1: invalid earliest finish");
        if (pred[v] == -1) {
            if (!g.inNeighbours(v).empty()) return fail("C3: missing path predecessor");
        } else if (!g.hasEdge(pred[v], v) || ef[pred[v]] != best) {
            return fail("C3: invalid path predecessor");
        }
    }
    if (why) why->clear();
    return true;
}

}  // namespace cp
}  // namespace bo
