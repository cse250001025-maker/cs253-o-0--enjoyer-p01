#include "protocol.hpp"
#include <iostream>
#include <string>
namespace
{
    int usage()
    {
        std::cerr << "usage: run_ops --structure A|B|oracle [--check] [--counters]\n";
        return 2;
    }
}
int main(int argc, char **argv)
{
    std::string which;
    bool check = false, show = false;
    for (int i = 1; i < argc; ++i)
    {
        std::string flag(argv[i]);
        if (flag == "--structure" && which.empty() && i + 1 < argc)
            which = argv[++i];
        else if (flag == "--check" && !check)
            check = true;
        else if (flag == "--counters" && !show)
            show = true;
        else
            return usage();
    }
    std::unique_ptr<bo::BuildGraph> g;
    if (which == "A")
        g = bo::make_structA();
#ifdef HAVE_STRUCT_B
    else if (which == "B")
        g = bo::make_structB();
#endif
#ifdef HAVE_ORACLE
    else if (which == "oracle")
        g = bo::make_oracle();
#endif
    if (!g)
    {
        std::cerr << "unknown structure or backend not linked\n";
        return usage();
    }
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    for (std::string line; std::getline(std::cin, line);)
    {
        auto c = bo::app::parseLine(line);
        auto result = bo::app::execute(*g, c);
        if (!result.empty())
            std::cout << result << '\n' << std::flush;
        if (result.rfind("CHECK FAIL", 0) == 0)
            return 3;
        if (check && bo::app::isUpdate(c.kind))
        {
            std::string why;
            if (!g->checkInvariants(&why))
            {
                std::cerr << "invariant failure: " << why << '\n';
                return 3;
            }
        }
    }
    if (std::cin.bad())
        return 2;
    if (show)
    {
        const auto &c = g->counters();
        std::cerr << "COUNTERS v_visited=" << c.v_visited << " edge_scan=" << c.edge_scan
                  << " v_reordered=" << c.v_reordered << " cp_v_updated=" << c.cp_v_updated << " heap_ops=" << c.heap_ops << '\n';
    }
    std::cout.flush();
    return std::cout ? 0 : 2;
}
