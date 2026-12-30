"""Validate the trial log, print paired comparisons and optionally save per-network results."""
import argparse
import csv
import math
from collections import defaultdict
from decimal import Decimal
from pathlib import Path
from statistics import geometric_mean, median

from run import HEADER, METHODS, SETTINGS, gp


def outcome(row):
    target = Decimal(row["target"])
    gap = Decimal(row["excess_rebuilt"])
    if (not gap.is_finite() or gap < 0 or
            abs(gap - Decimal(row["signed_rebuilt"])) >= Decimal("1e-17")):
        raise ValueError(f"Inconsistent reconstructed gaps for {row['network']}")
    if float(row["od_err"]) >= 1e-5 or float(row["link_err"]) >= 1e-5 or float(row["min_flow"]) < -1e-7:
        return "flow error"
    if row["stop"] == "1":
        return "pass" if gap <= target else "audit miss"
    if gap <= target:
        return "no stop"
    return "round cap" if int(row["rounds"]) >= 500 else "time cap"


def load(path):
    trials = defaultdict(list)
    with path.open(newline="") as f:
        reader = csv.DictReader(f)
        if reader.fieldnames != HEADER:
            raise ValueError("Unexpected CSV columns")
        for row in reader:
            key = row["build"], row["target"], row["network"], row["method"]
            trials[key].append(row)
    names = [n for n in gp.NETWORKS if any(k[2] == n for k in trials)]
    expected = {(v, f"1e-{p}", n, m) for v, p in SETTINGS for n in names for m in METHODS}
    if not names or set(trials) != expected:
        raise ValueError(f"Incomplete trial log or unknown cases: {expected.symmetric_difference(trials)}")
    results = {}
    for key, block in trials.items():
        block.sort(key=lambda r: int(r["trial"]))
        first = block[0]
        if any(not math.isfinite(float(first[k])) for k in HEADER[7:]):
            raise ValueError(f"Nonfinite first trial for {key}")
        for i, row in enumerate(block, 1):
            if (int(row["trial"]) != i or not 0 < float(row["ms"]) < math.inf or
                    any(first[k] != row[k] for k in ("rounds", "stop", "reported"))):
                raise ValueError(f"Invalid or inconsistent repeat for {key}")
        results[key] = dict(build=key[0], target=key[1], network=key[2], method=key[3],
                            outcome=outcome(first), trials=len(block),
                            median_ms=median(float(r["ms"]) for r in block),
                            rounds=first["rounds"], reported=first["reported"],
                            checked=first["excess_rebuilt"], speedup="")
    return names, results


def summarize(path):
    names, results = load(path)
    rows = []
    for variant, power in SETTINGS:
        target = f"1e-{power}"
        print(variant, target)
        for m in METHODS:
            passed, ratios = 0, []
            for name in names:
                base = results[variant, target, name, m]
                panta = results[variant, target, name, "panta"]
                if base["outcome"] == "pass":
                    passed += 1
                    if m != "panta" and panta["outcome"] == "pass":
                        speedup = base["median_ms"] / panta["median_ms"]
                        ratios.append(speedup)
                        base["speedup"] = f"{speedup:.6f}"
            text = f"  {m:8} verified {passed}/{len(names)}"
            if ratios:
                text += (f"   PaNTA {geometric_mean(ratios):.2f}x"
                         f"   faster on {sum(v > 1 for v in ratios)}/{len(ratios)}")
            print(text)
        for name in names:
            for method in METHODS:
                row = results[variant, target, name, method]
                rows.append(dict(row, median_ms=f"{row['median_ms']:.7f}"))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trials", type=Path, help="trial CSV from run.py")
    parser.add_argument("--csv", type=Path, help="new CSV file for the per-network summary")
    args = parser.parse_args()
    rows = summarize(args.trials)
    if args.csv:
        with args.csv.open("x", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
