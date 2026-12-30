"""Build, run and summarize independent iGP comparisons. See igp.md."""
import argparse
import csv
import hashlib
import math
import os
import random
import subprocess as sp
from collections import defaultdict
from pathlib import Path
from statistics import median

from ablation import HERE, ROOT, NETWORKS

BUILD = ROOT / "build/igp"


def inject(source, start, end, block):
    i = source.index(start)
    j = source.index(end, i)
    return source[:i] + block + source[j:]


def generate(compact=False):
    """Swap the OD step and sweep policy in a temporary copy of the library."""
    source = (ROOT / "src/path_newton.cpp").read_text()
    if compact:
        hook = "    Result run() {"
        source = source.replace(hook, (HERE / "compact.inc").read_text() + "\n" + hook)
        check = "            const bool last = rounds == opt.max_rounds;"
        source = source.replace(check, "            compact();\n" + check)
        (BUILD / "panta_compact.cpp").write_text(source)
    source = inject(source, "    void group(", "    void prune(", (HERE / "igp.inc").read_text() + "\n")
    source = inject(source, "                    x[a] += q;", "    // A lower bound", """                    x[a] += q;
                    if (!PAPER) update(a);
                }
            }
        }
        if (PAPER) for (int a = 0; a < m; ++a) update(a);
    }

""")
    source = inject(source, "            if (routes[i].next < 0) continue;", "    Result output(", """            if (routes[i].next < 0) continue;
            const double spread = project(i, 0);
            prune(i);
            if (routes[i].next >= 0) work.push_back({i, spread});
        }
    }

""")
    source = inject(source, "            double scale = gap(last);", "        }\n    }\n};", """            double scale = gap(PAPER || last);
            if (last || scale <= target) return output(rounds, scale);
            if (!PAPER) scale = std::min(scale, std::ldexp(1., 11 - rounds));
            const double cutoff = PAPER ? 0.5 * scale / (1 + scale)
                                        : std::max(1e-14, 0.001 * scale);
            const double factor = PAPER ? 1 : 1 - std::min(0.001, 0.05 * scale);
            work.clear();
            for (auto& o : origins)
                if (!o.demand.empty()) visit(o, factor);
            sweeps(cutoff);
""")
    (BUILD / "igp.cpp").write_text(source)


def compile_tools(compact=False):
    BUILD.mkdir(parents=True, exist_ok=True)
    generate(compact)
    flags = ["g++", "-std=c++17", "-O3", "-march=native", "-I" + str(ROOT / "include")]
    common = [ROOT / "src/tntp.cpp", HERE / "ablate.cpp", "-o"]
    main = BUILD / "panta_compact.cpp" if compact else ROOT / "src/path_newton.cpp"
    sp.run(flags + [main] + common + [BUILD / "panta"], check=True)
    for name in ["igp", "matched"]:
        variant = flags + ["-DPAPER=" + str(int(name == "igp")), "-DGP_ALPHA=1.0",
                           BUILD / "igp.cpp"]
        sp.run(variant + common + [BUILD / name], check=True)
        sp.run(variant + [HERE / "test_igp.cpp", "-o", BUILD / "test_igp"], check=True)
        sp.run([BUILD / "test_igp"], check=True)
    sp.run(flags + [HERE / "audit.cpp", "-o", BUILD / "audit"], check=True)


MODES = ("panta", "igp", "matched")
REPEATS = (18, 18, 12, 12, 6, 6, 6, 3, 2, 1)
HEADER = ("network block cpu order mode ms rounds gap audit_gap max_balance "
          "min_flow sha256").split()


def check_inputs(data, selected):
    with (HERE / "sources.csv").open() as f:
        blobs = {Path(r["filename"]).name: r["git_blob"] for r in csv.DictReader(f)}
    for name in selected:
        for kind in ("net", "trips"):
            path = data / f"{name}_{kind}.tntp"
            content = path.read_bytes()
            blob = hashlib.sha1(f"blob {len(content)}\0".encode() + content).hexdigest()
            if blob != blobs[path.name]:
                raise ValueError(f"Snapshot mismatch for {path}")


def audit(prefix, out, cache):
    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    key = (prefix, digest)
    if key not in cache:
        fields = sp.check_output([BUILD / "audit", prefix, out], text=True).rsplit(None, 7)
        gap, err, low, extra = map(float, fields[1:5])
        if not (-1e-12 <= gap <= 1e-8 and err < 1e-5 and low >= -1e-7 and extra == 0):
            raise ValueError(f"Audit failed for {prefix}: {fields}")
        cache[key] = gap, err, low, digest
    return cache[key]


def run(data, output, selected):
    check_inputs(data, selected)
    cpu = min(os.sched_getaffinity(0))
    os.sched_setaffinity(0, [cpu])
    if set(selected) - {'Philadelphia'}:
        compile_tools()
    cache = {}
    with output.open("x") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(HEADER)
        for idx, name in enumerate(NETWORKS):
            if name not in selected:
                continue
            if name == 'Philadelphia':
                compile_tools(compact=True)
            prefix = data / name
            out = BUILD / (name + ".flow")
            rng = random.Random(2018 + idx)
            for block in range(1, REPEATS[idx] + 1):
                order = rng.sample(MODES, len(MODES))
                for j, mode in enumerate(order, 1):
                    line = sp.check_output([BUILD / mode, prefix, "grouped", out], text=True)
                    ms, rounds, gap = line.split()
                    print(name, block, mode, ms, rounds, gap, flush=True)
                    verified = audit(prefix, out, cache)
                    writer.writerow([name, block, cpu, j, mode, ms, rounds, gap, *verified])
                    f.flush()


def summarize(csv_path, selected):
    """Validate every block, then give equal weight to each network."""
    runs = defaultdict(dict)
    with csv_path.open() as f:
        for row in csv.DictReader(f):
            key = row["network"], int(row["block"])
            mode = row["mode"]
            if (key[0] not in NETWORKS or mode not in MODES or mode in runs[key]
                    or not (0 < float(row["ms"]) < math.inf and 0 <= float(row["gap"]) <= 1e-8
                            and -1e-12 <= float(row["audit_gap"]) <= 1e-8
                            and float(row["max_balance"]) < 1e-5
                            and float(row["min_flow"]) >= -1e-7)):
                raise ValueError(f"Invalid trial {key} {mode}")
            runs[key][mode] = row
    for key, block in runs.items():
        if (set(block) != set(MODES) or len({r["cpu"] for r in block.values()}) != 1
                or {int(r["order"]) for r in block.values()} != {1, 2, 3}):
            raise ValueError(f"Incomplete or mismatched block {key}")
    ratios = defaultdict(list)
    wins = defaultdict(int)
    total = 0
    print("Network          Blocks    PANTA ms      iGP ms  Matched ms   iGP/P  Matched/P")
    for idx, name in enumerate(NETWORKS):
        if name not in selected:
            continue
        keys = sorted(k for k in runs if k[0] == name)
        if [k[1] for k in keys] != list(range(1, REPEATS[idx] + 1)):
            raise ValueError(f"Missing or extra blocks on {name}")
        total += len(keys)
        times = {m: [float(runs[k][m]["ms"]) for k in keys] for m in MODES}
        ms = {m: median(times[m]) for m in MODES}
        for m in MODES[1:]:
            ratios[m].append(ms[m] / ms["panta"])
            wins[m] += sum(x > y for x, y in zip(times[m], times["panta"]))
        print(f"{name:16} {len(keys):6} {ms['panta']:11.3f} {ms['igp']:11.3f} "
              f"{ms['matched']:11.3f} {ratios['igp'][-1]:7.3f} {ratios['matched'][-1]:10.3f}")
    for mode, x in ratios.items():
        gm = math.exp(sum(map(math.log, x)) / len(x))
        print(f"{mode}: {gm:.4f}x geometric mean, PANTA faster on "
              f"{sum(t > 1 for t in x)}/{len(x)} networks, {wins[mode]}/{total} blocks")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", type=Path, help="Directory with the pinned TNTP files")
    parser.add_argument("--output", type=Path, help="New CSV to create or an existing CSV to read")
    parser.add_argument("--network", action="append", choices=NETWORKS, help="Select a network")
    args = parser.parse_args()
    selected = args.network or NETWORKS
    if args.run:
        if not args.output:
            parser.error("--run needs a new --output CSV")
        if args.output.exists():
            parser.error("Output already exists")
        run(args.run, args.output, selected)
    if args.output is None:
        parser.print_help()
    else:
        summarize(args.output, selected)
