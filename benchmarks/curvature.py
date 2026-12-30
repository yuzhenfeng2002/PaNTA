"""Build a temporary two-mode benchmark without changing the library sources.

Both modes walk the same shared links. The only difference is whether their
current derivative sum receives weight 0 (exact) or 2 (diagonal). Each exchange
uses a single OD, so the pair's common links are unambiguous.
"""
from pathlib import Path
import subprocess as sp

root = Path(__file__).resolve().parents[1]
build = root / "build" / "curvature"
build.mkdir(exist_ok=True, parents=True)
code = (root / "src/path_newton.cpp").read_text()

def replace(a, b):
    global code
    if code.count(a) != 1:
        raise ValueError(f"Unexpected solver revision at {a}")
    code = code.replace(a, b)

replace("struct Member {", """struct Member {
    int shared_begin, shared_end;""")
replace("vector<Member> members;", """vector<Member> members;
    vector<int> common;
    int common_start = 0;
    double weight = 0;""")
replace("positive.clear();", """common_start = static_cast<int>(common.size());
        positive.clear();""")
replace("if (marks[e] == stamp) marks[e] = 0;", """if (marks[e] == stamp) {
                common.push_back(e);
                marks[e] = 0;
            }""")
replace("members.push_back({p, q,", "members.push_back({common_start, int(common.size()), p, q,")
replace("members.push_back({best, j,", "members.push_back({common_start, int(common.size()), best, j,")
replace("members.clear();", "common.clear();\n            members.clear();")
replace("const double step = curvature", """const auto& pair = members[first_member];
        if (pair.next != -1) throw std::logic_error("Use single exchanges only");
        double shared = 0;
        for (int k = pair.shared_begin; k < pair.shared_end; ++k)
            shared += derivative[common[k]];
        curvature += weight * shared;
        const double step = curvature""")
replace("Result run() {", """Result run() {
        weight = std::getenv("DIAGONAL") ? 2.0 : 0.0;""")
source = build / "solver.cpp"
source.write_text("#include <cstdlib>\n" + code)
sp.run(["g++", "-std=c++17", "-O3", "-march=native", "-I" + str(root / "include"),
        str(source), str(root / "src/tntp.cpp"), str(root / "benchmarks/ablate.cpp"),
        "-o", str(build / "ablate")], check=True)
