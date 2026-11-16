#!/usr/bin/env python3
"""Print benchmark means and component breakdowns as Markdown tables."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import mean


def read_rows(directory, name):
    with (directory / name).open(newline="") as source:
        return list(csv.DictReader(source))


def table(headers, rows):
    print("| " + " | ".join(headers) + " |")
    print("| " + " | ".join("---" for _ in headers) + " |")
    for row in rows:
        print("| " + " | ".join(map(str, row)) + " |")


def summarize(raw):
    skew = defaultdict(list)
    for row in read_rows(raw, "skew.csv"):
        skew[int(row["n"]), row["alpha"], row["algo"]].append(row)
    print("### Metric 1 · Static ordering kernels\n")
    table(
        ["Tasks", "α", "Kernel", "Runs", "Mean edges", "Mean max in-degree", "Mean ms"],
        (
            (n, alpha, algo, len(rows), f"{mean(int(r['m']) for r in rows):.0f}",
             f"{mean(int(r['max_indeg']) for r in rows):.0f}",
             f"{mean(int(r['time_ns']) for r in rows) / 1e6:.3f}")
            for (n, alpha, algo), rows in sorted(skew.items())
        ),
    )

    updates = defaultdict(list)
    for row in read_rows(raw, "incr.csv"):
        updates[int(row["n"])].append(row)
    def update_rows():
        fields = ("order_only", "order_phase", "critical_path", "complete")
        for n, rows in sorted(updates.items()):
            sampled = [r for r in rows if int(r["a_complete_ns"]) >= 0]
            for backend in ("a", "b"):
                means = [
                    mean(int(r[f"{backend}_{field}_ns"]) for r in sampled) / 1e3
                    for field in fields
                ]
                yield (n, backend.upper(), len(sampled), *(f"{value:.3f}" for value in means))

    print("\n### Edge insertions · Mean µs per update\n")
    table(
        ["Tasks", "Backend", "Samples", "Metric 1 ordering only",
         "Metric 2 ordering phase", "Metric 2 critical-path phase", "Metric 2 complete"],
        update_rows(),
    )
    print("\nThe insertion table uses steps sampled by both backends. The CSV includes all B timings.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    summarize(parser.parse_args().raw)


if __name__ == "__main__":
    main()
