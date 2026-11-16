#include "graph.hpp"
#include <cassert>
int main()
{
    bo::DiGraph g;
    assert(g.addVertex(-1) == -1);
    assert(g.addVertex(3) == 0);
    assert(g.addVertex(2) == 1);
    assert(g.addEdge(0, 1) == bo::status::Ok);
    assert(g.addEdge(0, 1) == bo::status::Duplicate);
    assert(g.checkInvariants(nullptr));
    assert(g.removeEdge(0, 1) == bo::status::Ok);
    assert(g.noEdges() == 0 && g.checkInvariants(nullptr));
}
