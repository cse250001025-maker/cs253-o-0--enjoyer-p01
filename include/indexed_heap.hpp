#pragma once
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>
#include "../bench/counters.hpp"

namespace bo {
// Dense task ids. Maximum key first, smaller id first on ties. No library heap.
// push/update/erase/pop: O(log V); contains/key/top: O(1); storage: O(id capacity).
class IndexedMaxHeap {
public:
    struct Entry { int id; int64_t key; };
    bool empty() const { return heap_.empty(); }
    size_t size() const { return heap_.size(); }
    bool contains(int id) const {
        return id >= 0 && static_cast<size_t>(id) < pos_.size() && pos_[id] != absent;
    }
    const Entry& top() const {
        if (empty()) throw std::out_of_range("top of empty heap");
        return heap_[0];
    }
    int64_t key(int id) const { require(id); return heap_[pos_[id]].key; }
    void push(int id, int64_t key) {
        if (id < 0 || contains(id)) throw std::invalid_argument("invalid or duplicate heap id");
        if (static_cast<size_t>(id) >= pos_.size()) pos_.resize(static_cast<size_t>(id) + 1, absent);
        heap_.push_back({id, key});
        pos_[id] = heap_.size() - 1;
        up(heap_.size() - 1);
        BENCH_COUNT(heap_push, 1);
    }
    void update(int id, int64_t key) {
        require(id);
        size_t i = pos_[id];
        heap_[i].key = key;
        repair(i);
        BENCH_COUNT(heap_update, 1);
    }
    void erase(int id) { erase_impl(id); BENCH_COUNT(heap_remove, 1); }
    Entry pop() { Entry e = top(); erase_impl(e.id); BENCH_COUNT(heap_pop, 1); return e; }
private:
    void erase_impl(int id) {
        require(id);
        size_t i = pos_[id];
        swap_slots(i, heap_.size() - 1);
        heap_.pop_back();
        pos_[id] = absent;
        if (i < heap_.size()) repair(i);
    }
public:
    bool check_invariants() const {
        size_t count = 0;
        for (size_t id = 0; id < pos_.size(); ++id) {
            if (pos_[id] == absent) continue;
            ++count;
            if (pos_[id] >= heap_.size() || heap_[pos_[id]].id != static_cast<int>(id)) return false;
        }
        for (size_t i = 0; i < heap_.size(); ++i) {
            if (!contains(heap_[i].id) || pos_[heap_[i].id] != i) return false;
            if (i) {
                const auto& a = heap_[i]; const auto& b = heap_[(i-1)/2];
                if (a.key > b.key || (a.key == b.key && a.id < b.id)) return false;
            }
        }
        return count == size();
    }
private:
    static constexpr size_t absent = static_cast<size_t>(-1);
    std::vector<Entry> heap_;
    std::vector<size_t> pos_;
    static bool higher(const Entry& a, const Entry& b) {
        BENCH_COUNT(heap_compare, 1);
        return a.key != b.key ? a.key > b.key : a.id < b.id;
    }
    void require(int id) const {
        if (!contains(id)) throw std::out_of_range("heap id not present");
    }
    void swap_slots(size_t a, size_t b) {
        std::swap(heap_[a], heap_[b]);
        pos_[heap_[a].id] = a; pos_[heap_[b].id] = b;
    }
    void up(size_t i) {
        while (i && higher(heap_[i], heap_[(i-1)/2])) {
            size_t p = (i-1)/2; swap_slots(i, p); i = p;
        }
    }
    void down(size_t i) {
        while (i < heap_.size()/2) {
            size_t c = 2*i+1;
            if (c+1 < heap_.size() && higher(heap_[c+1], heap_[c])) ++c;
            if (!higher(heap_[c], heap_[i])) break;
            swap_slots(i, c); i = c;
        }
    }
    void repair(size_t i) {
        if (i && higher(heap_[i], heap_[(i-1)/2])) up(i); else down(i);
    }
};
} // namespace bo
