# PANTA and improved gradient projection

[Xie, Nie and Liu (2018)](https://doi.org/10.1177/0361198118774236) define iGP as their OD filtering scheme with gradient projection in place of the Greedy subproblem. Both iGP and PANTA cancel shared links. This makes iGP a useful control for the choice of pivot, timing of link updates, pooling and step control. Both iGP builds use our own C++ implementation. All timings are local measurements.

## Results

Each block runs all three methods in random order. All 252 solves passed the independent gap and flow checks. Times are median milliseconds. The last column gives outer rounds in the same order as the timing columns. Speedup divides each iGP median by PANTA's median for that network.

| Network | Blocks | PANTA (ms) | iGP (ms) | iGP (48), ms | vs. iGP | vs. iGP (48) | Rounds |
|---|---:|---:|---:|---:|---:|---:|---:|
| Sioux Falls | 18 | 0.682 | 1.320 | 1.083 | 1.93× | 1.59× | 7 / 8 / 7 |
| EMA | 18 | 0.640 | 0.961 | 0.553 | 1.50× | 0.86× | 4 / 6 / 3 |
| Anaheim | 12 | 2.383 | 4.088 | 3.541 | 1.72× | 1.49× | 5 / 7 / 6 |
| Berlin district | 12 | 11.640 | 15.905 | 11.754 | 1.37× | 1.01× | 4 / 4 / 4 |
| Chicago Sketch | 6 | 131.542 | 288.940 | 138.200 | 2.20× | 1.05× | 10 / 15 / 9 |
| Barcelona | 6 | 41.779 | 73.030 | 47.775 | 1.75× | 1.14× | 11 / 15 / 11 |
| Winnipeg | 6 | 71.909 | 108.504 | 111.692 | 1.51× | 1.55× | 10 / 11 / 13 |
| Berlin Center | 3 | 2,398.908 | 4,172.204 | 2,338.939 | 1.74× | 0.98× | 6 / 8 / 6 |
| Birmingham | 2 | 8,242.621 | 16,877.005 | 8,206.077 | 2.05× | 0.996× | 9 / 13 / 8 |
| Philadelphia | 1 | 47,966.538 | 184,450.337 | 68,226.730 | 3.85× | 1.42× | 26 / 38 / 26 |

PANTA was faster than iGP on **10 of 10 networks** (83 of 84 blocks), with a **1.88×** geometric mean speedup. Against iGP (48), PANTA won **7 of 10 networks** (60 of 84 blocks), averaging **1.18×** by the same measure. iGP (48) was faster on EMA, Berlin Center and Birmingham. The Birmingham difference was under 0.5%. On Chicago Sketch, PANTA's advantage fell from 2.20× to 1.05×. The comparison is sensitive to initialization, pricing and scheduling.

## What changes between the methods?

For one OD pair, let $C_r$ and $f_r$ denote a stored path's cost and flow. Choose $s$ with minimum cost. Following [Jayakrishnan et al. (1994), step 3](https://escholarship.org/uc/item/2hf4541x), use a unit step multiplier. For every other path $r$ with positive curvature, compute

$$
h_{rs}=\sum_{a\in r\triangle s}t'_a(x_a),\qquad
\delta_r=\min\left(f_r,\frac{C_r-C_s}{h_{rs}}\right).
$$

Here $r\triangle s$ contains links on exactly one of the two paths. A tie gives zero transfer. If $h_{rs}=0$ and $C_r>C_s$, transfer all of $f_r$. Subtract $\delta_r$ from each donor and add $\sum_{r\ne s}\delta_r$ to $s$. All donors see the same prices and derivatives within an OD. Refresh affected links before the next OD and drop empty paths. PANTA's inner sweeps use a largest-flow pivot, pool identical link changes across ODs and reprice after each group.

| Setting | iGP | iGP (48) |
|---|---|---|
| Initial load | All origins at free-flow costs | Update costs between origins |
| Path generation | Exact shortest paths | PANTA's pricing tolerance |
| Gap evaluation | Full every round | PANTA's early rejection and full certification |
| Inner sweep cap | 1,000 | 48 |
| Recompute all OD spreads | Every 100 sweeps | Every 5 sweeps |
| OD screening threshold | Half the previous relative gap | PANTA's cost threshold |

**iGP** uses the schedule in [Algorithm 2 of the preprint](https://doi.org/10.13140/RG.2.2.18661.09447). The first threshold uses the gap after the initial load. The spread is the maximum minus minimum stored path cost immediately before an OD update. Between full refreshes, revisit an OD when its cached spread exceeds the threshold. End the inner loop when no OD qualifies.

**iGP (48)** is a sensitivity test. It keeps the GP step and OD screening, sharing PANTA's initialization, pricing rule, gap checks and sweep cap. The five-sweep refresh is a benchmark choice. This comparison still varies several update rules. The [ablations](ablations.md) isolate individual changes within PANTA.

## Verification and reproduction

- The [runner](compare_igp.py) checks the [20 TNTP inputs](sources.csv) against their Git blob IDs. It inserts the [GP update](igp.inc) into a build-directory copy of the solver, reusing the same path storage, BPR costs, shortest-path routines and [timing driver](ablate.cpp). The [three-route test](test_igp.cpp) checks shared-link cancellation, the equilibrium split and, with one inner sweep, simultaneous donor updates.
- Timed processes ran one at a time on the same logical CPU of a shared AMD EPYC 9V74. The build used Linux, GCC 14.2, C++17 and `-O3 -march=native`. Each process times one `solve()` call with `return_paths=false`. Timing includes initialization and internal gap checks and excludes input, output and independent verification. All builds use a 500-round limit. During parts of the Philadelphia block, untimed checks ran on other cores.
- The first Philadelphia block ended when the OS killed iGP. We discarded that block and reran all three methods with the same [path storage cleanup](compact.inc). At 150 million stored link indices, it copies reachable paths in their original order between rounds. Cleanup time is included. PANTA's exported flows were byte-identical to its uncompacted run on Philadelphia and the earlier grouped runs on all networks.
- The [independent audit](audit.cpp) recomputes the relative gap using Dijkstra for each distinct link-flow file per network. It checks a gap at most $10^{-8}$, maximum node and centroid imbalance below $10^{-5}$, minimum link flow at least $-10^{-7}$ and zero extra flow. The runner's local CSV records order, CPU, elapsed time, rounds, both gaps, balance, minimum flow and file digest.
- Use ratios within each timed experiment. The [Greedy tests](README.md) and [component tests](ablations.md) used separate runs. Small differences and especially the single Philadelphia block are descriptive.

To repeat the benchmark, use Linux, Python 3.9 or later and g++. Put the pinned files in `data/` and run from the repository root. The first command creates a local CSV. The second checks the blocks and recalculates the medians and geometric means.

```sh
python3 benchmarks/compare_igp.py --run data --output build/repeat.csv
python3 benchmarks/compare_igp.py --output build/repeat.csv
```

Use a fresh CSV path for each experiment. To test only Sioux Falls, add `--network SiouxFalls` to both commands. The full suite needs several GB of memory for Philadelphia.
