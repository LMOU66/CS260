// Kruskal with sorting and union-find: report Algorithm 2, adapted from the book's KruskalMST
// (Algorithm 4.8, Appendix A.2).
//   MinPQ<Edge> -> one algorithm-owned copy sorted with std::sort
//   UF          -> UnionFind (union by size + path compression), FIND once per endpoint
// Split into kruskal_sort() and kruskal_scan() so profiling runs can time the two phases
// separately; kruskal() is the full algorithm used for core/total timing.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "counters.hpp"
#include "graph.hpp"
#include "union_find.hpp"

// Main tie rule: (weight, min(u,v), max(u,v)).
inline bool kruskal_less(const Edge& a, const Edge& b) {
    if (a.w != b.w) return a.w < b.w;
    int a1 = std::min(a.u, a.v), b1 = std::min(b.u, b.v);
    if (a1 != b1) return a1 < b1;
    return std::max(a.u, a.v) < std::max(b.u, b.v);
}

// Experiment 4 only: same record layout for both tie policies, comparator (weight, priority).
inline bool kruskal_less(const PEdge& a, const PEdge& b) {
    return a.w != b.w ? a.w < b.w : a.prio < b.prio;
}

template <class Rec>
std::vector<Rec> kruskal_sort(const std::vector<Rec>& edges) {
    std::vector<Rec> L(edges);  // algorithm-owned sortable copy, charged once
    std::sort(L.begin(), L.end(), [](const Rec& a, const Rec& b) {
        COUNT(sort_cmp++);
        return kruskal_less(a, b);
    });
    return L;
}

template <class Rec>
MstResult kruskal_scan(const std::vector<Rec>& sorted, int n) {
    MstResult r;
    r.tree.reserve(n - 1);
    if (n == 1) { r.ok = true; return r; }
    UnionFind uf(n);
    r.work_bytes = uf.bytes();
    for (const Rec& e : sorted) {
        COUNT(edge_checks++);
        int a = uf.find(e.u), b = uf.find(e.v);
        if (a != b) {
            r.tree.push_back({e.u, e.v, e.w});
            uf.link_roots(a, b);
            COUNT(links++);
            if (static_cast<int>(r.tree.size()) == n - 1) { r.ok = true; return r; }
        } else {
            COUNT(rejected++);
        }
    }
    r.tree.clear();  // edges exhausted: NO_SPANNING_TREE
    return r;
}

template <class Rec>
MstResult kruskal(const std::vector<Rec>& edges, int n) {
    if (n == 1) { MstResult r; r.ok = true; return r; }
    std::vector<Rec> L = kruskal_sort(edges);
    MstResult r = kruskal_scan(L, n);
    r.work_bytes += bytes(L);
    return r;
}
