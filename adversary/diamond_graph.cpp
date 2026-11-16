#include <bits/stdc++.h>
using namespace std;

struct Edge
{
    int u, v;
};

struct Graph
{
    int V;
    vector<Edge> edges;
};

// ============================================================
// Diamond Chain D_k
// V = 3k + 1, E = 4k
// Exactly 2^k topological orders
// ============================================================

Graph generate_diamond_chain(int k)
{
    Graph g;
    g.V = 3 * k + 1;

    // s_i = i
    // a_i = k + 1 + i
    // b_i = 2 * k + 1 + i

    auto s = [](int i)
    {
        return i;
    };

    auto a = [k](int i)
    {
        return k + 1 + i;
    };

    auto b = [k](int i)
    {
        return 2 * k + 1 + i;
    };

    for (int i = 0; i < k; i++)
    {
        g.edges.push_back({s(i), a(i)});
        g.edges.push_back({s(i), b(i)});
        g.edges.push_back({a(i), s(i + 1)});
        g.edges.push_back({b(i), s(i + 1)});
    }

    return g;
}

// ============================================================
// Verify number of topological orders
// Brute force for small graphs
// ============================================================

long long count_topological_orders(const Graph &g)
{
    int n = g.V;

    vector<vector<int>> adj(n);
    vector<int> indegree(n, 0);

    for (auto e : g.edges)
    {
        adj[e.u].push_back(e.v);
        indegree[e.v]++;
    }

    long long count = 0;

    function<void(int)> dfs = [&](int mask)
    {
        if (mask == (1 << n) - 1)
        {
            count++;
            return;
        }

        for (int u = 0; u < n; u++)
        {
            if (mask & (1 << u))
                continue;

            if (indegree[u] != 0)
                continue;

            // Select u
            for (int v : adj[u])
                indegree[v]--;

            dfs(mask | (1 << u));

            // Backtrack
            for (int v : adj[u])
                indegree[v]++;
        }
    };

    dfs(0);
    return count;
}

void print_graph(const Graph &g)
{
    cout << "Vertices: " << g.V << "\n";
    cout << "Edges: " << g.edges.size() << "\n";

    const int k = (g.V - 1) / 3;
    const size_t width = to_string(g.V - 1).size();
    auto label = [width](int id)
    {
        string text = to_string(id);
        size_t padding = width - text.size();
        return string(padding / 2, ' ') + text + string(padding - padding / 2, ' ');
    };

    cout << "\nDependencies flow from top to bottom.\n\n";
    cout << string(width + 1, ' ') << label(0) << '\n';
    for (int i = 0; i < k; ++i)
    {
        cout << string(width, ' ') << '/' << string(width, ' ') << '\\' << '\n';
        cout << label(k + 1 + i) << string(width + 2, ' ')
             << label(2 * k + 1 + i) << '\n';
        cout << string(width, ' ') << '\\' << string(width, ' ') << '/' << '\n';
        cout << string(width + 1, ' ') << label(i + 1) << '\n';
    }
}

int main(int argc, char *argv[])
{
    constexpr int max_k = (numeric_limits<int>::max() - 1) / 3;

    int k = 0;
    if (argc != 2)
    {
        cerr << "Usage: " << argv[0] << " <number_of_diamonds>\n";
        return 1;
    }

    string_view arg = argv[1];
    const char *end = arg.data() + arg.size();
    auto result = from_chars(arg.data(), end, k);

    if (result.ec != errc{} || result.ptr != end || k < 0 || k > max_k)
    {
        cerr << "Enter an integer between 0 and " << max_k << ".\n";
        return 1;
    }

    Graph diamond = generate_diamond_chain(k);

    cout << "===== DIAMOND CHAIN =====\n";
    print_graph(diamond);

    // Keep 1 << V representable in the brute-force verifier.
    if (diamond.V < numeric_limits<int>::digits && k <= 9)
    {
        long long orders = count_topological_orders(diamond);
        long long expected = 1LL << k;

        cout << "\nTopological orders = " << orders << '\n';
        cout << "Expected = " << expected << '\n';

        if (orders != expected)
        {
            cerr << "Topological order count does not match the formula.\n";
            return 1;
        }
    }
    else if (k < numeric_limits<unsigned long long>::digits)
    {
        cout << "\nTopological orders (formula) = " << (1ULL << k) << '\n';
    }
    else
    {
        cout << "\nTopological orders (formula) = 2^" << k << '\n';
    }

    return 0;
}
