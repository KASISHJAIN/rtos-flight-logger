#!/usr/bin/env python3
"""
Turn two SD logs into the two numbers this project exists to produce:
standard deviation of the sampling interval, and the worst-case spike.

    python3 tools/analyze_jitter.py BASE_000.CSV RTOS_000.CSV --nominal 50

With one file it reports that file. With two it reports both plus the delta.
--plot writes a PNG if matplotlib is installed; nothing here requires it.
"""
import argparse
import csv
import math
import os
import sys


def load(path):
    """Read dt_us from a log, dropping the first row (no previous sample).

    Lines beginning with '#' are diagnostics, not data, so a raw serial
    capture can be passed in directly with no cleanup step.
    """
    dts, alts, ts = [], [], []
    with open(path, newline="") as fh:
        # NUL bytes come from the ESP32's boot ROM at reset and make the csv
        # module raise outright, so strip them before parsing.
        rows = [ln.replace("\0", "") for ln in fh
                if not ln.lstrip().startswith("#")]
        # A capture started after the board booted has no header line, and
        # DictReader would silently treat the first data row as column names.
        if not any(ln.startswith("seq,") for ln in rows[:5]):
            rows.insert(0, "seq,t_us,dt_us,pressure_pa,temp_c,alt_m,phase\n")
        for row in csv.DictReader(rows):
            # Short or malformed lines (ESP32 boot-ROM output, a line cut in
            # half when the capture started) give None for a missing column.
            raw = row.get("dt_us")
            if raw is None:
                continue
            try:
                dt = int(raw)
            except (TypeError, ValueError):
                continue
            if dt <= 0:                      # first sample of the run
                continue
            dts.append(dt)
            ts.append(int(row["t_us"]) / 1e6)
            try:
                alts.append(float(row["alt_m"]))
            except (KeyError, ValueError):
                alts.append(float("nan"))
    if not dts:
        sys.exit(f"{path}: no usable dt_us rows (is this the right file?)")
    return dts, ts, alts


def pct(sorted_vals, p):
    if not sorted_vals:
        return float("nan")
    k = (len(sorted_vals) - 1) * p / 100.0
    lo, hi = math.floor(k), math.ceil(k)
    if lo == hi:
        return float(sorted_vals[int(k)])
    return sorted_vals[lo] + (sorted_vals[hi] - sorted_vals[lo]) * (k - lo)


def stats(dts, nominal_us):
    n = len(dts)
    mean = sum(dts) / n
    var = sum((d - mean) ** 2 for d in dts) / (n - 1) if n > 1 else 0.0
    s = sorted(dts)
    late = [d for d in dts if d > nominal_us * 1.5]
    return {
        "n": n,
        "mean_ms": mean / 1000.0,
        "sd_ms": math.sqrt(var) / 1000.0,
        "min_ms": s[0] / 1000.0,
        "p50_ms": pct(s, 50) / 1000.0,
        "p95_ms": pct(s, 95) / 1000.0,
        "p99_ms": pct(s, 99) / 1000.0,
        "p999_ms": pct(s, 99.9) / 1000.0,
        "max_ms": s[-1] / 1000.0,
        "worst_err_ms": (s[-1] - nominal_us) / 1000.0,
        "late_n": len(late),
        "late_pct": 100.0 * len(late) / n,
        "duration_s": sum(dts) / 1e6,
    }


ROWS = [
    ("samples",                 "n",            "{:.0f}"),
    ("duration (s)",            "duration_s",   "{:.1f}"),
    ("mean interval (ms)",      "mean_ms",      "{:.2f}"),
    ("std deviation (ms)",      "sd_ms",        "{:.2f}"),
    ("min (ms)",                "min_ms",       "{:.2f}"),
    ("median (ms)",             "p50_ms",       "{:.2f}"),
    ("p95 (ms)",                "p95_ms",       "{:.2f}"),
    ("p99 (ms)",                "p99_ms",       "{:.2f}"),
    ("p99.9 (ms)",              "p999_ms",      "{:.2f}"),
    ("worst case (ms)",         "max_ms",       "{:.2f}"),
    ("worst overshoot (ms)",    "worst_err_ms", "{:+.2f}"),
    ("samples >1.5x nominal",   "late_n",       "{:.0f}"),
    ("  as % of samples",       "late_pct",     "{:.2f}"),
]


def report(labelled, nominal_ms):
    names = [lab for lab, _ in labelled]
    w = 24
    col = max(16, max(len(n) for n in names) + 2)
    print(f"\nnominal interval: {nominal_ms:.2f} ms\n")
    print("  " + " " * w + "".join(f"{n:>{col}}" for n in names))
    print("  " + "-" * (w + col * len(names)))
    for label, key, fmt in ROWS:
        cells = "".join(f"{fmt.format(st[key]):>{col}}" for _, st in labelled)
        print(f"  {label:<{w}}{cells}")

    if len(labelled) == 2:
        (n_a, a), (n_b, b) = labelled
        print()
        for label, key in (("std deviation", "sd_ms"), ("worst case", "max_ms")):
            if a[key] > 0:
                change = 100.0 * (b[key] - a[key]) / a[key]
                direction = "lower" if change < 0 else "higher"
                print(f"  {label}: {a[key]:.2f} ms -> {b[key]:.2f} ms "
                      f"({abs(change):.1f}% {direction} in {n_b})")


def plot(labelled_series, nominal_ms, out):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("\n(matplotlib not installed; skipping --plot)")
        return
    fig, axes = plt.subplots(len(labelled_series), 1, sharex=True, sharey=True,
                             figsize=(10, 3 * len(labelled_series)))
    if len(labelled_series) == 1:
        axes = [axes]
    for ax, (name, ts, dts) in zip(axes, labelled_series):
        ax.plot(ts, [d / 1000.0 for d in dts], linewidth=0.6)
        ax.axhline(nominal_ms, linestyle="--", linewidth=0.8)
        ax.set_title(f"{name} - sampling interval")
        ax.set_ylabel("interval (ms)")
    axes[-1].set_xlabel("time since boot (s)")
    fig.tight_layout()
    fig.savefig(out, dpi=130)
    print(f"\nwrote {out}")


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("logs", nargs="+", help="one or two CSV logs (baseline first)")
    ap.add_argument("--nominal", type=float, default=50.0,
                    help="intended sampling interval in ms (default 50)")
    ap.add_argument("--plot", metavar="PNG", help="write an interval-vs-time plot")
    args = ap.parse_args()

    if len(args.logs) > 2:
        ap.error("pass one or two logs")

    nominal_us = args.nominal * 1000.0
    labelled, series = [], []
    for path in args.logs:
        dts, ts, _ = load(path)
        name = os.path.basename(path)
        labelled.append((name, stats(dts, nominal_us)))
        series.append((name, ts, dts))

    report(labelled, args.nominal)
    if args.plot:
        plot(series, args.nominal, args.plot)
    print()


if __name__ == "__main__":
    main()
