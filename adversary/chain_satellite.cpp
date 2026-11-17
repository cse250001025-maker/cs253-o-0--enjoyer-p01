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

void print_operations(const InsertionSequence &seq)
{
    // Task IDs are assigned in creation order, starting at zero.
    // Give every task duration 1.
    for (int v = 0; v < seq.V; ++v)
    {
        cout << "T 1\n";
    }

    // Build the chain before inserting satellite dependencies.
    for (const auto &e : seq.initial_edges)
    {
        cout << "E " << e.u << ' ' << e.v << '\n';
    }

    for (const auto &e : seq.insertions)
    {
        cout << "E " << e.u << ' ' << e.v << '\n';
    }

    cout << "Q LEN\n";
    cout << "Q CHECK\n";
}

int main(int argc, char *argv[])
{
    auto parse_int = [](string_view text, int &value)
    {
        const char *end = text.data() + text.size();
        auto result = from_chars(text.data(), end, value);
        return result.ec == errc{} && result.ptr == end;
    };

    int k = 0;
    int s = 0;

    if (argc != 3 ||
        !parse_int(argv[1], k) ||
        !parse_int(argv[2], s) ||
        k < 1 || s < 0 ||
        s > numeric_limits<int>::max() - k)
    {
        cerr << "Usage: " << argv[0] << " <chain_size> <satellite_count>\n"
             << "Require k >= 1, s >= 0, and k + s within the int range.\n";
        return 1;
    }

    InsertionSequence seq = generate_chain_satellites(k, s);

    print_operations(seq);

    return 0;
}
