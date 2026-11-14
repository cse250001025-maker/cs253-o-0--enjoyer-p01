#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

// ./bin/run_ops --structure A|B|oracle [--check] [--counters] < ops.txt > out.txt
// app/main.cpp : ./bin/run_ops, the evaluation binary

// --check     run check_invariants after every update; exit 3 on a violation
// --counters  print the final operation counters to stderr

#include "build_graph.hpp"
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
        else if (!std::strcmp(argv[i], "--counters")) show_counters = 1;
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

}