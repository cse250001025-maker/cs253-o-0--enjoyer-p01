// bench/binary_heap.hpp -- binary heap written from scratch (no std::priority_queue).
//
// Higher(a, b) must return true when a has STRICTLY higher priority than b.
//   max-heap on durations:  Higher = [](x, y){ return x > y; }
//   min-heap on task ids:   Higher = [](x, y){ return x < y; }
//
// Operations: push O(log n), pop O(log n), top O(1), build (Floyd) O(n).
//
// Counters (compiled out with -DBENCH_NO_COUNTERS): every call of push() adds 1 to heap_push,
// every call of pop() adds 1 to heap_pop, and every key comparison made by sift-up/sift-down
// adds 1 to heap_compare. build() performs only comparisons: it counts neither pushes nor pops.
// Equal-priority elements may come out in any order; encode ties in Higher if order matters.
#pragma once
#include <cassert>
#include <cstddef>
#include <utility>
#include <vector>

#include "counters.hpp"

namespace bench {

template <class T, class Higher>
class BinaryHeap {
public:
    explicit BinaryHeap(Higher higher = Higher()) : higher_(higher) {}

    bool empty() const { return a_.empty(); }
    size_t size() const { return a_.size(); }
    const T& top() const {  // precondition: !empty()
        assert(!a_.empty());
        return a_.front();
    }

    void push(const T& x) {
        BENCH_COUNT(heap_push, 1);
        a_.push_back(x);
        sift_up(a_.size() - 1);
    }

    T pop() {  // precondition: !empty()
        assert(!a_.empty());
        BENCH_COUNT(heap_pop, 1);
        T result = std::move(a_.front());
        if (a_.size() > 1) {  // with one element front() and back() are the same object
            a_.front() = std::move(a_.back());
            a_.pop_back();
            sift_down(0);
        } else {
            a_.pop_back();
        }
        return result;
    }

    // Replace contents with xs and heapify bottom-up in O(n).
    void build(std::vector<T> xs) {
        a_ = std::move(xs);
        for (size_t i = a_.size() / 2; i-- > 0;) sift_down(i);
    }

private:
    bool higher(const T& x, const T& y) {
        BENCH_COUNT(heap_compare, 1);
        return higher_(x, y);
    }

    void sift_up(size_t i) {
        T x = std::move(a_[i]);
        while (i > 0) {
            size_t parent = (i - 1) / 2;
            if (!higher(x, a_[parent])) break;
            a_[i] = std::move(a_[parent]);
            i = parent;
        }
        a_[i] = std::move(x);
    }

    void sift_down(size_t i) {
        size_t n = a_.size();
        T x = std::move(a_[i]);
        while (true) {
            size_t child = 2 * i + 1;
            if (child >= n) break;
            if (child + 1 < n && higher(a_[child + 1], a_[child])) ++child;
            if (!higher(a_[child], x)) break;
            a_[i] = std::move(a_[child]);
            i = child;
        }
        a_[i] = std::move(x);
    }

    std::vector<T> a_;
    Higher higher_;
};

}  // namespace bench
