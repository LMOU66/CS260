// Graph generators for the experimental design (report Sections 7.1-7.3, 7.8-7.9, Appendix B).
// All generators return edges in canonical order: u < v, sorted by (u, v). build_adjacency() then
// yields adjacency lists in increasing neighbor-ID order.
#pragma once
#include <algorithm>
#include <cstdint>
#include <numeric>
#include <random>
#include <stdexcept>
#include <unordered_set>
#include <vector>

#include "graph.hpp"

// std::mt19937_64 is fully specified by the C++ standard; std::uniform_int_distribution and
// std::shuffle are not. Using our own helpers makes a seed reproduce the same graph on any compiler.
class Rng {
public:
    explicit Rng(std::uint64_t seed) : eng_(seed) {}

    std::int64_t uniform(std::int64_t lo, std::int64_t hi) {  // inclusive range, unbiased
        const std::uint64_t range = static_cast<std::uint64_t>(hi - lo) + 1;
        const std::uint64_t limit = UINT64_MAX - UINT64_MAX % range;
        std::uint64_t x;
        do x = eng_(); while (x >= limit);
        return lo + static_cast<std::int64_t>(x % range);
    }

    template <class T>
    void shuffle(std::vector<T>& a) {  // Fisher-Yates
        for (std::size_t i = a.size(); i > 1; --i)
            std::swap(a[i - 1], a[uniform(0, static_cast<std::int64_t>(i) - 1)]);
    }

private:
    std::mt19937_64 eng_;
};

// ---------------------------------------------------------------- weights (Section 7.3)
struct WeightSpec { const char* name; Weight lo, hi; };
constexpr WeightSpec UNIFORM{"uniform", 1, 1000000};  // primary distribution
constexpr WeightSpec SMALL{"small", 1, 10};           // sensitivity: many ties
constexpr WeightSpec EQUAL{"equal", 1, 1};            // sensitivity: every spanning tree optimal

inline void assign_weights(Graph& g, WeightSpec ws, Rng& rng) {
    for (Edge& e : g.edges) e.w = static_cast<Weight>(rng.uniform(ws.lo, ws.hi));
}

// ---------------------------------------------------------------- helpers
inline std::int64_t max_edges(int n) { return static_cast<std::int64_t>(n) * (n - 1) / 2; }
inline std::int64_t dense_edge_count(int n, int percent) { return percent * max_edges(n) / 100; }

inline void sort_canonical(Graph& g) {
    for (Edge& e : g.edges) if (e.u > e.v) std::swap(e.u, e.v);
    std::sort(g.edges.begin(), g.edges.end(),
              [](const Edge& a, const Edge& b) { return a.u != b.u ? a.u < b.u : a.v < b.v; });
}

// Same storage permutation for both members of a pair (Experiments 1-2).
template <class T>
std::vector<T> permuted(std::vector<T> edges, std::uint64_t seed) {
    Rng rng(seed);
    rng.shuffle(edges);
    return edges;
}

// ---------------------------------------------------------------- random families (Section 7.2)
// A random spanning tree (random recursive tree over a shuffled vertex order: vertex p[i] attaches
// to a uniformly chosen earlier p[j]), then distinct extra edges absent from it, drawn uniformly
// by rejection until m edges exist. Connected, simple; NOT uniform over all connected graphs.
// Weights are all 0 here; assign them afterwards with assign_weights().
inline Graph random_connected(int n, std::int64_t m, Rng& rng) {
    if (n < 1 || m < n - 1 || m > max_edges(n)) throw std::invalid_argument("infeasible (n, m)");
    Graph g{n, {}};
    g.edges.reserve(m);
    std::unordered_set<std::uint64_t> used;
    used.reserve(2 * m);
    auto add = [&](int a, int b) {
        if (a > b) std::swap(a, b);
        if (a == b || !used.insert(static_cast<std::uint64_t>(a) * n + b).second) return;
        g.edges.push_back({a, b, 0});
    };
    std::vector<int> p(n);
    std::iota(p.begin(), p.end(), 0);
    rng.shuffle(p);
    for (int i = 1; i < n; ++i) add(p[i], p[rng.uniform(0, i - 1)]);
    while (static_cast<std::int64_t>(g.edges.size()) < m) {
        int a = static_cast<int>(rng.uniform(0, n - 1));
        int b = static_cast<int>(rng.uniform(0, n - 1));
        add(a, b);
    }
    sort_canonical(g);
    return g;
}

// ---------------------------------------------------------------- structured families (Appendix B.1)
inline Graph path_graph(int n) {
    Graph g{n, {}};
    for (int i = 0; i + 1 < n; ++i) g.edges.push_back({i, i + 1, 0});
    return g;
}

inline Graph star_graph(int n) {  // center 0
    Graph g{n, {}};
    for (int v = 1; v < n; ++v) g.edges.push_back({0, v, 0});
    return g;
}

inline Graph grid_graph(int rows, int cols) {  // vertex (i, j) has ID i*cols + j
    Graph g{rows * cols, {}};
    for (int i = 0; i < rows; ++i)
        for (int j = 0; j < cols; ++j) {
            int id = i * cols + j;
            if (j + 1 < cols) g.edges.push_back({id, id + 1, 0});
            if (i + 1 < rows) g.edges.push_back({id, id + cols, 0});
        }
    sort_canonical(g);
    return g;
}

// ---------------------------------------------------------------- controlled inputs (7.8-7.9, B.3)
// Experiment 1: complete graphs on {0..k-1} and {k..2k-1} joined by the bridge (k-1, k).
// The path inside each group gets weights 1..n-2, the other internal edges n-1..m-1,
// and the bridge 0 (cheap) or m (expensive). n = 2k, m = k(k-1) + 1.
inline Graph two_cliques(int k, bool expensive_bridge) {
    Graph g{2 * k, {}};
    Weight w = 1;
    for (int base : {0, k})
        for (int i = 0; i + 1 < k; ++i) g.edges.push_back({base + i, base + i + 1, w++});
    for (int base : {0, k})
        for (int i = 0; i < k; ++i)
            for (int j = i + 2; j < k; ++j) g.edges.push_back({base + i, base + j, w++});
    const Weight m = static_cast<Weight>(static_cast<std::int64_t>(k) * (k - 1) + 1);
    g.edges.push_back({k - 1, k, expensive_bridge ? m : 0});
    sort_canonical(g);
    return g;
}

// Experiment 2: complete graph with distinct weights 1..m given to edges (i, j), i < j, in order of
// increasing i then j ("few" decreases) or decreasing i then increasing j ("many" decreases).
inline Graph complete_graph_ordered(int n, bool many) {
    Graph g{n, {}};
    Weight w = 1;
    for (int t = 0; t < n; ++t) {
        int i = many ? n - 1 - t : t;
        for (int j = i + 1; j < n; ++j) g.edges.push_back({i, j, w++});
    }
    sort_canonical(g);
    return g;
}

// Experiment 3: star with w(0, v) = v. Edge-list order sets the order of the root's adjacency
// list: increasing weight (canonical) or decreasing weight (reversed).
inline Graph weighted_star(int n, bool decreasing) {
    Graph g = star_graph(n);
    for (Edge& e : g.edges) e.w = e.v;
    if (decreasing) std::reverse(g.edges.begin(), g.edges.end());
    return g;
}

// Experiment 4: complete graph with every weight 1. Priority = lexicographic endpoint rank
// (rng == nullptr) or a seeded random permutation of those ranks.
inline std::vector<PEdge> equal_weight_complete(int n, Rng* rng) {
    std::vector<PEdge> edges;
    edges.reserve(max_edges(n));
    std::uint32_t rank = 0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) edges.push_back({i, j, 1, rank++});
    if (rng) {
        std::vector<std::uint32_t> prio(edges.size());
        std::iota(prio.begin(), prio.end(), 0u);
        rng->shuffle(prio);
        for (std::size_t i = 0; i < edges.size(); ++i) edges[i].prio = prio[i];
    }
    return edges;
}
