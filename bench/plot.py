#!/usr/bin/env python3
"""bench/plot.py -- figures and crossover table from results/raw/*.csv.

Every plotted point is the mean over repetitions (seeds); error bars are one sample standard
deviation. If results/model_params.json exists, the predicted curves from the cost model are
drawn on the same axes (see docs/derivations / REPORT.md section 9 for the model).
"""
import argparse, csv, json, os, collections, statistics as st
try:
    import matplotlib
except ImportError:
    raise SystemExit("plot.py needs matplotlib: pip install matplotlib")
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def read(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def mean_sd(xs):
    return (st.mean(xs), st.stdev(xs) if len(xs) > 1 else 0.0)


def fig_skew(rows, out, params):
    # one point per (alpha, algo): mean over reps of time
    by = collections.defaultdict(lambda: collections.defaultdict(list))
    n = rows[0]["n"]; m = rows[0]["m"]
    for r in rows:
        by[r["algo"]][float(r["alpha"])].append(int(r["time_ns"]) / 1e6)
    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    for algo, d in sorted(by.items()):
        alphas = sorted(d)
        ms = [mean_sd(d[a]) for a in alphas]
        ax.errorbar(alphas, [x[0] for x in ms], yerr=[x[1] for x in ms], marker="o", capsize=3, label=algo)
        if params and algo in params.get("skew_pred_ms", {}):
            ax.plot(alphas, [params["skew_pred_ms"][algo]] * len(alphas), "--", label=algo + " (predicted)")
    ax.set_xlabel("in-degree skew exponent alpha (0 = uniform)")
    ax.set_ylabel("time per run (ms)")
    ax.set_title(f"Structure A vs B as in-degree skew grows (V={n}, E={m})")
    ax.legend(fontsize=8)
    ax.grid(alpha=0.3)
    fig.tight_layout(); fig.savefig(os.path.join(out, "fig_skew_time.png"), dpi=150); plt.close(fig)


def fig_incr(rows, out, params):
    sizes = sorted({int(r["n"]) for r in rows})
    # per-n, per-rep means; then mean +- sd across reps
    per = collections.defaultdict(lambda: collections.defaultdict(lambda: collections.defaultdict(list)))
    for r in rows:
        n, rep = int(r["n"]), int(r["rep"])
        per[n][rep]["aff"].append(int(r["affected_vertices"]))
        if int(r["a_order_only_ns"]) >= 0:
            per[n][rep]["inc"].append(int(r["b_order_only_ns"]) / 1e3)
            per[n][rep]["full"].append(int(r["a_order_only_ns"]) / 1e3)
    def agg(key):
        return [mean_sd([st.mean(per[n][rep][key]) for rep in per[n]]) for n in sizes]
    aff, inc, full = agg("aff"), agg("inc"), agg("full")

    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    ax.errorbar(sizes, [a[0] for a in aff], yerr=[a[1] for a in aff], marker="o", capsize=3, label="mean affected region |dF|+|dB|")
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlabel("number of tasks V (log)"); ax.set_ylabel("vertices reordered per insertion (log)")
    ax.set_title("Affected-region size per inserted edge")
    ax.legend(fontsize=8); ax.grid(alpha=0.3, which="both")
    fig.tight_layout(); fig.savefig(os.path.join(out, "fig_incr_region.png"), dpi=150); plt.close(fig)

    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    ax.errorbar(sizes, [a[0] for a in inc], yerr=[a[1] for a in inc], marker="o", capsize=3, label="B ordering update (Pearce-Kelly)")
    ax.errorbar(sizes, [a[0] for a in full], yerr=[a[1] for a in full], marker="s", capsize=3, label="A ordering update (Kahn heap)")
    if params and "full_us_per_VE" in params:
        ax.plot(sizes, [params["full_us_per_VE"] * 5 * n for n in sizes], "--", label="A, predicted c(V+E)")
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlabel("number of tasks V (log)"); ax.set_ylabel("time per inserted edge (us, log)")
    ax.set_title("Ordering-only cost per insertion")
    ax.legend(fontsize=8); ax.grid(alpha=0.3, which="both")
    fig.tight_layout(); fig.savefig(os.path.join(out, "fig_incr_time.png"), dpi=150); plt.close(fig)

    # crossover (batch framing): m* = full recompute time / mean incremental time per insertion
    with open(os.path.join(out, "crossover.csv"), "w") as f:
        f.write("n,mean_inc_us,mean_full_us,m_star,mean_affected\n")
        for n, a, i, fu in zip(sizes, aff, inc, full):
            f.write(f"{n},{i[0]:.4f},{fu[0]:.4f},{fu[0] / i[0]:.1f},{a[0]:.3f}\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--raw", default="results/raw"); ap.add_argument("--out", default="results/figures")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    pj = os.path.join(os.path.dirname(a.raw.rstrip("/")), "model_params.json")
    params = json.load(open(pj)) if os.path.exists(pj) else None
    if os.path.exists(os.path.join(a.raw, "skew.csv")): fig_skew(read(os.path.join(a.raw, "skew.csv")), a.out, params)
    if os.path.exists(os.path.join(a.raw, "incr.csv")): fig_incr(read(os.path.join(a.raw, "incr.csv")), a.out, params)


if __name__ == "__main__":
    main()
