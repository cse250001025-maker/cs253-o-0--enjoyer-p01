#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

// ./bin/run_ops --structure A|B|oracle [--check] [--counters] < ops.txt > out.txt
// app/main.cpp : ./bin/run_ops, the evaluation binary

// --check     run checkInvariants after every update; exit 3 on a violation
// --counters  print the final operation counters to stderr

#include "buildGraph.hpp"
#include "protocol.hpp"

void usage()
{
    std::printf("usage: run_ops --structure A|B|oracle [--check] [--counters] < ops.txt > out.txt\n");
}

int main(int argc, char** argv)
{
    std::string which;
    bool check = 0, show_cnt = 0;
    // Scan the flags
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--structure") && i + 1 < argc) which = argv[++i];
        else if (!std::strcmp(argv[i], "--check")) check = 1;
        else if (!std::strcmp(argv[i], "--counters")) show_cnt = 1;
        else { 
            usage(); 
            return 2;
        }
    }

    std::unique_ptr<bo::BuildGraph> g;

    if (which == "A") g = bo::make_structA();
    #ifdef HAVE_ORACLE
        else if (which == "oracle") g = bo::make_oracle();
    #endif
        else if (which == "B") g = bo::make_structB();
    if (!g) {
        usage();
        return 3;
    }

    std::ios::sync_with_stdio(false);
    std::string line;
    while (std::getline(std::cin, line)) {
        auto command = bo::app::parseLine(line);
        auto result = bo::app::execute(*g, command);
        if (!result.empty()) std::cout << result << '\n';
        if (check && bo::app::isUpdate(command.kind)) {
            std::string why;
            if (!g->checkInvariants(&why)) {
                std::cerr << "CHECK FAIL " << why << '\n';
                return 3;
            }
        }
    }
    if (show_cnt) {
        const auto& c = g->counters();
        std::cerr << "v_visited=" << c.v_visited << " edge_scan=" << c.edge_scan
                  << " v_reordered=" << c.v_reordered
                  << " cp_v_updated=" << c.cp_v_updated
                  << " heap_ops=" << c.heap_ops << '\n';
    }
    return std::cin.bad() ? 1 : 0;
}
