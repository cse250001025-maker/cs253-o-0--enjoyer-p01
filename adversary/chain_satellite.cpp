// Chain-and-satellite insertion sequence for D5. AI assistance: TOOLS.md.
#include "workloads.hpp"
#include <charconv>
#include <string_view>

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::invalid_argument(
            "usage: chain_satellite chain_size satellite_count");
        auto parse = [](std::string_view text) {
            int value = 0;
            auto result = std::from_chars(text.data(), text.data()+text.size(), value);
            if (result.ec != std::errc{} || result.ptr != text.data()+text.size())
                throw std::invalid_argument("expected an integer");
            return value;
        };
        auto workload = adversary::chain_satellites(parse(argv[1]), parse(argv[2]));
        adversary::print_operations(workload, std::cout);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
