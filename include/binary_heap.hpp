// include/binary_heap.hpp -- plain binary heap, written from scratch (no std::priority_queue).
//
// Higher(a, b) returns true when a has STRICTLY higher priority than b.
//   max-heap on durations: Higher = [](x, y){ return x > y; }
// push/pop O(log n), top O(1), build (Floyd) O(n).
// Every push, pop adds 1 to *heap_ops when a counter pointer is supplied (INTERFACE.md section 6).
#ifndef BO_BINARY_HEAP_HPP
#define BO_BINARY_HEAP_HPP

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace bo {

template <class T, class Higher>
class BinaryHeap {
public:
    explicit BinaryHeap(Higher higher = Higher(), std::uint64_t* heap_ops = nullptr)
        : higher_(higher), ops_(heap_ops) {}

    bool empty() const { return a_.empty(); }
    std::size_t size() const { return a_.size(); }
    const T& top() const {
        if (a_.empty()) throw std::logic_error("top of empty heap");
        return a_.front();
    }

    void push(const T& x) {
        count();
        a_.push_back(x);
        siftUp(a_.size() - 1);
    }

    T pop() {
        if (a_.empty()) throw std::logic_error("pop from empty heap");
        count();
        T result = std::move(a_.front());
        if (a_.size() > 1) {
            a_.front() = std::move(a_.back());
            a_.pop_back();
            siftDown(0);
        } else {
            a_.pop_back();
        }
        return result;
    }

    // Replace contents and heapify bottom-up in O(n). Counts no push/pop.
    void build(std::vector<T> xs) {
        a_ = std::move(xs);
        for (std::size_t i = a_.size() / 2; i-- > 0;) siftDown(i);
    }

    // H1: no child has strictly higher priority than its parent.
    bool checkHeapOrder() const {
        for (std::size_t i = 1; i < a_.size(); ++i)
            if (higher_(a_[i], a_[(i - 1) / 2])) return false;
        return true;
    }

private:
    void count() { if (ops_) ++*ops_; }

    void siftUp(std::size_t i) {
        T x = std::move(a_[i]);
        while (i > 0) {
            std::size_t p = (i - 1) / 2;
            if (!higher_(x, a_[p])) break;
            a_[i] = std::move(a_[p]);
            i = p;
        }
        a_[i] = std::move(x);
    }

    void siftDown(std::size_t i) {
        const std::size_t n = a_.size();
        T x = std::move(a_[i]);
        for (;;) {
            std::size_t c = 2 * i + 1;
            if (c >= n) break;
            if (c + 1 < n && higher_(a_[c + 1], a_[c])) ++c;
            if (!higher_(a_[c], x)) break;
            a_[i] = std::move(a_[c]);
            i = c;
        }
        a_[i] = std::move(x);
    }

    std::vector<T> a_;
    Higher higher_;
    std::uint64_t* ops_;
};

}  // namespace bo
#endif
