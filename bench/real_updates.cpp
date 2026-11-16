// Production BuildGraph update benchmark. Counters are enabled; queries are outside timing.
#include "buildGraph.hpp"
#include <charconv>
#include <chrono>
#include <iostream>
#include <random>
#include <stdexcept>
struct Op
{
    int kind, u, v, w;
};
int number(const char *s)
{
    int x = 0;
    const char *e = s;
    while (*e)
        ++e;
    auto r = std::from_chars(s, e, x);
    if (r.ec != std::errc() || r.ptr != e || x <= 0)
        throw std::invalid_argument("positive integer required");
    return x;
}
int main(int argc, char **argv)
{
    try
    {
        if (argc != 1 && argc != 5)
            throw std::invalid_argument("usage: real_updates [vertices updates repetitions seed]");
        int n = argc == 5 ? number(argv[1]) : 128, ops = argc == 5 ? number(argv[2]) : 500, reps = argc == 5 ? number(argv[3]) : 5, seed = argc == 5 ? number(argv[4]) : 253;
        if (n > 10000 || ops > 1000000 || reps > 100)
            throw std::invalid_argument("size limit exceeded");
        std::mt19937 rng(seed);
        std::vector<Op> stream;
        for (int i = 0; i < ops; ++i)
            stream.push_back({int(rng() % 3), int(rng() % n), int(rng() % n), int(rng() % 31)});
        std::cout << "backend,scope,counters_on,n,updates,repetition,seed,total_ns\n";
        for (int rep = 0; rep < reps; ++rep)
        {
            auto a = bo::make_structA(), b = bo::make_structB();
            for (int v = 0; v < n; ++v)
            {
                a->addTask(v % 11);
                b->addTask(v % 11);
            }
            a->reset();
            b->reset();
            long long ta = 0, tb = 0;
            auto apply = [](bo::BuildGraph &g, const Op &op)
            { return op.kind == 0 ? g.addEdge(op.u, op.v) : op.kind == 1 ? g.removeEdge(op.u, op.v)
                                                                         : g.setDuration(op.u, op.w); };
            for (auto op : stream)
            {
                bo::status sa, sb;
                auto timed = [&](bo::BuildGraph &g, bo::status &status)
                {auto start=std::chrono::steady_clock::now();status=apply(g,op);return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count(); };
                if (rep % 2 == 0)
                {
                    ta += timed(*a, sa);
                    tb += timed(*b, sb);
                }
                else
                {
                    tb += timed(*b, sb);
                    ta += timed(*a, sa);
                }
                if (sa != sb || a->noEdges() != b->noEdges() || a->criticalLen() != b->criticalLen())
                    throw std::runtime_error("backend mismatch");
                for (int v = 0; v < n; ++v)
                    if (a->earliestFinish(v) != b->earliestFinish(v))
                        throw std::runtime_error("EF mismatch");
            }
            std::string why;
            if (!a->checkInvariants(&why) || !b->checkInvariants(&why))
                throw std::runtime_error(why);
            std::cout << "real_A,full_updates,1," << n << ',' << ops << ',' << rep << ',' << seed << ',' << ta << '\n';
            std::cout << "real_B,full_updates,1," << n << ',' << ops << ',' << rep << ',' << seed << ',' << tb << '\n';
        }
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
