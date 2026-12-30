"""Run convergence trials or supplementary checks from pinned TNTP inputs."""
import argparse
import csv
import os
import random
import subprocess
from pathlib import Path

from build import METHODS, OUT, build, gp

HEADER = ("build network target cpu trial order method ms rounds stop reported "
          "od_err link_err min_flow signed_returned excess_returned signed_rebuilt excess_rebuilt").split()
REPEATS = {"standard": (12, 12, 12, 10, 5, 5, 5, 3, 1, 1),
           "extended": (7, 7, 7, 7, 3, 3, 3, 1, 1, 1)}
SETTINGS = [("standard", 8), ("standard", 12), ("standard", 15), ("extended", 15)]


CHECKS = [
    ("lower", "EMA", "panta"),
    ("wide", "EMA", "panta"),
    ("wide", "Philadelphia", "panta"),
    ("quad", "SiouxFalls", "panta"),
    ("quad", "EMA", "panta"),
    ("quad", "Winnipeg", "igp"),
    ("quad", "ChicagoSketch", "greedy"),
]


def solve(data, name, variant, method, target, audit):
    if variant in ("extended", "wide"):
        seconds = 480 if name == "Philadelphia" else 180
    else:
        seconds = 360 if name == "Philadelphia" else 120
    cmd = [OUT / variant / method, data / name, target, str(int(audit)), str(seconds)]
    result = subprocess.run(cmd, check=True, stdout=subprocess.PIPE, text=True).stdout.split()
    if len(result) != (11 if audit else 4):
        raise ValueError(f"Unexpected output for {cmd}")
    return result


def trials(args, names, writer):
    writer.writerow(HEADER)
    for name in names:
        i = gp.NETWORKS.index(name)
        for variant, power in SETTINGS:
            target = f"1e-{power}"
            repeats = 1 if args.once else REPEATS[variant][i]
            rng = random.Random(i + 400 * power)
            # Extended Greedy was measured separately. Philadelphia had a single trial.
            blocks = [METHODS] if variant == "standard" else [METHODS[:3], METHODS[3:]]
            for block in blocks:
                first = {}
                for trial in range(1, repeats + 1):
                    order = list(block)
                    rng.shuffle(order)
                    for pos, method in enumerate(order, 1):
                        if trial > 1:
                            previous = first[method]
                            if previous[2] == "0" or (power == 15 and i >= 7 and
                                                       float(previous[-1]) > float(target)):
                                continue
                        fields = solve(args.data, name, variant, method, target, trial == 1)
                        if trial == 1:
                            first[method] = fields
                        elif fields[1:] != first[method][1:4]:
                            raise ValueError(f"Non-reproducible result for {name} {variant} {method}")
                        writer.writerow([variant, name, target, args.cpu, trial, pos, method] +
                                        fields + ([""] * 7 if trial > 1 else []))


def checks(args, names, writer):
    writer.writerow("variant network method rounds stop reported excess_rebuilt".split())
    for variant, name, method in CHECKS:
        if name in names:
            fields = solve(args.data, name, variant, method, "1e-15", True)
            writer.writerow([variant, name, method] + fields[1:4] + [fields[-1]])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="directory containing the pinned TNTP files")
    parser.add_argument("output", type=Path, help="new CSV path")
    parser.add_argument("--network", choices=gp.NETWORKS, action="append")
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    parser.add_argument("--once", action="store_true", help="one trial per setting")
    parser.add_argument("--checks", action="store_true", help="run only the seven diagnostic cases")
    args = parser.parse_args()
    if args.output.exists():
        parser.error(f"Output already exists: {args.output}")
    names = list(dict.fromkeys(args.network or gp.NETWORKS))
    if args.checks:
        selected = {name for _, name, _ in CHECKS}
        names = [n for n in names if n in selected]
        if not names:
            parser.error("No diagnostic cases for those networks")
    gp.check_inputs(args.data, names)
    build(("wide", "lower", "quad") if args.checks else ("standard", "extended"))
    os.sched_setaffinity(0, [args.cpu])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("x", newline="", buffering=1) as f:
        writer = csv.writer(f, lineterminator="\n")
        (checks if args.checks else trials)(args, names, writer)


if __name__ == "__main__":
    main()
