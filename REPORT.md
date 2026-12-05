# Prim vs. Kruskal: results summary

CS260 project. Design: `Nussair_Yousef_Mouheb_Midterm_Report.pdf` (§ numbers refer to it).
Data: ROCS jobs 94067–94070 (2 nodes × 2 runs, AMD EPYC 9754, g++ 11.4 `-O2`, one pinned core).

## TL;DR

- **Dense graphs: Prim wins**, 7–12× faster at n = 2000.
- **Sparse and structured graphs: Kruskal usually wins**: 2.2× on sparse m = 2n, 3× on stars, 1.7× on grids (n ≈ 10⁵).
  As m/n grows the gap closes and flips: Prim is faster on sparse m = 8n.
- **If Prim must build its adjacency lists**, Kruskal wins every sparse and structured case.
- **All derived predictions (§7.8–7.9) hold exactly** in operation counts. Large swings in counts give much smaller swings in time.
- **Prim's start vertex hardly matters**: under 1.1% difference, except a path graph (13%).
- **Timings are statistically reliable**: 120 runs per graph, 95% CI within ±2% of the median for 92% of graphs, and the two nodes agree to 0.1% (median).

## Repo

```
src/      C++17: graph, indexed heap, union-find, prim, kruskal, generators, validation,
          tests.cpp (correctness), bench.cpp (experiment driver -> CSV)
scripts/  run_experiments.py (runs everything, records environment), analyze.py (tables, CIs, plots)
cluster/  rocs_mst.sbatch (one full run on one ROCS CPU node)
results/runs/<jobid>/   raw CSVs per job;  results/runs/{tables,figures}/  analysis output
```

To reproduce:
```sh
for n in 42 44; do for i in 1 2; do
  sbatch -J mst-$n --nodelist=mcnode$n --dependency=singleton cluster/rocs_mst.sbatch; done; done
python3 scripts/analyze.py          # pools results/runs/*/
```
Each job refuses to measure unless all 55,305 correctness checks pass. Every measured graph is also verified:
both outputs must be valid spanning trees with equal totals.

## What is compared

| | Prim | Kruskal |
|---|---|---|
| Implementation | eager, indexed binary heap, decrease-key | `std::sort` + union-find (size + path compression) |
| Theory (time) | O((n+m) log n) | O(m log m + m α(n)) |
| Main work | n extract-min, 2m adjacency scans, ≤ m decrease-keys | sort m edges, then check a prefix |

Both bounds are Θ(m log n) for connected graphs. Which one is faster depends on constants and memory
behavior, so the report expected no universal winner.

**Method.** One untimed warm-up, then 30 timed runs per graph and algorithm, in alternating order. Executions under
10 ms are batched. Each graph is run in 4 jobs, so it gets 120 runs. Per graph we report the median with a
nonparametric 95% CI. A win is called only if the CI of the paired ratio t_Prim/t_Kruskal excludes 1. This changes
the report's 5 runs, following Maricq et al., OSDI'18. Two timing boundaries are used:
- **core**: input already in each algorithm's format.
- **total**: Prim also builds its adjacency lists.

## Experiments, expectations, results

| Experiment | Expectation | Result |
|---|---|---|
| **Matrix** (§7.1): sparse n = 10²–10⁵, m = 2n/4n/8n; dense n = 100–2000, d = 10–60%; path/star/grid; 10 graphs each | same Θ(m log n); winner depends on constants | Prim wins dense; Kruskal wins low m/n and structured; see below |
| **Weights** (§7.3): uniform [1,10⁶] / [1,10] / all equal | ties change work, not optimality | large effect (dense n = 1000): all-equal makes Prim 4× faster (decreases 5,896 → 999) and Kruskal 2.2× faster; [1,10] makes Kruskal 40% slower |
| **Exp 1, bridge**: two k-cliques, bridge weight 0 vs m | Kruskal checks n−1 vs m edges (999 vs 249,501 at k = 500) | **exact**. Checking phase 66× longer, total time +3%: sorting dominates |
| **Exp 2, key decreases**: K_n, same weights placed two ways | n−1 vs m decreases (999 vs 499,500) | **exact**. Prim time ×1.9 only |
| **Exp 3, adjacency order**: star, root scanned in increasing vs decreasing order | 0 vs many upward swaps | **exact** (0 vs 1.57 M at n = 10⁵). Time 8.3 vs 12.1 ms |
| **Exp 4, tie rule**: K_n, all weights 1 | endpoint order: n−1 checks, 0 rejections | **exact**. Random ties: 2,587 rejections; 4.4× slower, mostly the sort |
| **Start vertex** (§7.10): 8 starts on 5 graphs | same n and 2m work; decreases may vary | decreases vary ≤ 3.4%; time < 1.1%, path 13% |

### Main matrix (core time ratio, median of 10 graphs; < 1 = Prim faster)

| Family | n | Ratio | Winner |
|---|---|---|---|
| dense d = 10 / 30 / 60% | 2000 | 0.13 / 0.095 / 0.084 | Prim |
| sparse m = 2n / 4n / 8n | 10⁵ | 2.20 / 1.28 / 0.76 | Kruskal / Kruskal / Prim |
| star / grid / path | ≈10⁵ | 3.01 / 1.72 / 0.90 | Kruskal / Kruskal / Prim |

Ties (CI includes 1): sparse m = 2n at n = 100; total time for sparse m = 8n at n = 10⁵ and for dense d = 10% at n = 300.

![Paired ratio](results/runs/figures/matrix_ratio.png)

## Theory vs. measurement

- **Prim's key decreases are far below the worst case m.** Measured counts fit n·(1 + ln(m/n)) within 3% at large n.
  This is consistent with the known O(n log(m/n)) expectation for random weights. At dense d = 60%, n = 2000, only
  1.2% of edges trigger a decrease. Prim scans edges cheaply and rarely touches the heap, while Kruskal must sort all
  m edges. This explains Prim's dense-graph advantage.
- **Normalized time t/(m log₂ n) is not flat** (figure below). Kruskal steps from about 2.2 to 5.2 ns once the data
  outgrows cache (n ≥ 10⁴), then stays flat. Prim on sparse m = 2n keeps rising (2.4 → 11.4 ns): its heap accesses are
  random and miss cache. The asymptotic bounds hold, but memory behavior decides the constant.
- **Counts are a poor proxy for time.** 250× more edge checks (Exp 1) or 500× more decreases (Exp 2) cost +3% and ×1.9.
- **Memory** (sparse m = 8n, n = 10⁵): Kruskal's workspace is 9.9 MiB, mostly the sorted copy. Prim needs 1.5 MiB of
  workspace plus 14.5 MiB of adjacency lists.

![Normalized time](results/runs/figures/matrix_normalized.png)

## Controlled experiments

![Exp 1](results/runs/figures/bridge.png)
![Exp 2](results/runs/figures/decrease.png)
![Exp 3](results/runs/figures/adjorder.png)
![Exp 4](results/runs/figures/ties.png)
![Start vertex](results/runs/figures/start.png)

Other figures: `matrix_sparse`, `matrix_dense`, `matrix_structured`, `weights`, `memory` in `results/runs/figures/`.
Tables (with CIs, decided-share, node-to-node spread): `results/runs/tables/`.

## Limits

- One CPU model, one compiler and flags, no node reboots between runs.
- The random graphs come from a spanning tree plus added edges, which is not uniform over connected graphs.
- The start-vertex study uses one graph per family. The path's 13% effect is not explained yet; memory locality is
  the likely cause, but it is unverified.
