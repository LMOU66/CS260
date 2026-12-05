// Correctness tests (report Section 8) and checks of the derived predictions in Sections 7.8-7.9.
// Built with counters enabled. Run: ./tests   (exit code 0 = all passed)
#define MST_COUNT
#include <algorithm>
#include <cstdio>
#include <numeric>
#include <set>
#include <utility>
#include <vector>

#include "generators.hpp"
#include "kruskal.hpp"
#include "prim.hpp"
#include "validate.hpp"

static int checks = 0, failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        ++checks;                                                                \
        if (!(cond)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } \
    } while (0)

using Pairs = std::vector<std::pair<int, int>>;

static Graph make(int n, std::vector<Edge> edges) {
    Graph g{n, std::move(edges)};
    sort_canonical(g);
    return g;
}
static MstResult run_prim(const Graph& g, int s = 0) { return prim(build_adjacency(g), s); }
static MstResult run_kruskal(const Graph& g) { return kruskal(g.edges, g.n); }

static bool same_order(const std::vector<Edge>& tree, const Pairs& expected) {  // endpoint order ignored
    if (tree.size() != expected.size()) return false;
    for (std::size_t i = 0; i < tree.size(); ++i) {
        auto [a, b] = expected[i];
        if (!((tree[i].u == a && tree[i].v == b) || (tree[i].u == b && tree[i].v == a))) return false;
    }
    return true;
}
static std::set<std::pair<int, int>> edge_set(const std::vector<Edge>& tree) {
    std::set<std::pair<int, int>> s;
    for (const Edge& e : tree) s.insert({std::min(e.u, e.v), std::max(e.u, e.v)});
    return s;
}

// Both algorithms return a valid spanning tree of the expected total.
static void check_mst(const Graph& g, Total expected) {
    MstResult p = run_prim(g), k = run_kruskal(g);
    CHECK(p.ok && is_spanning_tree(g, p.tree) && total_weight(p.tree) == expected);
    CHECK(k.ok && is_spanning_tree(g, k.tree) && total_weight(k.tree) == expected);
}

// Book's tinyEWG in exact hundredths (report p. 5).
static Graph tiny_ewg() {
    return make(8, {{4, 5, 35}, {4, 7, 37}, {5, 7, 28}, {0, 7, 16}, {1, 5, 32}, {0, 4, 38},
                    {2, 3, 17}, {1, 7, 19}, {0, 2, 26}, {1, 2, 36}, {1, 3, 29}, {2, 7, 34},
                    {6, 2, 40}, {3, 6, 52}, {6, 0, 58}, {6, 4, 93}});
}

static void test_fixtures() {
    // tinyEWG: total 1.81, traces of Tables 1 and 2.
    Graph g = tiny_ewg();
    check_mst(g, 181);
    CHECK(same_order(run_prim(g).tree, {{0, 7}, {7, 1}, {0, 2}, {2, 3}, {7, 5}, {5, 4}, {2, 6}}));
    CHECK(same_order(run_kruskal(g).tree, {{0, 7}, {2, 3}, {1, 7}, {0, 2}, {5, 7}, {4, 5}, {2, 6}}));

    // Introduction graph (Figure 1), A..H = 0..7: MST 50; T_A is spanning with total 78.
    enum { A, B, C, D, E, F, G, H };
    Graph intro = make(8, {{A, B, 4}, {B, C, 24}, {A, D, 6}, {A, E, 16}, {D, C, 23}, {D, F, 5}, {D, E, 8},
                           {F, C, 18}, {C, G, 9}, {F, G, 11}, {E, F, 10}, {F, H, 14}, {G, H, 7}, {E, H, 21}});
    check_mst(intro, 50);
    std::vector<Edge> t_a = {{A, B, 4}, {B, C, 24}, {A, D, 6}, {A, E, 16}, {E, F, 10}, {F, G, 11}, {G, H, 7}};
    CHECK(is_spanning_tree(intro, t_a) && total_weight(t_a) == 78);

    // Equal weights (Figure 2; vertices 1,2,3,4 relabeled 0..3): two MSTs, total 2.00.
    check_mst(make(4, {{0, 2, 50}, {2, 3, 50}, {0, 1, 100}, {1, 3, 100}}), 200);

    // Two components (Figure 3): NO_SPANNING_TREE, never a partial forest.
    Graph split = make(7, {{5, 1, 11}, {1, 6, 10}, {5, 6, 88}, {5, 4, 61}, {4, 6, 62},
                           {0, 3, 60}, {3, 2, 35}, {0, 2, 22}});
    MstResult p = run_prim(split), k = run_kruskal(split);
    CHECK(!p.ok && p.tree.empty() && !k.ok && k.tree.empty() && !brute_force_mst(split));

    // Proposal's five-vertex example: total 9; Kruskal rejects AC before accepting BD.
    Graph five = make(5, {{A, B, 2}, {A, C, 3}, {B, C, 1}, {B, D, 4}, {C, D, 5}, {C, E, 6}, {D, E, 2}});
    check_mst(five, 9);
    CHECK(same_order(run_prim(five).tree, {{A, B}, {B, C}, {B, D}, {D, E}}));
    ops = {};
    CHECK(same_order(run_kruskal(five).tree, {{B, C}, {A, B}, {D, E}, {B, D}}));
    CHECK(ops.edge_checks == 5 && ops.rejected == 1);

    // Special cases (Section 8.2).
    check_mst(Graph{1, {}}, 0);                                                     // single vertex
    check_mst(make(6, {{0, 1, 4}, {1, 2, 2}, {2, 3, 7}, {3, 4, 1}, {4, 5, 5}}), 19);  // path P6 (Fig. 5)
    check_mst(weighted_star(6, false), 15);                                          // star K1,5 (Fig. 6)
    check_mst(make(6, {{0, 1, 4}, {1, 2, 2}, {0, 3, 6}, {1, 4, 1}, {2, 5, 7}, {3, 4, 5}, {4, 5, 3}}), 15);  // grid (Fig. 7)
    check_mst(make(3, {{0, 1, 0}, {1, 2, 0}, {0, 2, 0}}), 0);                       // zero weights
    check_mst(make(3, {{0, 1, -5}, {1, 2, 0}, {0, 2, 3}}), -5);                     // negative-weight fixture
}

static void test_trace_counts() {  // Section 3.3 and 4.1 counts on tinyEWG
    Graph g = tiny_ewg();
    Adjacency adj = build_adjacency(g);
    ops = {};
    prim(adj, 0);
    CHECK(ops.extractions == 8 && ops.adj_inspections == 32 && ops.key_decreases == 11);
    ops = {};
    kruskal(g.edges, g.n);
    CHECK(ops.edge_checks == 13 && ops.rejected == 6 && ops.links == 7);  // 26 top-level FINDs
}

static void test_random_vs_brute_force() {  // Section 8.1 oracle, n <= 7, ties and negatives included
    Rng rng(2026);
    for (int trial = 0; trial < 3000; ++trial) {
        int n = static_cast<int>(rng.uniform(1, 7));
        Weight lo = trial % 3 == 0 ? -5 : 0, hi = trial % 3 == 1 ? 3 : 20;
        Graph g{n, {}};
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                if (rng.uniform(0, 99) < 55) g.edges.push_back({i, j, static_cast<Weight>(rng.uniform(lo, hi))});
        CHECK(is_simple_graph(g));
        auto best = brute_force_mst(g);
        CHECK(best.has_value() == is_connected(g));
        MstResult k = run_kruskal(g);
        CHECK(k.ok == best.has_value());
        if (best) CHECK(is_spanning_tree(g, k.tree) && total_weight(k.tree) == *best);
        for (int s = 0; s < n; ++s) {  // every start vertex
            MstResult p = run_prim(g, s);
            CHECK(p.ok == best.has_value());
            if (best) CHECK(is_spanning_tree(g, p.tree) && total_weight(p.tree) == *best);
        }
    }
}

static void test_heap_invariants() {  // Section 8.2
    Rng rng(7);
    for (int trial = 0; trial < 200; ++trial) {
        int n = static_cast<int>(rng.uniform(1, 60));
        std::vector<Weight> key(n, INF);
        for (Weight& k : key) if (rng.uniform(0, 1)) k = static_cast<Weight>(rng.uniform(0, 30));
        IndexMinHeap q(key);
        CHECK(q.check_invariants());
        std::vector<char> live(n, 1);
        while (!q.empty()) {
            int v = static_cast<int>(rng.uniform(0, n - 1));
            if (live[v] && rng.uniform(0, 2) > 0) {
                CHECK(q.contains(v));
                if (key[v] > 0) q.decrease_key(v, static_cast<Weight>(rng.uniform(0, std::min<Weight>(key[v] - 1, 30))));
            } else {
                int best = -1;  // expected minimum by (key, vertex ID)
                for (int u = 0; u < n; ++u)
                    if (live[u] && (best < 0 || key[u] < key[best])) best = u;
                int got = q.extract_min();
                CHECK(got == best && !q.contains(got));
                live[got] = 0;
            }
            CHECK(q.check_invariants());
        }
    }
}

static void test_union_find_invariants() {  // Section 8.2
    Rng rng(11);
    const int n = 200;
    UnionFind uf(n);
    std::vector<int> label(n);
    std::iota(label.begin(), label.end(), 0);
    for (int step = 0; step < 2000; ++step) {
        int x = static_cast<int>(rng.uniform(0, n - 1)), y = static_cast<int>(rng.uniform(0, n - 1));
        int a = uf.find(x), b = uf.find(y);
        CHECK((a == b) == (label[x] == label[y]));  // path compression preserves membership
        if (a != b) {
            int before = uf.count(), size = uf.root_size(a) + uf.root_size(b);
            uf.link_roots(a, b);
            int r = uf.find(x);
            CHECK(uf.count() == before - 1 && uf.root_size(r) == size && (r == a || r == b));
            int old = label[y];
            for (int& l : label) if (l == old) l = label[x];
        }
    }
    int sum = 0, roots = 0;
    for (int v = 0; v < n; ++v) if (uf.is_root(v)) { sum += uf.root_size(v); ++roots; }
    CHECK(sum == n && roots == uf.count());
}

static void test_generators() {
    Rng rng(3);
    for (auto [n, m] : {std::pair<int, std::int64_t>{100, 200}, {100, 800}, {300, dense_edge_count(300, 60)}}) {
        Graph g = random_connected(n, m, rng);
        CHECK(static_cast<std::int64_t>(g.edges.size()) == m && is_simple_graph(g) && is_connected(g));
    }
    CHECK(dense_edge_count(100, 10) == 495 && dense_edge_count(2000, 60) == 1199400);
    Graph grid = grid_graph(4, 7);
    CHECK(grid.n == 28 && grid.edges.size() == 4 * 6 + 7 * 3 && is_connected(grid));
    Rng r1(9), r2(9);  // same seed -> same graph
    Graph a = random_connected(50, 150, r1), b = random_connected(50, 150, r2);
    Pairs pb;
    for (const Edge& e : b.edges) pb.push_back({e.u, e.v});
    CHECK(same_order(a.edges, pb));
}

static void test_experiment_predictions() {  // Sections 7.8-7.9 and Appendix B.3
    // Experiment 1: cheap bridge -> n-1 checks, 0 rejections; expensive -> m checks, m-n+1 rejections.
    for (int k : {3, 50, 500}) {
        Graph cheap = two_cliques(k, false), dear = two_cliques(k, true);
        const std::int64_t n = 2 * k, m = static_cast<std::int64_t>(k) * (k - 1) + 1;
        CHECK(is_simple_graph(cheap) && static_cast<std::int64_t>(cheap.edges.size()) == m);
        ops = {};
        MstResult rc = run_kruskal(cheap);
        CHECK(ops.edge_checks == static_cast<std::uint64_t>(n - 1) && ops.rejected == 0);
        ops = {};
        MstResult rd = run_kruskal(dear);
        CHECK(ops.edge_checks == static_cast<std::uint64_t>(m) && ops.rejected == static_cast<std::uint64_t>(m - n + 1));
        CHECK(edge_set(rc.tree) == edge_set(rd.tree) && total_weight(rd.tree) - total_weight(rc.tree) == m);
        if (k == 3) CHECK(total_weight(rc.tree) == 10 && total_weight(rd.tree) == 17);
        if (k == 500) CHECK(m == 249501);
    }
    // Experiment 2: few -> n-1 decreases (star); many -> m decreases (path). Both: n extractions, 2m inspections.
    for (int n : {4, 1000}) {
        const std::uint64_t m = static_cast<std::uint64_t>(n) * (n - 1) / 2;
        for (bool many : {false, true}) {
            Graph g = complete_graph_ordered(n, many);
            ops = {};
            MstResult r = run_prim(g);
            CHECK(ops.key_decreases == (many ? m : n - 1u) && ops.extractions == static_cast<std::uint64_t>(n) &&
                  ops.adj_inspections == 2 * m);
            bool shape = true;
            for (std::size_t t = 0; t < r.tree.size(); ++t)  // extraction order 0, 1, ..., n-1
                shape = shape && r.tree[t].v == static_cast<int>(t) + 1 && r.tree[t].u == (many ? static_cast<int>(t) : 0);
            CHECK(shape);
        }
    }
    // Experiment 3: increasing scan order -> zero upward swaps inside decrease-key.
    for (int n : {100, 1000, 100000}) {
        std::uint64_t swaps[2];
        for (bool dec : {false, true}) {
            Graph g = weighted_star(n, dec);
            ops = {};
            MstResult r = run_prim(g);
            CHECK(ops.key_decreases == n - 1u && ops.adj_inspections == 2 * (n - 1u));
            CHECK(total_weight(r.tree) == static_cast<Total>(n) * (n - 1) / 2);
            swaps[dec] = ops.heap_swap[OpCounts::DECREASE];
        }
        CHECK(swaps[0] == 0 && swaps[1] > 0);
    }
    // Experiment 4: endpoint priorities -> star with n-1 checks, 0 rejections; random -> still total n-1.
    for (int n : {4, 100}) {
        Graph g{n, {}};
        for (const PEdge& e : equal_weight_complete(n, nullptr)) g.edges.push_back({e.u, e.v, e.w});
        ops = {};
        MstResult r = kruskal(equal_weight_complete(n, nullptr), n);
        CHECK(ops.edge_checks == n - 1u && ops.rejected == 0);
        CHECK(std::all_of(r.tree.begin(), r.tree.end(), [](const Edge& e) { return e.u == 0; }));
        for (std::uint64_t seed = 1; seed <= 10; ++seed) {
            Rng rng(seed);
            MstResult rr = kruskal(equal_weight_complete(n, &rng), n);
            CHECK(rr.ok && is_spanning_tree(g, rr.tree) && total_weight(rr.tree) == n - 1);
        }
    }
}

int main() {
    test_fixtures();
    test_trace_counts();
    test_random_vs_brute_force();
    test_heap_invariants();
    test_union_find_invariants();
    test_generators();
    test_experiment_predictions();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
