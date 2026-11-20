// Emit the exact C3 workload in the application's numeric protocol.
#include "workloads.hpp"
#include <charconv>
#include <iostream>
#include <limits>

unsigned number(const char* text) {
    unsigned value = 0;
    const std::string s(text);
    auto r = std::from_chars(s.data(), s.data()+s.size(), value);
    if (r.ec != std::errc{} || r.ptr != s.data()+s.size())
        throw std::invalid_argument("expected an unsigned integer");
    return value;
}
int main(int argc, char** argv) {
    try {
        if (argc != 4) throw std::invalid_argument(
            "usage: adversary chain_reorder|chain_propagate|diamond_toggle k seed");
        auto k = number(argv[2]);
        if (k < 1 || k > 100000) throw std::invalid_argument("k must be in [1,100000]");
        auto w = adversary::generate(argv[1], static_cast<int>(k), number(argv[3]));
        for (int v = 0; v < w.initial.noVertices(); ++v)
            std::cout << "T " << w.initial.getWeight(v) << '\n';
        for (int u = 0; u < w.initial.noVertices(); ++u)
            for (int v : w.initial.outNeighbours(u)) std::cout << "E " << u << ' ' << v << '\n';
        for (auto op : w.updates) {
            if (op.kind == 'E') std::cout << "E " << op.u << ' ' << op.v << '\n';
            else std::cout << "W " << op.u << ' ' << op.weight << '\n';
        }
        std::cout << "Q LEN\nQ CHECK\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 2; }
}
