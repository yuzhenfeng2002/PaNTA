"""Recalculate the tables from the original randomized trial measurements."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import geometric_mean, median

timings = defaultdict(lambda: defaultdict(dict))
with Path(__file__).with_name("trials.csv").open() as stream:
    for row in csv.DictReader(stream):
        if not -1e-12 <= float(row["gap"]) <= 1e-8:
            raise ValueError("Trial missed the gap tolerance")
        runs = timings[row["stage"], row["solver"]][row["network"]]
        if row["pair"] in runs:
            raise ValueError("Repeated pair")
        runs[row["pair"]] = float(row["ms"])

for stage, baseline in [("direct", "tnm"), ("direct", "greedy"), ("path", "greedy")]:
    ratios = []
    wins = total = 0
    print(f"\n{stage} / {baseline}   median times in ms")
    for network, a in timings[stage, baseline].items():
        b = timings[stage, "route"][network]
        if a.keys() != b.keys():
            raise ValueError("Unpaired block")
        ta, tb = median(a.values()), median(b.values())
        ratios.append(ta / tb)
        wins += sum(a[k] > b[k] for k in a)
        total += len(a)
        print(f"{network:16} {ta:12.3f} {tb:12.3f} {ta/tb:6.2f}x")
    print(f"{sum(x > 1 for x in ratios)}/{len(ratios)} networks, {wins}/{total} paired wins")
    print(f"Geometric mean speedup {geometric_mean(ratios):.2f}x")
