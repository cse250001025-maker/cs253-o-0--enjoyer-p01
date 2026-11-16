#ifndef BO_MIN_HEAP_HPP
#define BO_MIN_HEAP_HPP

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

#include "../../include/types.hpp"

namespace bo {

// Production heap: no dependency on the benchmark's global counters.
// Before(a, b) is true when a must be popped before b.
template<class T, class Before>
class MinHeap {
    std::vector<T> data;
    Before before;
    Counters &count;

public:
    MinHeap(Before before, Counters &count): before(before), count(count){}
    bool empty() const { return data.empty(); }

    void push(const T &x){
        data.push_back(x);
        count.heap_ops++;
        std::size_t i = data.size()-1;
        while(i>0){
            std::size_t p = (i-1)/2;
            if(!before(data[i], data[p])) break;
            std::swap(data[i], data[p]);
            i = p;
        }
    }

    T pop(){
        if(data.empty()) throw std::logic_error("pop from empty heap");
        T result = data.front();
        count.heap_ops++;
        if(data.size()==1){
            data.pop_back();
            return result;
        }
        data.front() = data.back();
        data.pop_back();
        std::size_t i = 0;
        while(2*i+1<data.size()){
            std::size_t child = 2*i+1;
            if(child+1<data.size() && before(data[child+1], data[child])) child++;
            if(!before(data[child], data[i])) break;
            std::swap(data[i], data[child]);
            i = child;
        }
        return result;
    }
};

} // namespace bo
#endif
