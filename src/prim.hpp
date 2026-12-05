// Eager Prim with an indexed binary min-heap: report Algorithm 1, adapted from the book's
// PrimMST (Algorithm 4.7, Appendix A.1).
//   distTo[] -> key[], edgeTo[] -> parent[] (+ key), marked[] -> heap position sentinel.
// Differences from the book: explicit start s; all vertices are preloaded and the heap is built
// bottom-up; an extracted infinite key returns NO_SPANNING_TREE instead of a partial tree.
#pragma once
#include <vector>

#include "counters.hpp"
#include "graph.hpp"
#include "index_min_heap.hpp"

inline MstResult prim(const Adjacency& adj, int s = 0) {
    const int n = static_cast<int>(adj.size());
    MstResult r;
    r.tree.reserve(n - 1);

    std::vector<Weight> key(n, INF);
    std::vector<int> parent(n, NIL);
    key[s] = 0;               // initialization device, not the weight of a selected edge
    IndexMinHeap q(key);      // BUILD_MIN_HEAP(all vertices, key)
    r.work_bytes = bytes(key) + bytes(parent) + q.bytes();

    while (!q.empty()) {
        int u = q.extract_min();
        COUNT(extractions++);
        if (key[u] == INF) { r.tree.clear(); return r; }  // NO_SPANNING_TREE
        if (parent[u] != NIL) r.tree.push_back({parent[u], u, key[u]});
        for (const AdjEdge& e : adj[u]) {
            COUNT(adj_inspections++);
            if (q.contains(e.to) && e.w < key[e.to]) {  // strict: keep first equal-cost candidate
                parent[e.to] = u;
                q.decrease_key(e.to, e.w);
                COUNT(key_decreases++);
            }
        }
    }
    r.ok = true;
    return r;
}
