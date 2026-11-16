#!/usr/bin/env python3
"""Fit D5 phase models to production timing and deterministic replay features."""
import argparse
import csv
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import mean

import numpy as np
from scipy.optimize import nnls

HOLDOUT = 20260932


def read(path):
    with path.open(newline="") as source:
        return list(csv.DictReader(source))


def fit(name, rows, response, terms):
    usable = [row for row in rows if float(row[response]) >= 0]
    train = [row for row in usable if int(row["seed"]) != HOLDOUT]
    holdout = [row for row in usable if int(row["seed"]) == HOLDOUT]
    x = np.array([[feature(row) for _, feature in terms] for row in train])
    y = np.array([float(row[response]) for row in train])
    scale = np.linalg.norm(x, axis=0)
    design = x / np.where(scale == 0, 1, scale)
    if np.linalg.matrix_rank(design) != len(terms):
        raise ValueError(f"rank-deficient design for {name}")
    beta = nnls(design, y)[0] / scale
    hx = np.array([[feature(row) for _, feature in terms] for row in holdout])
    hy = np.array([float(row[response]) for row in holdout])
    predicted = hx @ beta
    denominator = np.abs(hy).sum()
    return {
        "coefficients_ns": dict(zip((key for key, _ in terms), map(float, beta))),
        "training_rows": len(train),
        "task4_training_rows": sum(row["source"] == "task4" for row in train),
        "holdout_rows": len(holdout),
        "condition_number": float(np.linalg.cond(design)),
        "holdout_wape_pct": float(100 * np.abs(predicted - hy).sum() / denominator),
        "holdout_measured_mean_ns": float(hy.mean()),
        "holdout_predicted_mean_ns": float(predicted.mean()),
    }


def col(name):
    return lambda row: float(row[name])


def one(_row):
    return 1.0


def scaled_log(value):
    return value * math.log2(max(1, value))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("features", type=Path)
    args = parser.parse_args()
    static = read(args.features / "static_features.csv")
    updates = read(args.features / "update_features.csv")
    base = [("intercept", one), ("V", col("n"))]
    static_base = base + [("scanned_edge", col("scans"))]
    sweep_base = base + [("E", col("m"))]
    models = {}
    for algo in ("A_kahn_queue", "A_kahn_heap", "B_dfs"):
        terms = static_base[:]
        if algo == "A_kahn_heap":
            terms.append(("H", col("heap_work")))
        rows = [row for row in static if row["algo"] == algo]
        models[algo] = fit(algo, rows, "time_ns", terms)
    models["A_order"] = fit("A_order", updates, "a_order_ns",
                            sweep_base + [("VlogV", lambda r: scaled_log(float(r["n"])))])
    models["A_cp"] = fit("A_cp", updates, "a_cp_ns", sweep_base)
    b_order_terms = [
        ("intercept", one), ("degree_min", col("degree")), ("k", col("k")),
        ("e", col("e")), ("klogk", lambda r: scaled_log(float(r["k"]))),
    ]
    models["B_order"] = fit("B_order", updates, "b_order_ns", b_order_terms)
    b_cp_terms = [
        ("intercept", one), ("p", col("p")), ("s", col("s")),
        ("plogp", lambda r: scaled_log(float(r["p"]))),
        ("ulogV", lambda r: float(r["u"]) * math.log2(float(r["n"]))),
    ]
    models["B_cp"] = fit("B_cp", updates, "b_cp_ns", b_cp_terms)

    by_size = defaultdict(list)
    for row in updates:
        if int(row["seed"]) == HOLDOUT:
            by_size[int(row["n"])].append(row)

    def estimate(model, terms, row):
        coefficients = models[model]["coefficients_ns"]
        return sum(coefficients[key] * feature(row) for key, feature in terms)

    comparisons = {}
    for n, rows in sorted(by_size.items()):
        start = min(int(row["m"]) for row in rows) - 1
        order_i = mean(estimate("B_order", b_order_terms, row) for row in rows)
        cp_i = mean(estimate("B_cp", b_cp_terms, row) for row in rows)
        a_order = models["A_order"]["coefficients_ns"]
        a_cp = models["A_cp"]["coefficients_ns"]
        order_a = a_order["intercept"] + a_order["V"] * n + a_order["E"] * start + a_order["VlogV"] * scaled_log(n)
        cp_a = a_cp["intercept"] + a_cp["V"] * n + a_cp["E"] * start
        measured_a_order = mean(float(row["a_order_ns"]) for row in rows)
        measured_b_order = mean(float(row["b_order_ns"]) for row in rows)
        measured_a_cp = mean(float(row["a_cp_ns"]) for row in rows)
        measured_b_cp = mean(float(row["b_cp_ns"]) for row in rows)
        comparisons[n] = {
            "predicted_order_speedup_at_initial_E": order_a / order_i,
            "measured_order_phase_speedup": measured_a_order / measured_b_order,
            "predicted_complete_speedup_at_initial_E": (order_a + cp_a) / (order_i + cp_i),
            "measured_complete_speedup": (measured_a_order + measured_a_cp) / (measured_b_order + measured_b_cp),
            "predicted_batch_order_threshold": order_a / (order_i - a_order["E"])
            if order_i > a_order["E"] else None,
            "predicted_batch_complete_threshold": (order_a + cp_a) / (order_i + cp_i - a_order["E"] - a_cp["E"])
            if order_i + cp_i > a_order["E"] + a_cp["E"] else None,
        }
    heap = read(args.features / "indexed_heap.csv")
    depth = np.array([float(row["depth"]) for row in heap])
    per_update = np.array([int(row["total_ns"]) / int(row["updates"]) for row in heap])
    baseline = per_update[depth == 0].mean()
    per_level = nnls(depth[:, None], per_update - baseline)[0][0]
    fitted_heap = {
        "intercept_ns_per_update": float(baseline),
        "ns_per_sift_level": float(per_level),
        "batches": len(heap),
        "updates_per_batch": int(heap[0]["updates"]),
        "mean_absolute_error_ns": float(np.abs(baseline + depth * per_level - per_update).mean()),
    }
    print(json.dumps({
        "holdout_seed": HOLDOUT, "models": models, "indexed_heap_control": fitted_heap,
        "comparisons": comparisons,
    }, indent=2))


if __name__ == "__main__":
    main()
