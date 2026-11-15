#include <bits/stdc++.h>
using namespace std;

struct Edge
{
    int u, v;
};

// ============================================================
// Chain + Satellites S(k,s)
// V = k+s
//
// Initial chain:
// a0 -> a1 -> ... -> a(k-1)
//
// Then insert:
// z1 -> a0
// z2 -> a0
// ...
// zs -> a0
// ============================================================

struct InsertionSequence
{
    int V;
    vector<Edge> initial_edges;
    vector<Edge> insertions;
};

InsertionSequence generate_chain_satellites(int k, int s)
{
    InsertionSequence seq;

    seq.V = k + s;

    // Chain vertices: 0 ... k-1
    // Satellite vertices: k ... k+s-1

    // Initial chain edges
    for (int i = 0; i + 1 < k; i++)
    {
        seq.initial_edges.push_back({i, i + 1});
    }

    // Satellite insertions
    for (int i = 0; i < s; i++)
    {
        int satellite = k + i;
        seq.insertions.push_back({satellite, 0});
    }

    return seq;
}

void print_insertions(const InsertionSequence &seq)
{
    cout << "Vertices: " << seq.V << "\n";

    cout << "\nInitial chain edges:\n";
    for (auto e : seq.initial_edges)
    {
        cout << e.u << " -> " << e.v << "\n";
    }

    cout << "\nSatellite insertions:\n";
    for (auto e : seq.insertions)
    {
        cout << e.u << " -> " << e.v << "\n";
    }
}

int main()
{
    int chain_size = 4;
    int satellite_count = 4;

    InsertionSequence seq =
        generate_chain_satellites(chain_size, satellite_count);

    cout << "===== CHAIN + SATELLITES =====\n";
    print_insertions(seq);

    cout << "\nNumber of satellite insertions = "
         << seq.insertions.size() << "\n";

    cout << "Expected reorder cost per insertion = "
         << chain_size + 1 << "\n";

    return 0;
}