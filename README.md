# Prim vs. Kruskal — CS260 testbench

C++ implementation and experiment harness for the midterm report
*Comparing Prim's and Kruskal's Algorithms for Minimum Spanning Trees*
(`Nussair_Yousef_Mouheb_Midterm_Report.pdf`). Section numbers below refer to that report.

## Start here

| I want to… | Go to |
|---|---|
| Understand the project and results in 5 minutes | [REPORT.md](REPORT.md) |
| Know what each figure or CSV means | [results/runs/README.md](results/runs/README.md) |
| See the figures | [results/runs/figures/](results/runs/figures/) |
| Get exact numbers, with 95% CIs | [results/runs/tables/](results/runs/tables/) (`ratio_summary.csv` first) |
| Read the algorithms | [src/prim.hpp](src/prim.hpp), [src/kruskal.hpp](src/kruskal.hpp) |
| Rerun everything on the ROCS cluster | [cluster/rocs_mst.sbatch](cluster/rocs_mst.sbatch), then `python3 scripts/analyze.py` |
| Check the design and theory | the midterm report PDF (sections 3–7) |

### Key results

Measured on AMD EPYC 9754, 120 timed runs per graph, 95% confidence intervals.

- **Dense graphs: Prim wins**, 7–12× faster at n = 2000. As few as 1–5% of edges ever update Prim's heap, while
  Kruskal must sort all of them.
- **Sparse and structured graphs: Kruskal usually wins**, at n ≈ 10⁵:
  - sparse m = 2n: 2.2×
  - star: 3×
  - grid: 1.7×
  The advantage flips to Prim as edges per vertex grow (m = 8n).
- **Every predicted operation count was confirmed exactly.** Huge differences in counts give small differences in
  time: 250× more edge checks cost +3%, and 500× more heap updates cost ×1.9.
- **Prim's start vertex barely matters**: under 1.1% difference, except a path graph at 13%.
- **The theory's Θ(m log n) holds, but cache and memory effects set the constants**, and they decide the winner.

### Presentation kit

A suggested slide order, all figures from `results/runs/figures/`:

| # | Slide | Figure | One-line message |
|---|---|---|---|
| 1 | Problem and algorithms | figures in the midterm PDF (§2–4) | MST = cheapest set of links connecting everything; Prim grows a tree, Kruskal sorts edges |
| 2 | Theory | table in [REPORT.md](REPORT.md) | both are Θ(m log n), so no winner is expected from theory alone |
| 3 | Method | none | 7 experiments, 10 random graphs per setting, 120 runs per graph on 2 nodes, nonparametric 95% CIs |
| 4 | **Main result** | `matrix_ratio.png` | below 1 = Prim faster: Prim wins dense graphs, Kruskal wins sparse and structured ones |
| 5 | Scaling | `matrix_sparse.png`, `matrix_dense.png` | the crossover depends on edges per vertex |
| 6 | Theory vs. practice | `matrix_normalized.png` | time ÷ (m log n) isn't flat: memory hierarchy matters |
| 7 | Exp 1: bridge | `bridge.png` | 250× more checks, +3% time: sorting dominates Kruskal |
| 8 | Exp 2: heap updates | `decrease.png` | 500× more decrease-keys, only ×1.9 time |
| 9 | Exp 3: adjacency order | `adjorder.png` | same answer and same updates; 0 vs 1.57 M heap swaps; +45% time |
| 10 | Exp 4: ties | `ties.png` | random tie order: 4.4× slower Kruskal |
| 11 | Weights and memory | `weights.png`, `memory.png` | equal weights make both much faster; Prim's adjacency lists cost the most memory |
| 12 | Start vertex | `start.png` | the start vertex doesn't materially matter |
| 13 | Takeaways and limits | Limits section in [REPORT.md](REPORT.md) | the winner depends on density and structure; one machine and compiler were tested |

## Repository layout

```
src/
  graph.hpp           Edge, AdjEdge, Graph, adjacency build, memory accounting   (A.3, A.4)
  index_min_heap.hpp  indexed binary min-heap  <- book IndexMinPQ               (A.5)
  union_find.hpp      union by size + path compression <- WeightedQuickUnionUF (A.6)
  prim.hpp            eager Prim, Algorithm 1  <- book PrimMST                   (A.1)
  kruskal.hpp         Kruskal, Algorithms 2-3  <- book KruskalMST                (A.2)
  counters.hpp        operation counters, compiled out of timing builds          (7.6)
  generators.hpp      random / structured / controlled graph families            (7.1-7.3, 7.8-7.9)
  validate.hpp        independent spanning-tree check + brute-force oracle       (8.1)
  tests.cpp           correctness tests and checks of every derived prediction   (8)
  bench.cpp           experiment driver -> CSV                                    (7)
scripts/
  run_experiments.py  runs both builds for every experiment, records environment  (7.5)
  analyze.py          medians, 95% CIs, paired ratios, normalized time, plots     (9.1)
cluster/
  rocs_mst.sbatch     one full run on one ROCS CPU-only node
results/runs/
  <jobid>/            raw CSVs per cluster job (needed to replot)
  tables/, figures/   analysis output; README.md explains every file
REPORT.md             results summary
```

## Build and test

Requirements: a C++17 compiler, CMake ≥ 3.16, Python 3 with `pandas` and `matplotlib`.

```sh
cmake -S . -B build -G Ninja        # or -G "MinGW Makefiles" / "Unix Makefiles"
cmake --build build
./build/tests                       # must print "... checks, 0 failures"
```

Without CMake: `g++ -std=c++17 -O2 src/bench.cpp -o build/bench_time`,
the same with `-DMST_COUNT` for `build/bench_count`, and `g++ -std=c++17 -O2 src/tests.cpp -o build/tests`.

## Run the experiments

```sh
py scripts/run_experiments.py --pilot     # 2 seeds, n <= 10^4 -> results/pilot/
py scripts/analyze.py results/pilot       # tables + figures for the pilot
py scripts/run_experiments.py --out results/runs/local   # full design, 10 seeds
py scripts/analyze.py                     # pools results/runs/*/ -> results/runs/{tables,figures}
```

On the ROCS cluster, `cluster/rocs_mst.sbatch` runs the full design as one job on one CPU-only node,
writing `results/runs/<jobid>/`. Its header shows how to submit repeated jobs on both nodes.
`analyze.py` treats each subdirectory as one job, pools its runs per graph, and reports the
variability between jobs.

`--only bridge decrease` runs a subset; `--seeds` and `--max-n` override the defaults.
Size grids are constants at the top of `src/bench.cpp`; adjust them there after the pilot.

| Experiment (`bench_* <name>`) | Report | What varies | Output |
|---|---|---|---|
| `matrix`   | 7.1  | sparse n∈{10²..10⁵}, m∈{2n,4n,8n}; dense n∈{100,300,1000,2000}, d∈{10,30,60}%; path/star/grid | runtime vs n, vs m, ratio, memory |
| `weights`  | 7.3  | uniform [1,10⁶] / small [1,10] / all-equal on sparse 10⁴·4n, dense 1000·30%, grid 100×100 | sensitivity |
| `bridge`   | Exp. 1 | two k-cliques, bridge weight 0 vs m | edge checks, sort vs scan time |
| `decrease` | Exp. 2 | K_n, same weights placed for few vs many decreases | key decreases, heap work |
| `adjorder` | Exp. 3 | star w(0,v)=v, root scanned in increasing vs decreasing order | comparisons/swaps inside decrease-key |
| `ties`     | Exp. 4 | K_n all weights 1, endpoint vs random tie priorities | checks, rejections, sort comparisons |
| `start`    | 7.10 | 8 Prim start vertices (0 + 7 sampled) on 5 representative graphs | per-start time and counts |

Each experiment runs in two builds of the same source:
`bench_time` (no counters, Section 7.5 protocol) and `bench_count` (`-DMST_COUNT`, Sections 7.6–7.7).
Every row of the raw CSVs is
`exp,family,variant,weights,n,m,seed,start,algo,metric,run,batch,value`.

* Timing metrics (ns per execution): `prim/core_ns`, `prim/total_ns`, `kruskal/core_ns`,
  `kruskal/sort_ns`, `kruskal/scan_ns`; `run` = 1..5, `batch` = executions per timed run.
* Count metrics (`run` = 0): Prim `extractions, adj_inspections, key_decreases,
  heap_{cmp,swap}_{build,extract,decrease}`; Kruskal `sort_cmp, edge_checks, rejected, links,
  uf_traversals`; both `input_bytes, repr_bytes, work_bytes, out_bytes, total_weight`.

## Java → C++ (Table 3, Appendix A)

| Book (Java) | Here |
|---|---|
| `Edge`, `EdgeWeightedGraph`, `Bag<Edge>[]` | `struct Edge`, `std::vector<Edge>`, `std::vector<std::vector<AdjEdge>>` |
| `PrimMST`: `distTo[]`, `edgeTo[]`, `marked[]` | `key`, `parent`, heap `position` sentinel |
| `IndexMinPQ`: `pq`, `qp`, `keys` | `IndexMinHeap`: `heap_`, `position_`, Prim's `key` (1-based, as in the book) |
| `KruskalMST`, `MinPQ<Edge>` | one copied `std::vector<Edge>` + `std::sort` |
| `WeightedQuickUnionUF`: `id`, `sz` | `UnionFind`: `leader`, `size`, + path compression, `link_roots` |
| `Queue<Edge>` | `std::vector<Edge>` |

## Fixed implementation choices

These are the points the report says will be fixed and documented before data collection.

* **Weights** are `int32_t`, with `INF = INT32_MAX` outside the valid range. Totals are `int64_t`.
  Textbook fixtures are stored as exact hundredths, so 1.81 is stored as 181.
* **Tie rules:** the heap orders by `(key, vertex ID)`. Kruskal sorts by
  `(weight, min(u,v), max(u,v))`. Experiment 4 instead sorts by `(weight, priority)`,
  using the same record layout for both of its variants.
* **Heap:** the heap array is filled in vertex-ID order and built bottom-up, so key[s]=0 sinks
  nothing. `extract_min` follows the book: it swaps the root with the last element, then sinks.
  `decrease_key` swims only.
* **Adjacency order:** edge-list order, with no Bag reversal. Generators store edges as `(u,v)`
  with u<v, sorted, so every list is in increasing neighbor-ID order.
  * Experiments 1 and 2: each seed permutes only Kruskal's edge list. Both members of a pair get
    the same permutation, and Prim keeps neighbor-ID order.
  * Experiment 3: only the order of the root's list changes. Kruskal's list stays canonical.
* **Graph generation (7.2):** builds a random recursive tree over a shuffled vertex order, then
  adds uniformly drawn distinct missing edges by rejection until there are m edges. The result
  is connected and simple, but not uniform over all connected graphs. Topology comes first and
  weights second, both from `mt19937_64(seed)`. Bounded integers and shuffles use our own code,
  not `std::uniform_int_distribution`, so a seed gives the same graph on every compiler.
  Dense edge count: m = ⌊d·n(n−1)/2⌋, computed in integers.
* **Timing (7.5):**
  * `steady_clock`, one thread.
  * One untimed warm-up per task, then 30 timed runs. The task order is reversed on every other
    run, which alternates Prim and Kruskal. This departs from the report's 5 runs: following
    Maricq et al. (OSDI'18), each graph's median gets a nonparametric 95% confidence interval
    from order statistics (5 runs are too few for one), and repeated jobs on different nodes
    and at different times capture variability between machines.
  * Every execution starts from fresh state. Allocation, initialization and the destruction of
    the result are all inside the timed region.
  * When one execution takes less than 10 ms, executions are repeated back to back. `batch`
    records the count, and the value is the time per execution.
  * Graph generation, verification and CSV output are outside the timed regions.
* **Timing boundaries:**
  * Prim `core` receives prepared adjacency lists. Prim `total` builds them from the edge list
    first.
  * Kruskal's `core` and `total` include the same operations (copy, sort, scan), so it is timed
    once as `core_ns`, and `analyze.py` reuses it as total.
  * `sort_ns` (copy and sort) and `scan_ns` (component checking on a pre-sorted copy) are the
    separate phase-profiling runs.
* **Counters (7.6):** heap comparisons and swaps are counted separately for heap construction,
  extract-min and decrease-key. Heap construction is never counted as a key decrease. One
  `uf_traversal` is one parent-pointer step in `FIND`. Top-level FIND calls equal
  2 × `edge_checks`.
* **Memory (7.7):** memory is measured as reserved storage, `capacity × sizeof(element)`. For
  the adjacency lists, the outer vector objects are included. Allocator metadata, stacks and
  library internals are not counted. The categories are:
  * input: the shared edge list
  * representation: Prim's adjacency lists
  * workspace: `key/parent/heap/position` for Prim; the sorted copy plus `leader/size` for
    Kruskal
  * output: the tree vector, reserved to n−1 edges
* **Correctness gate:** before any measurement, every graph is checked against the input
  contract. Both outputs must also pass an independent spanning-tree check (BFS, no union-find)
  and have equal totals. Any failure aborts the run.
* **Start study (7.10):** starts are 0 plus 7 distinct vertices drawn with `START_SEED = 710`,
  in a shuffled order that the `variant` column records as `order=k`.
