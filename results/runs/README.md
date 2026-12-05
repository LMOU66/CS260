# Results: what is in this folder

This folder holds the measurements behind [REPORT.md](../../REPORT.md), plus the figures and tables made from them.
No background in the project is needed to read it.

## The project in four sentences

We are given a network of points with a cost on each link, for example buildings and cable costs. A **minimum
spanning tree (MST)** is the cheapest set of links that still connects every point. Two classic algorithms find it:
- **Prim** grows one tree outward from a start point.
- **Kruskal** sorts all links by cost and keeps each one that does not close a loop.

Both always find an equally cheap answer, so we measure **which one is faster, and why**, on many kinds of networks.

Words used below:
- **n**: number of points (vertices).
- **m**: number of links (edges).
- **dense**: a large fraction of all possible links exist.
- **sparse**: few links per point.
- **seed**: the number that fixes one randomly generated network. Each setting uses 10 seeds, so 10 different networks.

## Where the numbers come from

Four runs of the full benchmark: jobs `94067`, `94068` on node mcnode42 and `94069`, `94070` on node mcnode44.
All are on the KAUST ROCS cluster, AMD EPYC 9754, single core.
- Each network is timed 30 times per run, so 120 times in total.
- Before timing, every answer is checked to be a correct MST.
- The code is this commit. `environment.json` lists `code_revision` as the parent commit, because the jobs ran before
  these changes were committed.

## Figures (`figures/`)

How to read them:
- Most axes are **logarithmic**: each grid step is ×10.
- A dot is the **median over the 10 random networks**.
- Error bars show the **range (min–max) over those 10 networks**, so short bars mean the result is consistent.
- "Core" time starts with each algorithm's input already prepared. "Total" time also counts the time Prim spends
  building its adjacency lists (a per-point list of neighbors).

| File | What it shows | Main takeaway |
|---|---|---|
| `matrix_ratio.png` | **Start here.** Prim's time ÷ Kruskal's time on the same network. Below the gray line at 1, Prim is faster; above it, Kruskal is. Columns: sparse, dense, structured. Rows: core, total time. | Prim wins on dense networks, Kruskal on sparse and structured ones. |
| `matrix_sparse.png` | Time vs n for sparse networks, one panel per links-per-point ratio (m = 2n, 4n, 8n). | Kruskal is faster at 2n; the lines meet and cross as links per point grow. |
| `matrix_dense.png` | Time vs m for dense networks, one panel per n. | Prim stays well below Kruskal. |
| `matrix_structured.png` | Time vs n for regular shapes: path (a chain), star (one hub), grid. | Kruskal wins clearly on stars and grids. |
| `matrix_normalized.png` | Time divided by m·log₂n. Theory says this should stay roughly flat. | It isn't flat: memory/cache effects change the cost per operation as networks grow. |
| `weights.png` | Time for three cost patterns: uniform costs, costs in [1,10] (many ties), all costs equal. | Cost patterns matter. Equal costs make both algorithms much faster. |
| `memory.png` | Memory reserved by each part (input, Prim's lists, each algorithm's workspace), sparse networks. | Prim's adjacency lists are the largest item. Kruskal's main cost is its sorted copy of the links. |
| `bridge.png` | Experiment 1: two dense clusters joined by one link, which is either the cheapest or the most expensive. Panels: links Kruskal checks; its total, sorting and checking times. | Up to 250× more checks but almost the same total time, because sorting dominates. |
| `decrease.png` | Experiment 2: the same costs arranged so Prim updates its priority queue rarely ("few") or constantly ("many"). | 500× more updates make Prim only about 2× slower. |
| `adjorder.png` | Experiment 3: a star network whose neighbors are visited cheapest-first or most-expensive-first. Panels: heap comparisons and swaps, time. | Same answer and update count, but one order needs zero heap swaps; the other needs millions and costs 45% more time. |
| `ties.png` | Experiment 4: all costs equal; ties broken in a fixed or a random order. | Random tie order makes Kruskal reject many more links and sort 4.4× slower. |
| `start.png` | Prim started from 8 different points on 5 networks. Top: time, with error bars = 95% confidence interval. Bottom: priority-queue updates. | The start point barely matters (under 1.1%), except on the path network (13%). |

## Data files

### Raw measurements: `<jobid>/` (one folder per run)

These are needed to redraw everything. One pair of files per experiment, `<experiment>_time.csv` and
`<experiment>_count.csv`. The experiments are `matrix`, `weights`, `bridge`, `decrease`, `adjorder`, `ties` and
`start`. Every row has these columns:

| Column | Meaning |
|---|---|
| `exp`, `family`, `variant`, `weights` | Which experiment and network type (for example `matrix`, `sparse`, `m=4n`, `uniform`). |
| `n`, `m`, `seed` | Network size and which random instance it is. |
| `start` | Prim's start point (0 unless the experiment varies it). |
| `algo` | `prim` or `kruskal`. |
| `metric` | What was measured (see below). |
| `run` | Timed repetition 1–30; `0` for counts. |
| `batch` | How many back-to-back executions were averaged in this run. Very fast executions are repeated to reach 10 ms. |
| `value` | The measurement: nanoseconds per execution for timings, or a count or bytes. |

Timing metrics (`*_time.csv`):

| Metric | Meaning |
|---|---|
| `core_ns` | Algorithm time. |
| `total_ns` | Prim only: time including building its adjacency lists. |
| `sort_ns` | Kruskal's sorting step on its own. |
| `scan_ns` | Kruskal's link-checking step on its own. |

Count metrics (`*_count.csv`) are deterministic, so they are identical in every run:
- **Prim:**
  - `extractions`, `adj_inspections`, `key_decreases` (priority-queue updates);
  - `heap_cmp_*` / `heap_swap_*`: comparisons and swaps inside the heap during `build`, `extract` or `decrease`.
- **Kruskal:** `sort_cmp`, `edge_checks`, `rejected` (links that would close a loop), `links`, `uf_traversals`.
- **Both:**
  - `input_bytes`, `repr_bytes`, `work_bytes`, `out_bytes`: memory reserved;
  - `total_weight`: the MST cost, which is equal for both algorithms.

Each folder also has:
- `environment.json`: machine, compiler, flags, settings, code revision.
- `lscpu.txt`: CPU details.
- `../mst-<node>-<jobid>.out`: the job log.

### Summary tables: `tables/` (made by `analyze.py`; ready to open in a spreadsheet)

Some terms used in these tables:
- **median**: the middle value.
- **95% CI** (`ci_lo`–`ci_hi`): the range that contains the true median with 95% confidence. It is computed from
  the sorted runs, without assuming any distribution.
- **lo/hi**: min and max over the 10 random networks.

| File | One row per | Contents |
|---|---|---|
| `timing_per_graph.csv` | network × algorithm × timing metric | Median of the 120 runs (`value`), min/max run, `runs`, `ci_lo`/`ci_hi`. |
| `timing_summary.csv` | setting × algorithm × metric | Median and lo/hi over the 10 networks. |
| `ratio_per_graph.csv` | network × timing metric | Prim ÷ Kruskal, paired run by run, with 95% CI. `decided` = True when the CI excludes 1, a real win rather than a tie. |
| `ratio_summary.csv` | setting × timing metric | Median ratio, lo/hi over networks, and `decided`: the share of the 10 networks with a real winner. |
| `counts_summary.csv` | setting × algorithm × count metric | Median and lo/hi over the 10 networks. |
| `normalized_time_summary.csv` | setting × algorithm | Core time ÷ (m·log₂n), as plotted in `matrix_normalized.png`. |
| `between_jobs.csv` | network × algorithm × metric | Median in each of the 4 runs, and `job_spread` = max/min − 1. This checks that the nodes and runs agree (median spread 0.7%). |

## Redraw the figures

```sh
pip install --user pandas matplotlib
python3 scripts/analyze.py      # reads results/runs/<jobid>/, rewrites tables/ and figures/
```
To produce new data, see the repository [README](../../README.md) and `cluster/rocs_mst.sbatch`.
