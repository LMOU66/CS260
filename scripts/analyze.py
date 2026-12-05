"""Summarize raw measurements and draw the planned plots (report Section 9.1).

    py scripts/analyze.py                  # reads results/runs/*/, writes results/runs/tables, .../figures
    py scripts/analyze.py results/pilot    # reads results/pilot/,  writes results/pilot/tables, ...

Each subdirectory of the input is one job (one node, one time); its runs are pooled per graph.
Per graph: median of all timed runs with a nonparametric 95% CI (Maricq et al., OSDI'18), and the
same for the per-run paired ratio t_Prim / t_Kruskal. Per configuration: median and min-max across
the generated instances (seeds). With several jobs, between_jobs.csv shows node/time variability.
"""
import sys
from pathlib import Path

import matplotlib
import numpy as np
import pandas as pd

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

RES = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "results" / "runs"
TAB, FIG = RES / "tables", RES / "figures"
GRAPH = ["exp", "family", "variant", "weights", "n", "m", "seed", "start"]
CONFIG = ["exp", "family", "variant", "weights", "n", "m", "start"]  # a graph without its seed

# Fixed series identity: categorical slots in order, plus marker/line style as a second channel.
SLOTS = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac"]
SERIES = {
    ("prim", "core_ns"): ("Prim core", SLOTS[0], "o", "-"),
    ("prim", "total_ns"): ("Prim total (with adjacency build)", SLOTS[1], "s", "--"),
    ("kruskal", "core_ns"): ("Kruskal (core = total)", SLOTS[2], "^", "-"),
    ("kruskal", "sort_ns"): ("Kruskal copy + sort", SLOTS[3], "v", ":"),
    ("kruskal", "scan_ns"): ("Kruskal component checks", SLOTS[4], "D", ":"),
}
MARKERS, LINES = ["o", "s", "^", "D", "v"], ["-", "--", "-.", ":", "-"]
plt.rcParams.update({"axes.grid": True, "grid.color": "#e6e6e6", "grid.linewidth": 0.6,
                     "axes.spines.top": False, "axes.spines.right": False, "axes.axisbelow": True, "axes.edgecolor": "#9c9c9c",
                     "lines.linewidth": 2, "lines.markersize": 6, "legend.frameon": False, "font.size": 9})


def load(kind):
    files = sorted(f for f in RES.rglob(f"*_{kind}.csv") if TAB not in f.parents)
    return pd.concat([pd.read_csv(f).assign(job=f.parent.name) for f in files], ignore_index=True) \
        if files else pd.DataFrame()


def median_ci(v):
    """Nonparametric 95% CI of the median from order statistics (Le Boudec); NaN if too few runs."""
    v, n = np.sort(v), len(v)
    lo, hi = int(np.floor((n - 1.96 * np.sqrt(n)) / 2)), int(np.ceil(1 + (n + 1.96 * np.sqrt(n)) / 2))
    return (v[lo - 1], v[hi - 1]) if lo >= 1 and hi <= n else (np.nan, np.nan)


def per_graph(df):
    """Median of all timed runs of one graph (pooled over jobs) and its 95% CI."""
    g = df.groupby(GRAPH + ["algo", "metric"])
    out = g.agg(value=("value", "median"), run_min=("value", "min"), run_max=("value", "max"),
                runs=("value", "count"), batch=("batch", "first")).reset_index()
    out[["ci_lo", "ci_hi"]] = np.array([median_ci(v.to_numpy()) for _, v in g["value"]])
    return out


def across_seeds(df):
    return df.groupby(CONFIG + ["algo", "metric"], as_index=False)["value"].agg(
        median="median", lo="min", hi="max", graphs="count")


def draw(ax, s, x, label, color, marker, ls):
    s = s.sort_values(x)
    ax.errorbar(s[x], s["median"], yerr=[s["median"] - s["lo"], s["hi"] - s["median"]], label=label,
                color=color, marker=marker, linestyle=ls, capsize=2)


def save(fig, name, title):
    fig.suptitle(title, x=0.01, ha="left", fontsize=11)
    handles, labels = fig.axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=min(len(labels), 4), bbox_to_anchor=(0.5, -0.02))
    fig.tight_layout(rect=(0, 0.07, 1, 0.95))
    fig.savefig(FIG / f"{name}.png", dpi=150, bbox_inches="tight")
    plt.close(fig)
    print("figure", FIG / f"{name}.png")


def panels(k, width=4.2):
    fig, axes = plt.subplots(1, k, figsize=(width * k, 3.6), squeeze=False)
    return fig, axes[0]


# ------------------------------------------------------------------ timing figures
def time_vs_size(ts, exp, family, panel_col, x, keys, name, title):
    d = ts[(ts.exp == exp) & (ts.family.isin(family if isinstance(family, list) else [family]))]
    if d.empty:
        return
    groups = sorted(d[panel_col].unique(), key=lambda v: (str(type(v)), v))
    fig, axes = panels(len(groups))
    for ax, p in zip(axes, groups):
        for key in keys:
            s = d[(d[panel_col] == p) & (d.algo == key[0]) & (d.metric == key[1])]
            if not s.empty:
                draw(ax, s.assign(median=s["median"] / 1e6, lo=s.lo / 1e6, hi=s.hi / 1e6), x, *SERIES[key])
        ax.set(xscale="log", yscale="log", xlabel=x, ylabel="time (ms)", title=f"{panel_col} = {p}")
    save(fig, name, title)


def ratio_figure(ratios):
    d = ratios[ratios.exp == "matrix"]
    if d.empty:
        return
    fams = [("sparse", ["sparse"]), ("dense", ["dense"]), ("structured", ["path", "star", "grid"])]
    fig, axes = plt.subplots(2, 3, figsize=(12.6, 6.4))
    for row, metric in enumerate(["core_ns", "total_ns"]):
        for col, (title, members) in enumerate(fams):
            ax, s = axes[row][col], d[(d.metric == metric) & d.family.isin(members)]
            series = sorted(s.family.unique()) if title == "structured" else sorted(s.variant.unique())
            for i, v in enumerate(series):
                part = s[(s.family == v) if title == "structured" else (s.variant == v)]
                draw(ax, part, "n", v, SLOTS[i], MARKERS[i], LINES[i])
            ax.axhline(1, color="#6b6b6b", linewidth=1)
            ax.set(xscale="log", xlabel="n", ylabel="t_Prim / t_Kruskal", title=f"{title}, {metric[:-3]} time")
            ax.legend(fontsize=8)
    fig.suptitle("Paired ratio per graph (< 1 favors Prim, > 1 favors Kruskal)", x=0.01, ha="left")
    fig.tight_layout()
    fig.savefig(FIG / "matrix_ratio.png", dpi=150, bbox_inches="tight")
    plt.close(fig)
    print("figure", FIG / "matrix_ratio.png")


def weights_figure(ts):
    d = ts[ts.exp == "weights"]
    if d.empty:
        return
    order = ["uniform", "small", "equal"]
    fams = sorted(d.family.unique())
    fig, axes = panels(len(fams))
    for ax, fam in zip(axes, fams):
        for key in [("prim", "core_ns"), ("kruskal", "core_ns")]:
            s = d[(d.family == fam) & (d.algo == key[0]) & (d.metric == key[1])].copy()
            s["x"] = s.weights.map(order.index)
            draw(ax, s.assign(median=s["median"] / 1e6, lo=s.lo / 1e6, hi=s.hi / 1e6), "x", *SERIES[key])
        ax.set(xticks=range(3), xticklabels=order, ylabel="time (ms)", title=fam)
    save(fig, "weights", "Weight-distribution sensitivity (Section 7.3)")


# ------------------------------------------------------------------ controlled experiments
def controlled_figure(ts, cs, exp, spec, title):
    """spec: list of (source, algo, metric, ylabel). One panel each; one series per variant."""
    if ts[ts.exp == exp].empty and cs[cs.exp == exp].empty:
        return
    fig, axes = panels(len(spec), 3.6)
    for ax, (source, algo, metric, ylabel) in zip(axes, spec):
        d = (ts if source == "time" else cs)
        d = d[(d.exp == exp) & (d.algo == algo) & (d.metric == metric)]
        scale = 1e6 if source == "time" else 1
        for i, v in enumerate(sorted(d.variant.unique())):
            s = d[d.variant == v]
            draw(ax, s.assign(median=s["median"] / scale, lo=s.lo / scale, hi=s.hi / scale), "n", v,
                 SLOTS[i], MARKERS[i], LINES[i])
        ax.set(xscale="log", yscale="symlog" if source == "count" else "log", xlabel="n", ylabel=ylabel,
               title=f"{algo} {metric}")
        if source == "count":
            ax.set_ylim(0, max(1, ax.get_ylim()[1]))  # counts can be exactly 0 (symlog keeps them visible)
    save(fig, exp, title)


def start_figure(tg, cs):
    d = tg[(tg.exp == "start") & (tg.metric == "core_ns")]
    if d.empty:
        return
    fams = sorted(d.family.unique())
    fig, axes = plt.subplots(2, len(fams), figsize=(3.6 * len(fams), 6.2), squeeze=False)
    for col, fam in enumerate(fams):
        s = d[d.family == fam].sort_values("start")
        x = np.arange(len(s))
        ax = axes[0][col]
        ax.errorbar(x, s.value / 1e6, yerr=[(s.value - s.ci_lo) / 1e6, (s.ci_hi - s.value) / 1e6],
                    color=SLOTS[0], marker="o", linestyle="none", capsize=2)
        ax.set(xticks=x, xticklabels=s.start.astype(str), ylabel="Prim core time (ms)", title=f"{fam}: median, 95% CI")
        c = cs[(cs.exp == "start") & (cs.family == fam) & (cs.metric == "key_decreases")].sort_values("start")
        axes[1][col].bar(np.arange(len(c)), c["median"], color=SLOTS[0], width=0.6)
        axes[1][col].tick_params(axis="x", labelrotation=45)
        axes[0][col].tick_params(axis="x", labelrotation=45)
        axes[1][col].set(xticks=np.arange(len(c)), xticklabels=c.start.astype(str), xlabel="start vertex",
                         ylabel="successful key decreases")
    fig.suptitle("Prim starting-vertex sensitivity (Section 7.10)", x=0.01, ha="left")
    fig.tight_layout()
    fig.savefig(FIG / "start.png", dpi=150, bbox_inches="tight")
    plt.close(fig)
    print("figure", FIG / "start.png")


def memory_figure(cs):
    d = cs[(cs.exp == "matrix") & (cs.family == "sparse")]
    if d.empty:
        return
    parts = [("prim", "input_bytes", "shared edge list (input)"), ("prim", "repr_bytes", "Prim adjacency lists"),
             ("prim", "work_bytes", "Prim workspace"), ("kruskal", "work_bytes", "Kruskal workspace (incl. copy)")]
    variants = sorted(d.variant.unique())
    fig, axes = panels(len(variants))
    for ax, v in zip(axes, variants):
        for i, (algo, metric, label) in enumerate(parts):
            s = d[(d.variant == v) & (d.algo == algo) & (d.metric == metric)]
            draw(ax, s.assign(median=s["median"] / 2**20, lo=s.lo / 2**20, hi=s.hi / 2**20), "n", label,
                 SLOTS[i], MARKERS[i], LINES[i])
        ax.set(xscale="log", yscale="log", xlabel="n", ylabel="reserved MiB", title=f"sparse, {v}")
    save(fig, "memory", "Reserved storage of major arrays (Section 7.7)")


# ------------------------------------------------------------------ main
def main():
    TAB.mkdir(parents=True, exist_ok=True)
    FIG.mkdir(parents=True, exist_ok=True)
    t, c = load("time"), load("count")
    if t.empty and c.empty:
        sys.exit(f"no *_time.csv / *_count.csv in {RES}")

    tg = pd.DataFrame(columns=GRAPH + ["algo", "metric", "value", "run_min", "run_max", "runs", "batch",
                                       "ci_lo", "ci_hi"])
    ts = ratios = pd.DataFrame(columns=CONFIG + ["algo", "metric", "median", "lo", "hi", "graphs"])
    if not t.empty:
        tg = per_graph(t)
        ts = across_seeds(tg)
        # Paired ratio per timed run: same job, same run index (adjacent in time, alternating order).
        p = t[(t.algo == "prim") & t.metric.isin(["core_ns", "total_ns"])]
        k = t[(t.algo == "kruskal") & (t.metric == "core_ns")][GRAPH + ["job", "run", "value"]]  # total = core
        r = p.merge(k, on=GRAPH + ["job", "run"], suffixes=("_p", "_k"))
        rg = per_graph(r.assign(value=r.value_p / r.value_k, algo="prim/kruskal"))
        rg["decided"] = (rg.ci_hi < 1) | (rg.ci_lo > 1)  # CI excludes a tie
        ratios = across_seeds(rg).merge(
            rg.groupby(CONFIG + ["algo", "metric"], as_index=False).decided.mean(), on=CONFIG + ["algo", "metric"])
        rg.to_csv(TAB / "ratio_per_graph.csv", index=False)
        width = (tg.ci_hi - tg.ci_lo) / tg.value / 2
        print(f"{t.job.nunique()} job(s), {tg.runs.median():.0f} runs per graph; CI half-width <= 2% / 5% "
              f"of the median: {(width <= .02).mean():.1%} / {(width <= .05).mean():.1%} of graphs; "
              f"paired ratio decided (CI excludes 1): {rg.decided.mean():.1%} of graphs")
        if t.job.nunique() > 1:
            j = t.groupby(GRAPH + ["algo", "metric", "job"]).value.median().unstack("job")
            j["job_spread"] = j.max(axis=1) / j.min(axis=1) - 1
            j.reset_index().to_csv(TAB / "between_jobs.csv", index=False)
            print("between-job spread of per-graph medians (max/min - 1):",
                  j.job_spread.quantile([.5, .9, .99]).round(3).to_dict())
        norm = tg[tg.metric == "core_ns"].copy()
        norm["value"] = norm.value / (norm.m * np.log2(norm.n))
        tg.to_csv(TAB / "timing_per_graph.csv", index=False)
        ts.to_csv(TAB / "timing_summary.csv", index=False)
        ratios.to_csv(TAB / "ratio_summary.csv", index=False)
        across_seeds(norm).to_csv(TAB / "normalized_time_summary.csv", index=False)
    cs = across_seeds(c) if not c.empty else pd.DataFrame(columns=ts.columns)
    cs.to_csv(TAB / "counts_summary.csv", index=False)
    print("tables in", TAB)

    main_keys = [("prim", "core_ns"), ("prim", "total_ns"), ("kruskal", "core_ns")]
    time_vs_size(ts, "matrix", "sparse", "variant", "n", main_keys, "matrix_sparse",
                 "Sparse connected: runtime vs n at fixed m/n")
    time_vs_size(ts, "matrix", "dense", "n", "m", main_keys, "matrix_dense",
                 "Dense connected: runtime vs m at fixed n")
    time_vs_size(ts, "matrix", ["path", "star", "grid"], "family", "n", main_keys, "matrix_structured",
                 "Structured families: runtime vs n")
    if not t.empty:
        ns = across_seeds(norm)
        d = ns[(ns.exp == "matrix") & (ns.family == "sparse")]
        if not d.empty:
            fig, axes = panels(d.variant.nunique())
            for ax, v in zip(axes, sorted(d.variant.unique())):
                for key in [("prim", "core_ns"), ("kruskal", "core_ns")]:
                    draw(ax, d[(d.variant == v) & (d.algo == key[0])], "n", *SERIES[key])
                ax.set(xscale="log", xlabel="n", ylabel="ns / (m log2 n)", title=f"variant = {v}")
            save(fig, "matrix_normalized", "Normalized core time t / (m log2 n), sparse family")
    ratio_figure(ratios)
    weights_figure(ts)
    memory_figure(cs)
    controlled_figure(ts, cs, "bridge", [("count", "kruskal", "edge_checks", "edges checked"),
                                         ("time", "kruskal", "core_ns", "ms"),
                                         ("time", "kruskal", "sort_ns", "ms"),
                                         ("time", "kruskal", "scan_ns", "ms")],
                      "Experiment 1: one bridge controls Kruskal's stopping point")
    controlled_figure(ts, cs, "decrease", [("count", "prim", "key_decreases", "successful decreases"),
                                           ("count", "prim", "heap_cmp_decrease", "comparisons in decrease-key"),
                                           ("count", "prim", "heap_swap_decrease", "swaps in decrease-key"),
                                           ("time", "prim", "core_ns", "ms")],
                      "Experiment 2: same weight multiset, few or many Prim updates")
    controlled_figure(ts, cs, "adjorder", [("count", "prim", "heap_cmp_decrease", "comparisons in decrease-key"),
                                           ("count", "prim", "heap_swap_decrease", "swaps in decrease-key"),
                                           ("time", "prim", "core_ns", "ms")],
                      "Experiment 3: adjacency order changes work inside decrease-key")
    controlled_figure(ts, cs, "ties", [("count", "kruskal", "edge_checks", "edges checked"),
                                       ("count", "kruskal", "rejected", "cycle rejections"),
                                       ("count", "kruskal", "sort_cmp", "sort comparisons"),
                                       ("time", "kruskal", "core_ns", "ms")],
                      "Experiment 4: does an equal-weight result depend on the tie rule?")
    start_figure(tg, cs)


if __name__ == "__main__":
    main()
