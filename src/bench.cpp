// Experiment driver (report Section 7). One source, two builds:
//   bench_time   timing protocol of Section 7.5; no counters compiled in
//   bench_count  -DMST_COUNT: operation counts (7.6) and memory accounting (7.7)
//
// Usage:  bench_time  <experiment> [--seeds S] [--max-n N]  > results.csv
//         bench_count <experiment> [--seeds S] [--max-n N]  > counts.csv
// Experiments: matrix weights bridge decrease adjorder ties start info
// Output: one CSV row per measurement:
//   exp,family,variant,weights,n,m,seed,start,algo,metric,run,batch,value
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "generators.hpp"
#include "kruskal.hpp"
#include "prim.hpp"
#include "validate.hpp"

#ifndef MST_FLAGS
#define MST_FLAGS "unknown"
#endif

// =============================================================== parameters (edit after the pilot)
const std::vector<int> SPARSE_N = {100, 1000, 10000, 100000};
const std::vector<int> SPARSE_M_PER_N = {2, 4, 8};
const std::vector<int> DENSE_N = {100, 300, 1000, 2000};
const std::vector<int> DENSE_PERCENT = {10, 30, 60};
const std::vector<int> STRUCT_N = {1000, 10000, 100000};  // path and star
const std::vector<int> GRID_SIDE = {32, 100, 316};         // r = c
const std::vector<int> CONTROLLED_N = {100, 300, 1000};    // Experiments 1, 2, 4
const std::vector<int> STAR_N = {100, 1000, 10000, 100000};  // Experiment 3
const int START_COUNT = 8;              // Section 7.10: 5-10 distinct starts including 0
const std::uint64_t START_SEED = 710;   // recorded seed for sampling and ordering the starts

// 30 runs instead of the report's 5 (Maricq et al., OSDI'18): enough for a nonparametric
// 95% CI of the median. 10 ms batches keep short executions above timer/scheduler noise.
constexpr int TIMED_RUNS = 30;          // after one untimed warm-up
constexpr double MIN_BATCH_NS = 1e7;    // executions shorter than this are batched

struct Options { int seeds = 10; int max_n = INT_MAX; };

// =============================================================== CSV output
struct Label {  // identifies one input graph
    std::string exp, family, variant = "-";
    std::string weights = "-";
    int n = 0;
    std::int64_t m = 0;
    std::uint64_t seed = 0;
    int start = 0;
};

static void emit(const Label& L, const char* algo, const char* metric, int run, long long batch, double value) {
    std::printf("%s,%s,%s,%s,%d,%lld,%llu,%d,%s,%s,%d,%lld,%.15g\n", L.exp.c_str(), L.family.c_str(),
                L.variant.c_str(), L.weights.c_str(), L.n, static_cast<long long>(L.m),
                static_cast<unsigned long long>(L.seed), L.start, algo, metric, run, batch, value);
}

// =============================================================== an input instance
struct Instance {
    Label label;
    Graph g;                          // Prim builds its adjacency lists from g.edges, in list order
    std::vector<Edge> kruskal_edges;  // Kruskal's input list (= g.edges unless storage order is varied)
};

static Instance make_instance(Label L, Graph g) {
    L.n = g.n;
    L.m = static_cast<std::int64_t>(g.edges.size());
    std::vector<Edge> k = g.edges;
    return {L, std::move(g), std::move(k)};
}

[[noreturn]] static void fail(const Label& L, const char* what) {
    std::fprintf(stderr, "CORRECTNESS FAILURE (%s): %s/%s/%s n=%d seed=%llu start=%d\n", what, L.exp.c_str(),
                 L.family.c_str(), L.variant.c_str(), L.n, static_cast<unsigned long long>(L.seed), L.start);
    std::exit(2);
}

// Section 8: every graph is checked outside the timed regions before it is measured.
static void verify(const Instance& I) {
    const Graph& g = I.g;
    if (!is_simple_graph(g) || !is_connected(g)) fail(I.label, "input contract");
    MstResult p = prim(build_adjacency(g), I.label.start);
    MstResult k = kruskal(I.kruskal_edges, g.n);
    if (!p.ok || !is_spanning_tree(g, p.tree)) fail(I.label, "prim tree");
    if (!k.ok || !is_spanning_tree(g, k.tree)) fail(I.label, "kruskal tree");
    if (total_weight(p.tree) != total_weight(k.tree)) fail(I.label, "totals differ");
}

#ifdef MST_COUNT
// =============================================================== counts and memory (7.6-7.7)
struct Metric {
    const char* name;
    double value;
    template <class T>
    Metric(const char* n, T v) : name(n), value(static_cast<double>(v)) {}
};

static void emit_all(const Label& L, const char* algo, std::initializer_list<Metric> values) {
    for (const Metric& m : values) emit(L, algo, m.name, 0, 1, m.value);
}

static void count_prim(const Label& L, const Graph& g, const Adjacency& adj) {
    ops = {};
    MstResult r = prim(adj, L.start);
    emit_all(L, "prim", {{"extractions", ops.extractions}, {"adj_inspections", ops.adj_inspections},
                         {"key_decreases", ops.key_decreases},
                         {"heap_cmp_build", ops.heap_cmp[OpCounts::BUILD]},
                         {"heap_swap_build", ops.heap_swap[OpCounts::BUILD]},
                         {"heap_cmp_extract", ops.heap_cmp[OpCounts::EXTRACT]},
                         {"heap_swap_extract", ops.heap_swap[OpCounts::EXTRACT]},
                         {"heap_cmp_decrease", ops.heap_cmp[OpCounts::DECREASE]},
                         {"heap_swap_decrease", ops.heap_swap[OpCounts::DECREASE]},
                         {"input_bytes", bytes(g.edges)}, {"repr_bytes", bytes(adj)},
                         {"work_bytes", r.work_bytes}, {"out_bytes", bytes(r.tree)},
                         {"total_weight", total_weight(r.tree)}});
}

template <class Rec>
static void count_kruskal(const Label& L, const std::vector<Rec>& edges) {
    ops = {};
    MstResult r = kruskal(edges, L.n);
    emit_all(L, "kruskal", {{"sort_cmp", ops.sort_cmp}, {"edge_checks", ops.edge_checks},
                            {"rejected", ops.rejected}, {"links", ops.links},
                            {"uf_traversals", ops.uf_traversals}, {"input_bytes", bytes(edges)},
                            {"repr_bytes", 0}, {"work_bytes", r.work_bytes}, {"out_bytes", bytes(r.tree)},
                            {"total_weight", total_weight(r.tree)}});
}
#else
// =============================================================== timing protocol (7.5)
using Clock = std::chrono::steady_clock;
static volatile std::size_t g_sink;  // keeps results observable so no run is optimized away

struct Task {
    const char* algo;
    const char* metric;
    std::function<std::size_t()> run;  // one fresh-state execution (allocation, init, cleanup included)
};

static double ns_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::nano>(Clock::now() - t0).count();
}

// One untimed warm-up per task (also sizes the batch), then TIMED_RUNS runs, alternating task order.
static void time_tasks(const Label& L, const std::vector<Task>& tasks) {
    const std::size_t T = tasks.size();
    std::vector<long long> batch(T);
    for (std::size_t i = 0; i < T; ++i) {
        auto t0 = Clock::now();
        g_sink = g_sink + tasks[i].run();
        double ns = ns_since(t0);
        batch[i] = ns >= MIN_BATCH_NS ? 1 : static_cast<long long>(std::ceil(MIN_BATCH_NS / std::max(ns, 1.0)));
    }
    struct Row { std::size_t task; int run; double ns; };
    std::vector<Row> rows;
    for (int run = 1; run <= TIMED_RUNS; ++run)
        for (std::size_t j = 0; j < T; ++j) {
            std::size_t i = run % 2 ? j : T - 1 - j;
            auto t0 = Clock::now();
            for (long long b = 0; b < batch[i]; ++b) g_sink = g_sink + tasks[i].run();
            rows.push_back({i, run, ns_since(t0) / batch[i]});
        }
    for (const Row& r : rows) emit(L, tasks[r.task].algo, tasks[r.task].metric, r.run, batch[r.task], r.ns);
}

// Kruskal's core time also is its total time (same included operations), so it is measured once.
// sort_ns / scan_ns are the separate phase-profiling runs (copy+sort, then component checking).
template <class Rec>
static std::vector<Task> kruskal_tasks(const std::vector<Rec>& edges, const std::vector<Rec>& sorted, int n) {
    return {{"kruskal", "core_ns", [&edges, n] { return kruskal(edges, n).tree.size(); }},
            {"kruskal", "sort_ns", [&edges] { return kruskal_sort(edges).size(); }},
            {"kruskal", "scan_ns", [&sorted, n] { return kruskal_scan(sorted, n).tree.size(); }}};
}
#endif

// =============================================================== measuring one instance
static void measure(const Instance& I) {
    verify(I);
    const Graph& g = I.g;
    const Adjacency adj = build_adjacency(g);  // Prim's prepared input for core timing
#ifdef MST_COUNT
    count_prim(I.label, g, adj);
    count_kruskal(I.label, I.kruskal_edges);
#else
    const int s = I.label.start;
    const std::vector<Edge> sorted = kruskal_sort(I.kruskal_edges);  // prepared input for scan_ns
    std::vector<Task> tasks = {
        {"prim", "core_ns", [&] { return prim(adj, s).tree.size(); }},
        {"prim", "total_ns", [&] { return prim(build_adjacency(g), s).tree.size(); }}};
    for (Task& t : kruskal_tasks(I.kruskal_edges, sorted, g.n)) tasks.push_back(std::move(t));
    time_tasks(I.label, tasks);
#endif
}

// =============================================================== experiments
static Label label(const char* exp, const std::string& family, const std::string& variant,
                   const std::string& weights, std::uint64_t seed) {
    Label L;
    L.exp = exp; L.family = family; L.variant = variant; L.weights = weights; L.seed = seed;
    return L;
}

static Instance random_instance(const char* exp, const char* family, const std::string& variant, int n,
                                std::int64_t m, WeightSpec ws, std::uint64_t seed) {
    Rng rng(seed);
    Graph g = random_connected(n, m, rng);  // topology first, then weights, from the same seed
    assign_weights(g, ws, rng);
    return make_instance(label(exp, family, variant, ws.name, seed), std::move(g));
}

static Instance structured_instance(const char* exp, const char* family, Graph g, WeightSpec ws,
                                    std::uint64_t seed) {
    Rng rng(seed);
    assign_weights(g, ws, rng);
    return make_instance(label(exp, family, "-", ws.name, seed), std::move(g));
}

// Section 7.1: main size-density matrix, uniform weights, start 0, ten seeds per configuration.
static void exp_matrix(const Options& o) {
    for (int n : SPARSE_N)
        for (int c : SPARSE_M_PER_N) {
            if (n > o.max_n || static_cast<std::int64_t>(c) * n > max_edges(n)) continue;
            for (int s = 1; s <= o.seeds; ++s)
                measure(random_instance("matrix", "sparse", "m=" + std::to_string(c) + "n", n,
                                        static_cast<std::int64_t>(c) * n, UNIFORM, s));
        }
    for (int n : DENSE_N)
        for (int pct : DENSE_PERCENT) {
            if (n > o.max_n) continue;
            for (int s = 1; s <= o.seeds; ++s)
                measure(random_instance("matrix", "dense", "d=" + std::to_string(pct) + "%", n,
                                        dense_edge_count(n, pct), UNIFORM, s));
        }
    for (int s = 1; s <= o.seeds; ++s) {
        for (int n : STRUCT_N) {
            if (n > o.max_n) continue;
            measure(structured_instance("matrix", "path", path_graph(n), UNIFORM, s));
            measure(structured_instance("matrix", "star", star_graph(n), UNIFORM, s));
        }
        for (int side : GRID_SIDE)
            if (side * side <= o.max_n) measure(structured_instance("matrix", "grid", grid_graph(side, side), UNIFORM, s));
    }
}

// Section 7.3: weight sensitivity on representative topologies (same seed -> same topology).
static void exp_weights(const Options& o) {
    for (WeightSpec ws : {UNIFORM, SMALL, EQUAL})
        for (int s = 1; s <= o.seeds; ++s) {
            if (10000 <= o.max_n) measure(random_instance("weights", "sparse", "m=4n", 10000, 40000, ws, s));
            if (1000 <= o.max_n) measure(random_instance("weights", "dense", "d=30%", 1000, dense_edge_count(1000, 30), ws, s));
            if (10000 <= o.max_n) measure(structured_instance("weights", "grid", grid_graph(100, 100), ws, s));
        }
}

// Experiments 1 and 2: designed pairs; seed = edge-list permutation applied to both members
// (Kruskal's input order). Prim's adjacency stays in increasing neighbor-ID order.
static void exp_pairs(const Options& o, const char* exp, const char* family,
                      const std::function<Graph(int n, bool second)>& build, const char* names[2]) {
    for (int n : CONTROLLED_N) {
        if (n > o.max_n) continue;
        for (int s = 1; s <= o.seeds; ++s)
            for (int j = 0; j < 2; ++j) {
                bool second = (s % 2 == 0) ? j == 0 : j == 1;  // alternate the paired case order
                Instance I = make_instance(label(exp, family, names[second], "designed", s), build(n, second));
                I.kruskal_edges = permuted(I.g.edges, s);
                measure(I);
            }
    }
}

static void exp_bridge(const Options& o) {  // Experiment 1
    const char* names[2] = {"cheap", "expensive"};
    exp_pairs(o, "bridge", "two_cliques", [](int n, bool exp) { return two_cliques(n / 2, exp); }, names);
}

static void exp_decrease(const Options& o) {  // Experiment 2
    const char* names[2] = {"few", "many"};
    exp_pairs(o, "decrease", "complete", [](int n, bool many) { return complete_graph_ordered(n, many); }, names);
}

static void exp_adjorder(const Options& o) {  // Experiment 3: Kruskal's edge list stays canonical
    for (int n : STAR_N) {
        if (n > o.max_n) continue;
        for (bool dec : {false, true}) {
            Instance I = make_instance(label("adjorder", "star", dec ? "decreasing" : "increasing", "w=v", 0),
                                       weighted_star(n, dec));
            I.kruskal_edges = weighted_star(n, false).edges;
            measure(I);
        }
    }
}

static void exp_ties(const Options& o) {  // Experiment 4 (optional): Kruskal only
    for (int n : CONTROLLED_N) {
        if (n > o.max_n) continue;
        for (int s = 0; s <= o.seeds; ++s) {  // seed 0 = endpoint ranks, 1..S = random priorities
            Rng rng(s);
            std::vector<PEdge> edges = equal_weight_complete(n, s == 0 ? nullptr : &rng);
            Label L = label("ties", "complete", s == 0 ? "endpoint" : "random", "equal", s);
            L.n = n;
            L.m = static_cast<std::int64_t>(edges.size());
            Graph g{n, {}};
            for (const PEdge& e : edges) g.edges.push_back({e.u, e.v, e.w});
            MstResult r = kruskal(edges, n);
            if (!r.ok || !is_spanning_tree(g, r.tree) || total_weight(r.tree) != n - 1) fail(L, "kruskal tree");
#ifdef MST_COUNT
            count_kruskal(L, edges);
#else
            const std::vector<PEdge> sorted = kruskal_sort(edges);
            time_tasks(L, kruskal_tasks(edges, sorted, n));
#endif
        }
    }
}

// Section 7.10: Prim from START_COUNT distinct starts (0 + sampled), in a recorded random order.
static void exp_start(const Options& o) {
    std::vector<Instance> graphs;
    if (10000 <= o.max_n) graphs.push_back(random_instance("start", "sparse", "m=4n", 10000, 40000, UNIFORM, 1));
    if (1000 <= o.max_n) graphs.push_back(random_instance("start", "dense", "d=30%", 1000, dense_edge_count(1000, 30), UNIFORM, 1));
    if (10000 <= o.max_n) {
        graphs.push_back(structured_instance("start", "path", path_graph(10000), UNIFORM, 1));
        graphs.push_back(structured_instance("start", "star", star_graph(10000), UNIFORM, 1));
        graphs.push_back(structured_instance("start", "grid", grid_graph(100, 100), UNIFORM, 1));
    }
    for (Instance& I : graphs) {
        Rng rng(START_SEED);
        std::vector<int> starts = {0};
        while (static_cast<int>(starts.size()) < std::min(START_COUNT, I.g.n)) {
            int v = static_cast<int>(rng.uniform(1, I.g.n - 1));
            if (std::find(starts.begin(), starts.end(), v) == starts.end()) starts.push_back(v);
        }
        rng.shuffle(starts);
        const Adjacency adj = build_adjacency(I.g);
        for (std::size_t pos = 0; pos < starts.size(); ++pos) {
            const int s = starts[pos];
            I.label.start = s;
            I.label.variant = "order=" + std::to_string(pos);
            verify(I);
#ifdef MST_COUNT
            count_prim(I.label, I.g, adj);
#else
            time_tasks(I.label, {{"prim", "core_ns", [&] { return prim(adj, s).tree.size(); }}});
#endif
        }
    }
}

// =============================================================== main
int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <matrix|weights|bridge|decrease|adjorder|ties|start|info> "
                             "[--seeds S] [--max-n N]\n", argv[0]);
        return 1;
    }
    const std::string exp = argv[1];
    Options o;
    for (int i = 2; i + 1 < argc; i += 2) {
        if (!std::strcmp(argv[i], "--seeds")) o.seeds = std::atoi(argv[i + 1]);
        else if (!std::strcmp(argv[i], "--max-n")) o.max_n = std::atoi(argv[i + 1]);
        else { std::fprintf(stderr, "unknown option %s\n", argv[i]); return 1; }
    }
    if (exp == "info") {
#ifdef MST_COUNT
        const char* mode = "count";
#else
        const char* mode = "time";
#endif
        std::printf("{\"mode\": \"%s\", \"compiler\": \"%s\", \"flags\": \"%s\", \"cplusplus\": %ld, "
                    "\"timed_runs\": %d, \"min_batch_ns\": %.0f}\n", mode, __VERSION__, MST_FLAGS,
                    static_cast<long>(__cplusplus), TIMED_RUNS, MIN_BATCH_NS);
        return 0;
    }
    std::printf("exp,family,variant,weights,n,m,seed,start,algo,metric,run,batch,value\n");
    if (exp == "matrix") exp_matrix(o);
    else if (exp == "weights") exp_weights(o);
    else if (exp == "bridge") exp_bridge(o);
    else if (exp == "decrease") exp_decrease(o);
    else if (exp == "adjorder") exp_adjorder(o);
    else if (exp == "ties") exp_ties(o);
    else if (exp == "start") exp_start(o);
    else { std::fprintf(stderr, "unknown experiment %s\n", exp.c_str()); return 1; }
    return 0;
}
