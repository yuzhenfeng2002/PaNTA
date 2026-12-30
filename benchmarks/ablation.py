"""Summarize recorded components or rerun them on local TNTP snapshots.

Usage from the repository root (Python 3.9+, Linux, g++):
    python3 benchmarks/ablation.py
    taskset -c 0 python3 benchmarks/ablation.py --run data --output build/repeat
"""
import argparse
import csv
import hashlib
import os
import random
import subprocess as sp
import sys
from collections import defaultdict
from pathlib import Path
from statistics import median

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
BUILD = ROOT / "build" / "components"
NETWORKS = ("SiouxFalls EMA Anaheim Berlin ChicagoSketch Barcelona Winnipeg "
            "BerlinCenter Birmingham Philadelphia").split()
PLAN = {
    "curvature": ("diagonal", "exact", [24, 24, 20, 16, 12, 12, 12, 6, 4, 2]),
    "grouping": ("single", "grouped", [32, 32, 24, 24, 14, 14, 14, 8, 6, 1]),
}
HEADER = ("experiment network pair cpu order mode ms rounds gap audit_gap "
          "max_balance min_flow sha256").split()


def compile_tools():
    BUILD.mkdir(parents=True, exist_ok=True)
    common = ["g++", "-std=c++17", "-O3", "-march=native", "-I" + str(ROOT / "include")]
    sp.run(common + [ROOT / "src/path_newton.cpp", ROOT / "src/tntp.cpp",
                     HERE / "ablate.cpp", "-o", BUILD / "ablate"], check=True)
    sp.run(common + [HERE / "audit.cpp", "-o", BUILD / "audit"], check=True)
    sp.run([sys.executable, HERE / "curvature.py"], check=True)
    # Separate pass for direction counts. Timing binaries contain no counters.
    source = (ROOT / "src/path_newton.cpp").read_text()
    anchor = "for (int k = 0; k < opt.sweeps; ++k)"
    if source.count(anchor) != 1:
        raise ValueError("Unexpected sweep implementation")
    source = source.replace(anchor, 'std::cerr << members.size() << " " << groups.size()'
                                    ' << std::endl;\n            ' + anchor)
    (BUILD / "count.cpp").write_text("#include <iostream>\n" + source)
    sp.run(common + [BUILD / "count.cpp", ROOT / "src/tntp.cpp", HERE / "ablate.cpp",
                     "-o", BUILD / "count"], check=True)


def audit(prefix, out, cache):
    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    key = (prefix, digest)
    if key not in cache:
        row = sp.check_output([BUILD / "audit", prefix, out], text=True).rsplit(None, 7)
        gap, err, low, extra = map(float, row[1:5])
        if not (-1e-12 <= gap <= 1e-8 and err < 1e-5 and low >= -1e-7 and extra == 0):
            raise ValueError(f"Audit failed for {prefix}")
        cache[key] = (gap, err, low, digest)
    return cache[key]


def run(data, output, selected):
    output.mkdir(exist_ok=False, parents=True)
    cpu = min(os.sched_getaffinity(0))
    os.sched_setaffinity(0, [cpu])
    compile_tools()
    cache = {}
    with (output / "components.csv").open("w") as f, (output / "directions.csv").open("w") as g:
        writer = csv.writer(f, lineterminator="\n")
        counts = csv.writer(g, lineterminator="\n")
        writer.writerow(HEADER)
        counts.writerow(["network", "rounds", "members", "directions", "sha256"])
        for index, network in enumerate(NETWORKS):
            if selected and network not in selected:
                continue
            prefix = data / network
            out = output / (network + ".flow")
            for experiment, (base, new, sizes) in PLAN.items():
                count = sizes[index]
                flags = [True, False] * ((count + 1) // 2)
                if experiment == "curvature":
                    random.Random(7 + count).shuffle(flags)
                elif index < 7:
                    flags.reverse()
                    random.Random(51 + count).shuffle(flags)
                elif network == "BerlinCenter":
                    flags.reverse()
                for block, flip in enumerate(flags[:count], 1):
                    modes = [new, base] if flip else [base, new]
                    for order, mode in enumerate(modes, 1):
                        env = dict(os.environ)
                        env.pop("DIAGONAL", None)
                        exe, switch = BUILD / "ablate", mode
                        if experiment == "curvature":
                            exe, switch = ROOT / "build/curvature/ablate", "single"
                            if mode == "diagonal":
                                env["DIAGONAL"] = "1"
                        values = sp.check_output([exe, prefix, switch, out], env=env, text=True).split()
                        checks = audit(prefix, out, cache)
                        writer.writerow([experiment, network, block, cpu, order, mode, *values, *checks])
                        f.flush()
                        if mode == "grouped":
                            grouped_hash = checks[-1]
            p = sp.run([BUILD / "count", prefix, "grouped", out], text=True,
                       capture_output=True, check=True)
            pairs = [tuple(map(int, s.split())) for s in p.stderr.splitlines()]
            digest = hashlib.sha256(out.read_bytes()).hexdigest()
            if digest != grouped_hash or len(pairs) != int(p.stdout.split()[1]):
                raise ValueError("Counter pass disagrees with timed solve")
            counts.writerow([network, len(pairs), sum(i for i, _ in pairs),
                             sum(j for _, j in pairs), digest])
            g.flush()


def statistics(directory):
    by = defaultdict(dict)
    with (directory / "components.csv").open() as stream:
        for row in csv.DictReader(stream):
            key = row["network"], row["experiment"], row["mode"]
            pair = int(row["pair"])
            if pair in by[key] or not (-1e-12 <= float(row["audit_gap"]) <= 1e-8
                    and float(row["max_balance"]) < 1e-5 and float(row["min_flow"]) >= -1e-7):
                raise ValueError(f"Duplicate or invalid run {key} {pair}")
            by[key][pair] = row
    with (directory / "directions.csv").open() as stream:
        directions = {row["network"]: row for row in csv.DictReader(stream)}
    if set(directions) != {k[0] for k in by} or not directions:
        raise ValueError("Incomplete direction counts")
    for index, name in enumerate(NETWORKS):
        if name not in directions:
            continue
        d = directions[name]
        if not (0 < int(d["directions"]) <= int(d["members"])):
            raise ValueError("Invalid direction counts")
        for experiment, (base, new, sizes) in PLAN.items():
            a, b = by[name, experiment, base], by[name, experiment, new]
            if a.keys() != b.keys() or set(a) != set(range(1, sizes[index] + 1)):
                raise ValueError(f"Missing pair on {name}")
            if any(a[i]["cpu"] != b[i]["cpu"] or {a[i]["order"], b[i]["order"]} != {"1", "2"}
                   for i in a):
                raise ValueError("Mismatched blocks")
            if experiment == "grouping" and any(v["sha256"] != d["sha256"] for v in b.values()):
                raise ValueError("Counter pass differs from grouped solve")
            if experiment == "curvature" and {v["sha256"] for v in b.values()} != {
                    v["sha256"] for v in by[name, "grouping", "single"].values()}:
                raise ValueError("Exact single-pair modes disagree")
            x = [float(a[i]["ms"]) for i in sorted(a)]
            y = [float(b[i]["ms"]) for i in sorted(a)]
            ta, tb = median(x), median(y)
            yield dict(network=name, test=experiment, n=len(x), base=ta, new=tb,
                       saved=100 * (1 - tb / ta), wins=sum(i > j for i, j in zip(x, y)),
                       r0=a[1]["rounds"], r1=b[1]["rounds"], members=int(d["members"]),
                       groups=int(d["directions"]))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--run", type=Path, help="Directory containing the pinned TNTP files")
    p.add_argument("--output", type=Path, help="New results directory, or existing results to read")
    p.add_argument("--network", action="append", choices=NETWORKS, help="Limit new runs to these networks")
    args = p.parse_args()
    if args.run:
        if not args.output:
            p.error("--run needs a fresh --output directory")
        run(args.run, args.output, args.network)
    print("Network          Test           Base ms     New ms    Saved    Wins    Rounds    Pairs -> groups")
    for r in statistics(args.output or HERE):
        print(("{network:16} {test:10} {base:11.3f} {new:10.3f} {saved:+7.1f}%  "
               "{wins:2}/{n:<2}    {r0:>2} -> {r1:<2}   {members} -> {groups}").format(**r))
