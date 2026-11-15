// bench/timer.hpp -- monotonic timer, optimiser barrier and summary statistics.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace bench {

// Compiler barrier: forces `x` to be treated as used (and memory as modified) so the work that
// produced it cannot be optimised away inside a timed region. Generates no instructions on
// GCC/Clang; on other compilers it falls back to a volatile read of the object's first byte.
template <class T>
inline void do_not_optimize(const T& x) {
#if defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "g"(&x) : "memory");
#else
    volatile const unsigned char sink = *reinterpret_cast<const unsigned char*>(&x);
    (void)sink;
#endif
}

class Timer {
public:
    void start() { t0_ = Clock::now(); }
    // Nanoseconds since start().
    int64_t stop_ns() const {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t0_).count();
    }

private:
    using Clock = std::chrono::steady_clock;  // monotonic: never jumps backwards
    Clock::time_point t0_;
};

// Median cost in nanoseconds of an empty start()/stop_ns() pair. Every timed region includes
// roughly this much; it is reported (never silently subtracted) so that readers can judge how
// much it matters for very short operations. Returns 0 if reps == 0.
inline int64_t timer_overhead_ns(size_t reps = 10001) {
    std::vector<double> xs;
    xs.reserve(reps);
    Timer t;
    for (size_t i = 0; i < reps; ++i) {
        t.start();
        xs.push_back(static_cast<double>(t.stop_ns()));
    }
    if (xs.empty()) return 0;
    std::sort(xs.begin(), xs.end());
    return static_cast<int64_t>(xs[xs.size() / 2]);
}

struct Summary {
    double mean = 0, stddev = 0, min = 0, max = 0, median = 0;
    size_t n = 0;
};

// Summary statistics of a sample (taken by value: the caller's order is not changed).
//   mean   = sum / n
//   median = middle element, or the average of the two middle elements when n is even
//   stddev = SAMPLE standard deviation, sqrt(sum (x - mean)^2 / (n - 1)); 0 for fewer than
//            2 samples. Computed in two passes (mean first) for numerical stability.
// An empty sample yields an all-zero Summary with n == 0.
inline Summary summarize(std::vector<double> xs) {
    Summary s;
    s.n = xs.size();
    if (xs.empty()) return s;
    std::sort(xs.begin(), xs.end());
    double sum = 0;
    for (double x : xs) sum += x;
    s.mean = sum / static_cast<double>(xs.size());
    s.min = xs.front();
    s.max = xs.back();
    s.median = xs.size() % 2 ? xs[xs.size() / 2] : 0.5 * (xs[xs.size() / 2 - 1] + xs[xs.size() / 2]);
    if (xs.size() > 1) {
        double sq = 0;
        for (double x : xs) sq += (x - s.mean) * (x - s.mean);
        s.stddev = std::sqrt(sq / static_cast<double>(xs.size() - 1));
    }
    return s;
}

}  // namespace bench
