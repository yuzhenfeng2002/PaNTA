"""Build the four traffic assignment controls in isolated benchmark directories."""
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "build/convergence"
sys.path.insert(0, str(HERE.parent))
import compare_igp as gp

METHODS = ("panta", "igp", "matched", "greedy")
# Match floating point literals in the generated C++ without changing integer indices.
FLOAT = re.compile(r"(?<![\w.])(\d+\.\d*(?:e[-+]?\d+)?|\d+e[-+]?\d+)(?!\w)")


def change(text, old, new, count=1):
    if text.count(old) != count:
        raise ValueError(f"Solver source changed at {old!r}")
    return text.replace(old, new)


def greedy(source):
    source = gp.inject(source, "    void group(", "    void prune(",
                       (HERE / "greedy.inc").read_text() + "\n")
    source = gp.inject(source, "            if (routes[i].next < 0) continue;",
                       "    Result output(", """            if (routes[i].next < 0) continue;
            const double spread = distribute(i, trip.second);
            prune(i);
            if (routes[i].next >= 0) jobs.push_back({i, trip.second, spread});
        }
    }

""")
    return gp.inject(source, "            members.clear();", "        }\n    }\n};",
                     """            jobs.clear();
            for (auto& o : origins)
                if (!o.demand.empty()) visit(o, factor);
            restricted();
""")


def widen(source):
    source = re.sub(r"\b(?:long )?double\b", "long double", source)
    source = FLOAT.sub(r"\1L", source)
    # Input fields retain the TNTP reader's original double precision.
    source = change(source, "e.free_time * e.alpha", "static_cast<long double>(e.free_time) * e.alpha", count=2)
    return change(source, "std::pow(e.capacity, e.power)",
                  "std::pow(static_cast<long double>(e.capacity), e.power)")


def compile_one(job):
    variant, method, source = job
    folder = OUT / variant
    if variant in ("extended", "wide"):
        source = widen(source)
    if variant in ("extended", "lower") and method != "igp":
        source = change(source, "1e-14", "1e-18")
    source = change(source, "if (opt.return_paths) {", "mark();\n        if (opt.return_paths) {")
    source = change(source, "const bool last = rounds == opt.max_rounds;",
                    "const bool last = rounds == opt.max_rounds || expired();")
    path = folder / (method + ".cpp")
    path.write_text("extern void mark();\nextern bool expired();\n" + source)
    flags = ["g++", "-std=c++17", "-O3", "-march=native", "-I" + str(folder),
             "-DGP_ALPHA=1.0", "-DPAPER=" + str(int(method == "igp"))]
    if variant == "quad":
        flags.append("-DQUAD")
    cmd = flags + [path, ROOT / "src/tntp.cpp", HERE / "driver.cpp", "-o", folder / method]
    if variant == "quad":
        cmd.append("-lquadmath")
    subprocess.run(cmd, check=True)


def build(variants=("standard", "extended")):
    OUT.mkdir(parents=True, exist_ok=True)
    gp.BUILD = OUT
    gp.generate(compact=True)
    panta = (OUT / "panta_compact.cpp").read_text()
    igp = (OUT / "igp.cpp").read_text()
    sources = dict(panta=panta, igp=igp, matched=igp, greedy=greedy(panta))
    header = (ROOT / "include/path_newton.hpp").read_text()
    cut = header.index("struct Options")
    wide = header[:cut] + header[cut:].replace("double", "long double")
    jobs = []
    for variant in variants:
        folder = OUT / variant
        folder.mkdir(exist_ok=True)
        (folder / "path_newton.hpp").write_text(wide if variant in ("extended", "wide") else header)
        for method in METHODS:
            if variant in ("lower", "wide") and method != "panta":
                continue
            if variant == "quad" and method == "matched":
                continue
            jobs.append((variant, method, sources[method]))
    with ThreadPoolExecutor(3) as pool:
        list(pool.map(compile_one, jobs))


if __name__ == "__main__":
    build()
