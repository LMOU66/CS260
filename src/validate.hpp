// Correctness checks used before benchmarking (report Section 8). These do not reuse the
// union-find or heap under test.
#pragma once
#include <cstdint>
#include <numeric>
#include <optional>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "graph.hpp"

inline std::uint64_t edge_key(int u, int v, int n) {
    if (u > v) std::swap(u, v);
    return static_cast<std::uint64_t>(u) * n + v;
}

// Input contract (Section 2.2): endpoints in range, no self-loops, no parallel edges, finite weights.
inline bool is_simple_graph(const Graph& g) {
    std::unordered_set<std::uint64_t> seen;
    for (const Edge& e : g.edges) {
        if (e.u < 0 || e.v < 0 || e.u >= g.n || e.v >= g.n || e.u == e.v || e.w == INF) return false;
        if (!seen.insert(edge_key(e.u, e.v, g.n)).second) return false;
    }
    return true;
}

inline bool reaches_all(int n, const std::vector<Edge>& edges) {  // BFS from vertex 0
    std::vector<std::vector<int>> nb(n);
    for (const Edge& e : edges) { nb[e.u].push_back(e.v); nb[e.v].push_back(e.u); }
    std::vector<char> seen(n, 0);
    std::queue<int> q;
    q.push(0);
    seen[0] = 1;
    int reached = 1;
    while (!q.empty()) {
        int u = q.front(); q.pop();
        for (int v : nb[u]) if (!seen[v]) { seen[v] = 1; ++reached; q.push(v); }
    }
    return reached == n;
}

inline bool is_connected(const Graph& g) { return reaches_all(g.n, g.edges); }

// Section 8.1: exactly n-1 edges drawn from the input with their correct weights, reaching every
// vertex. n-1 edges that connect n vertices are necessarily acyclic. (Not a minimality check.)
inline bool is_spanning_tree(const Graph& g, const std::vector<Edge>& tree) {
    if (static_cast<int>(tree.size()) != g.n - 1) return false;
    std::unordered_map<std::uint64_t, Weight> weight_of;
    for (const Edge& e : g.edges) weight_of[edge_key(e.u, e.v, g.n)] = e.w;
    for (const Edge& e : tree) {
        if (e.u < 0 || e.v < 0 || e.u >= g.n || e.v >= g.n) return false;
        auto it = weight_of.find(edge_key(e.u, e.v, g.n));
        if (it == weight_of.end() || it->second != e.w) return false;
    }
    return reaches_all(g.n, tree);
}

// Section 8.1 oracle for small graphs: enumerate every (n-1)-edge subset (Gosper's hack), keep the
// acyclic ones (= spanning trees), return the minimum total. nullopt if no spanning tree exists.
inline std::optional<Total> brute_force_mst(const Graph& g) {
    const int n = g.n, m = static_cast<int>(g.edges.size()), k = n - 1;
    if (k == 0) return Total{0};
    if (m > 40) throw std::invalid_argument("brute_force_mst is for small graphs only");
    if (k > m) return std::nullopt;
    std::optional<Total> best;
    for (std::uint64_t s = (1ULL << k) - 1; s < (1ULL << m);) {
        std::vector<int> label(n);
        std::iota(label.begin(), label.end(), 0);
        bool acyclic = true;
        Total t = 0;
        for (int i = 0; i < m && acyclic; ++i) {
            if (!(s >> i & 1)) continue;
            int a = label[g.edges[i].u], b = label[g.edges[i].v];
            if (a == b) { acyclic = false; break; }
            for (int& x : label) if (x == b) x = a;  // naive relabeling, independent of UnionFind
            t += g.edges[i].w;
        }
        if (acyclic && (!best || t < *best)) best = t;
        std::uint64_t c = s & (~s + 1), r = s + c;
        s = (((r ^ s) >> 2) / c) | r;
    }
    return best;
}
