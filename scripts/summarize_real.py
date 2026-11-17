#!/usr/bin/env python3
"""Summarize paired real_updates runs and render a dependency-free SVG."""

import argparse
import csv
import hashlib
import io
import json
import math
import platform
import statistics
from datetime import datetime, timezone
from pathlib import Path


BACKENDS = ("real_A", "real_B")
COLUMNS = ("backend", "scope", "counters_on", "n", "updates", "repetition", "seed", "total_ns")


def summarize(raw):
    rows = csv.DictReader(io.StringIO(raw.decode("utf-8"), newline=""))
    if tuple(rows.fieldnames or ()) != COLUMNS:
        raise ValueError("updates.csv must have the real_updates CSV header")
    config = None
    samples = {backend: {} for backend in BACKENDS}
    for row in rows:
        if None in row or any(value is None for value in row.values()):
            raise ValueError(f"malformed CSV on line {rows.line_num}")
        backend = row["backend"]
        if backend not in samples or row["scope"] != "full_updates" or row["counters_on"] != "1":
            raise ValueError("expected instrumented full updates from real_A and real_B")
        n, updates, seed, rep, total = (
            int(row[key]) for key in ("n", "updates", "seed", "repetition", "total_ns")
        )
        if min(n, updates, seed) <= 0 or min(rep, total) < 0:
            raise ValueError("invalid workload parameter, repetition, or time")
        current = dict(n=n, updates=updates, seed=seed, scope=row["scope"], counters_on=1)
        if config is None:
            config = current
        if current != config or rep in samples[backend]:
            raise ValueError("mixed workload configurations or duplicate repetitions")
        samples[backend][rep] = total / updates
    repetitions = set(samples[BACKENDS[0]])
    if len(repetitions) < 5 or any(set(values) != repetitions for values in samples.values()):
        raise ValueError("expected at least five matching repetitions for each backend")
    if repetitions != set(range(len(repetitions))):
        raise ValueError("repetition numbers must run from 0 without gaps")
    stats = [
        (backend, len(repetitions), statistics.mean(values.values()), statistics.stdev(values.values()))
        for backend, values in samples.items()
    ]
    return config, stats


def render_svg(config, stats):
    left, width = 138, 455
    peak = max(1, *(mean + sd for _, _, mean, sd in stats))
    step = 10 ** math.floor(math.log10(peak / 4))
    step = next(step * factor for factor in (1, 2, 5, 10) if step * factor >= peak / 4)
    ticks = math.ceil(peak / step)
    scale = width / (ticks * step)
    lines = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="760" height="348" viewBox="0 0 760 348" role="img" aria-labelledby="title desc">',
        '<title id="title">Actual A/B update benchmark</title>',
        '<desc id="desc">Mean nanoseconds per update and sample standard deviation for Structure A and Structure B.</desc>',
        '<rect width="760" height="348" fill="#fff"/>',
        '<g font-family="system-ui, sans-serif" fill="#182337">',
        '<text x="28" y="41" font-size="25" font-weight="700">Actual A/B update benchmark</text>',
        f'<text x="28" y="69" font-size="14">{config["n"]} tasks · {config["updates"]} updates per repetition · {stats[0][1]} repetitions · seed {config["seed"]}</text>',
    ]
    for tick in range(ticks + 1):
        x = left + tick * step * scale
        lines.extend([
            f'<line x1="{x:.2f}" y1="97" x2="{x:.2f}" y2="245" stroke="#dce2eb"/>',
            f'<text x="{x:.2f}" y="267" font-size="12" text-anchor="middle">{tick * step:,.6g}</text>',
        ])
    for (_, _, mean, sd), label, y, color in zip(
        stats, ("Structure A", "Structure B"), (135, 209), ("#2262a4", "#257852")
    ):
        lo, hi = left + max(0, mean - sd) * scale, left + (mean + sd) * scale
        lines.extend([
            f'<text x="28" y="{y + 5}" font-size="16">{label}</text>',
            f'<rect x="{left}" y="{y - 16}" width="{mean * scale:.2f}" height="32" rx="3" fill="{color}"/>',
            f'<path d="M{lo:.2f},{y}H{hi:.2f} M{lo:.2f},{y-8}v16 M{hi:.2f},{y-8}v16" stroke="#182337" stroke-width="2"/>',
            f'<text x="619" y="{y + 5}" font-size="15">{mean:,.2f} ns</text>',
        ])
    lines.extend([
        '<text x="365" y="296" text-anchor="middle" font-size="14">Mean nanoseconds per update</text>',
        '<text x="28" y="326" font-size="13">Whiskers show ±1 sample standard deviation, clipped at zero.</text>',
        '</g></svg>',
    ])
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory containing updates.csv")
    directory = parser.parse_args().directory
    try:
        raw = (directory / "updates.csv").read_bytes()
        config, stats = summarize(raw)
        svg = render_svg(config, stats)
        with (directory / "summary.csv").open("w", newline="", encoding="utf-8") as out:
            writer = csv.writer(out)
            writer.writerow(("backend", "repetitions", "mean_ns_per_update", "sample_stdev_ns_per_update"))
            writer.writerows(stats)
        (directory / "updates.svg").write_text(svg, encoding="utf-8")
        provenance = {
            "configuration": {**config, "repetitions": stats[0][1]},
            "updates_csv_sha256": hashlib.sha256(raw).hexdigest(),
            "summary_generated_at_utc": datetime.now(timezone.utc).isoformat(),
            "summary_host": platform.platform(),
            "python_version": platform.python_version(),
        }
        (directory / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError, OverflowError, csv.Error) as error:
        parser.exit(1, f"summary failed: {error}\n")
    print(f"Wrote summary.csv, updates.svg, and provenance.json in {directory}")


if __name__ == "__main__":
    main()
