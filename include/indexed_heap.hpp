// include/indexed_heap.hpp -- indexed max-heap over task ids 0..capacity-1, keyed by Weight.
//
// Invariants (INTERFACE.md section 7):
//   H1  heap order: every node's key is >= its children's keys
//   H2  index map: index_of[id] is the heap slot holding id (-1 when id is not in the heap),
//       maintained on EVERY swap/move, including sift-up, sift-down and removal
//   H3  size() == pushes - pops - removals
// Ties are broken by smaller id first, so the pop order is deterministic.
//
// push/pop/update/remove O(log n); contains/key/top O(1). update() handles key increases
// (sift up) and decreases (sift down) and is a no-op for an unchanged key.
// *heap_ops (optional) counts push, pop, remove and each update that changes a key.
#ifndef BO_INDEXED_HEAP_HPP
#define BO_INDEXED_HEAP_HPP

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "types.hpp"

namespace bo {

class IndexedMaxHeap {
public:
    explicit IndexedMaxHeap(std::size_t capacity = 0, std::uint64_t* heap_ops = nullptr)
        : index_of_(capacity, -1), key_(capacity, 0), ops_(heap_ops) {}

    // Grow the id universe (new ids start outside the heap). Never shrinks.
    void reserveIds(std::size_t capacity) {
        if (capacity > index_of_.size()) {
            index_of_.resize(capacity, -1);
            key_.resize(capacity, 0);
        }
    }

    bool empty() const { return heap_.empty(); }
    std::size_t size() const { return heap_.size(); }
    bool contains(NodeId id) const { return inRange(id) && index_of_[id] != -1; }
    Weight key(NodeId id) const { requireIn(id); return key_[id]; }
    NodeId topId() const { requireNonEmpty(); return heap_.front(); }
    Weight topKey() const { requireNonEmpty(); return key_[heap_.front()]; }

    // Returns false (no change) if id is out of range or already present.
    bool push(NodeId id, Weight k) {
        if (!inRange(id) || index_of_[id] != -1) return false;
        count();
        key_[id] = k;
        heap_.push_back(id);
        index_of_[id] = static_cast<NodeId>(heap_.size() - 1);
        siftUp(heap_.size() - 1);
        return true;
    }

    NodeId pop() {
        requireNonEmpty();
        count();
        NodeId top = heap_.front();
        removeAt(0);
        return top;
    }

    // Change the key of an id already in the heap. Returns false if absent.
    bool update(NodeId id, Weight k) {
        if (!contains(id)) return false;
        if (key_[id] == k) return true;
        count();
        Weight old = key_[id];
        key_[id] = k;
        std::size_t i = static_cast<std::size_t>(index_of_[id]);
        if (k > old) siftUp(i); else siftDown(i);
        return true;
    }

    // Remove an arbitrary id. Returns false if absent.
    bool remove(NodeId id) {
        if (!contains(id)) return false;
        count();
        removeAt(static_cast<std::size_t>(index_of_[id]));
        return true;
    }

    // Test hook: verifies H1 and H2 (H3 is size() == heap_.size() by construction, and every
    // id marked present is counted exactly once below). O(n).
    bool checkInvariants(std::string* why = nullptr) const {
        auto fail = [&](const char* m) { if (why) *why = m; return false; };
        for (std::size_t i = 0; i < heap_.size(); ++i) {
            NodeId id = heap_[i];
            if (!inRange(id) || index_of_[id] != static_cast<NodeId>(i)) return fail("H2: index_of mismatch");
            if (i > 0 && better(id, heap_[(i - 1) / 2])) return fail("H1: child beats parent");
        }
        std::size_t present = 0;
        for (NodeId s : index_of_) if (s != -1) ++present;
        if (present != heap_.size()) return fail("H2/H3: index_of has stale entries");
        if (why) why->clear();
        return true;
    }

private:
    bool inRange(NodeId id) const { return id >= 0 && static_cast<std::size_t>(id) < index_of_.size(); }
    void requireIn(NodeId id) const { if (!inRange(id)) throw std::out_of_range("heap id out of range"); }
    void requireNonEmpty() const { if (heap_.empty()) throw std::logic_error("empty heap"); }
    void count() { if (ops_) ++*ops_; }

    // a outranks b: larger key, ties -> smaller id.
    bool better(NodeId a, NodeId b) const {
        return key_[a] != key_[b] ? key_[a] > key_[b] : a < b;
    }

    // The ONLY place heap slots are written, so index_of_ cannot drift.
    void place(std::size_t slot, NodeId id) {
        heap_[slot] = id;
        index_of_[id] = static_cast<NodeId>(slot);
    }

    void siftUp(std::size_t i) {
        NodeId x = heap_[i];
        while (i > 0) {
            std::size_t p = (i - 1) / 2;
            if (!better(x, heap_[p])) break;
            place(i, heap_[p]);
            i = p;
        }
        place(i, x);
    }

    void siftDown(std::size_t i) {
        const std::size_t n = heap_.size();
        NodeId x = heap_[i];
        for (;;) {
            std::size_t c = 2 * i + 1;
            if (c >= n) break;
            if (c + 1 < n && better(heap_[c + 1], heap_[c])) ++c;
            if (!better(heap_[c], x)) break;
            place(i, heap_[c]);
            i = c;
        }
        place(i, x);
    }

    void removeAt(std::size_t i) {
        NodeId gone = heap_[i];
        NodeId last = heap_.back();
        heap_.pop_back();
        index_of_[gone] = -1;
        if (i == heap_.size()) return;  // removed the last slot
        place(i, last);
        // The moved element may need to go either way.
        siftUp(i);
        siftDown(static_cast<std::size_t>(index_of_[last]));
    }

    std::vector<NodeId> heap_;
    std::vector<NodeId> index_of_;
    std::vector<Weight> key_;
    std::uint64_t* ops_;
};

}  // namespace bo
#endif
