// Emit one of the three required adversaries as numeric app commands.
#include "workloads.hpp"
#include <charconv>
#include <string_view>

int number(const char* text) {
    int value = 0;
    const std::string_view s(text);
    auto result = std::from_chars(s.data(), s.data()+s.size(), value);
    if (result.ec != std::errc{} || result.ptr != s.data()+s.size())
        throw std::invalid_argument("expected an integer");
    return value;
}
int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::invalid_argument(
            "usage: adversary chain_reorder|diamond|long_chain_cycle k");
        adversary::print_operations(adversary::generate(argv[1], number(argv[2])), std::cout);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
