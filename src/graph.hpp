// Shared graph representation (report Section 6, Appendix A.3-A.4).
//   Java Edge             -> struct Edge     {u, v, w}
//   Java Bag<Edge>[] adj  -> std::vector<std::vector<AdjEdge>>
//   Java Queue<Edge> mst  -> std::vector<Edge>
#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

using Weight = std::int32_t;  // fixed-size integer edge weight
using Total = std::int64_t;   // 64-bit totals
constexpr Weight INF = std::numeric_limits<Weight>::max();  // outside the valid weight range
constexpr int NIL = -1;

struct Edge { int u, v; Weight w; };
struct AdjEdge { int to; Weight w; };
struct PEdge { int u, v; Weight w; std::uint32_t prio; };  // Experiment 4: edge + tie priority
using Adjacency = std::vector<std::vector<AdjEdge>>;

struct Graph {
    int n = 0;
    std::vector<Edge> edges;
};

// Algorithm output. ok == false means NO_SPANNING_TREE (a partial forest is never returned).
struct MstResult {
    bool ok = false;
    std::vector<Edge> tree;
    std::size_t work_bytes = 0;  // reserved workspace storage (Section 7.7)
};

// Book's EdgeWeightedGraph.addEdge(): every undirected edge gives two adjacency entries.
// Entries follow edge-list order (the book's Bag reverses it; we keep a fixed, documented order).
// Generators store edges sorted by (u, v) with u < v, so lists come out in increasing neighbor ID.
inline Adjacency build_adjacency(const Graph& g) {
    std::vector<int> degree(g.n, 0);
    for (const Edge& e : g.edges) { ++degree[e.u]; ++degree[e.v]; }
    Adjacency adj(g.n);
    for (int v = 0; v < g.n; ++v) adj[v].reserve(degree[v]);
    for (const Edge& e : g.edges) {
        adj[e.u].push_back({e.v, e.w});
        adj[e.v].push_back({e.u, e.w});
    }
    return adj;
}

inline Total total_weight(const std::vector<Edge>& tree) {
    Total t = 0;
    for (const Edge& e : tree) t += e.w;
    return t;
}

// Reserved element storage: capacity * element size (Section 7.7).
template <class T>
std::size_t bytes(const std::vector<T>& v) { return v.capacity() * sizeof(T); }

inline std::size_t bytes(const Adjacency& adj) {  // nested vectors: outer objects + inner storage
    std::size_t b = adj.capacity() * sizeof(std::vector<AdjEdge>);
    for (const auto& list : adj) b += bytes(list);
    return b;
}
