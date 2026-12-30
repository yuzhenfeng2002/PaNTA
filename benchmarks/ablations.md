# What changes when we switch one feature?

Each test measures one change at a time. For every network we compare two medians over the same paired runs. Time saved is 100 × (1 − new median / baseline median). Positive values mean faster solves. A win is a faster solve in the same block. Rounds count complete path generation and refinement passes, baseline first.

## 1. Curvature with grouping disabled

Both versions use the same rules for generating pairs, choosing pivots, initializing flows and updating costs. The search tolerances, relaxation and sweep cap also match. Only the curvature in the Newton denominator changes. Let $s$ be the sum of current link cost derivatives over the links shared by paths $p$ and $r$.

$$
\kappa_{D}=b_p^\top H b_p+b_r^\top H b_r,\qquad
\kappa_{E}=\kappa_{D}-2s.
$$

The [benchmark build](curvature.py) computes $s$ in both modes, adding twice its value to the exact curvature in diagonal mode and zero times its value in exact mode. This controls for the cost of looking up common links. It measures the effect of the step size on the subsequent solve. The diagonal variant still uses sequential path exchanges. Greedy solves a different OD subproblem.

| Network | Pairs | Diagonal (ms) | Exact (ms) | Time saved | Wins | Rounds |
|---|---:|---:|---:|---:|---:|---:|
| Sioux Falls | 24 | 0.867 | 0.848 | +2.2% | 19/24 | 6 → 6 |
| EMA | 24 | 0.777 | 0.606 | +22.0% | 22/24 | 4 → 3 |
| Anaheim | 20 | 6.406 | 2.722 | +57.5% | 20/20 | 9 → 5 |
| Berlin district | 16 | 9.859 | 11.904 | −20.7% | 1/16 | 3 → 4 |
| Chicago Sketch | 12 | 190.707 | 156.968 | +17.7% | 9/12 | 8 → 10 |
| Barcelona | 12 | 124.757 | 44.526 | +64.3% | 12/12 | 10 → 10 |
| Winnipeg | 12 | 144.235 | 85.264 | +40.9% | 12/12 | 9 → 10 |
| Berlin Center | 6 | 2,010.257 | 2,360.134 | −17.4% | 0/6 | 5 → 6 |
| Birmingham | 4 | 10,396.671 | 11,122.997 | −7.0% | 1/4 | 7 → 11 |
| Philadelphia | 2 | 91,082.331 | 76,448.243 | +16.1% | 2/2 | 17 → 26 |

Barcelona needed ten rounds either way. The exact step reduced time within those rounds. In the Berlin district, exact curvature needed four rounds instead of three. The larger trial step can change which paths remain active, so the effect depends on the network.

## 2. Grouping with exact curvature

This comparison uses the unchanged library. Both modes cancel common links. The only switch is `Options::group`. Enabling it lets different OD pairs share a single update when their signed link sequences match. Available donor flows and the order of updates can change the iteration trajectory.

| Network | Pairs | Single (ms) | Grouped (ms) | Time saved | Wins | Rounds |
|---|---:|---:|---:|---:|---:|---:|
| Sioux Falls | 32 | 0.799 | 0.689 | +13.8% | 27/32 | 6 → 7 |
| EMA | 32 | 0.586 | 0.666 | −13.7% | 7/32 | 3 → 4 |
| Anaheim | 24 | 2.607 | 2.540 | +2.6% | 17/24 | 5 → 5 |
| Berlin district | 24 | 12.843 | 12.084 | +5.9% | 14/24 | 4 → 4 |
| Chicago Sketch | 14 | 141.146 | 134.476 | +4.7% | 13/14 | 10 → 10 |
| Barcelona | 14 | 46.890 | 44.996 | +4.0% | 11/14 | 10 → 11 |
| Winnipeg | 14 | 85.472 | 75.446 | +11.7% | 14/14 | 10 → 10 |
| Berlin Center | 8 | 2,481.084 | 2,505.877 | −1.0% | 5/8 | 6 → 6 |
| Birmingham | 6 | 10,694.860 | 8,400.921 | +21.4% | 6/6 | 11 → 9 |
| Philadelphia | 1 | 65,819.269 | 54,689.878 | +16.9% | 1/1 | 26 → 26 |

[Direction counts](directions.csv) come from a separate pass over the grouped solve. Each candidate pair is counted once when the round builds its exchange list. A group is a unique signed direction in that list, up to sign. These counts exclude the local exchanges during pricing and do not multiply by the number of inner sweeps. On Chicago Sketch the solver built 4,267 groups from 12,059 candidates. Shortest-path searches and outer checks still run, so removing 64.6% of directions saved much less than 64.6% of time.

## 3. Public code and shared implementation

The original seven-network experiment timed the three solvers below within each block. The public comparison includes engineering differences. On Chicago Sketch, for instance, using the optimized Greedy control reduces the measured advantage from 14.53× to 1.72×. Times in the [separate ten-network experiment](README.md) differ because those runs were measured in different blocks.

| Network | Runs | Open-TNM (ms) | Greedy control (ms) | Path Newton (ms) | Open-TNM / Path | Control / Path |
|---|---:|---:|---:|---:|---:|---:|
| Sioux Falls | 13 | 7.295 | 1.480 | 0.556 | 13.13× | 2.66× |
| EMA | 13 | 3.607 | 0.659 | 0.451 | 7.99× | 1.46× |
| Anaheim | 9 | 47.247 | 6.558 | 1.688 | 27.99× | 3.89× |
| Berlin district | 9 | 75.691 | 7.377 | 7.884 | 9.60× | 0.94× |
| Chicago Sketch | 5 | 1,447.824 | 171.679 | 99.647 | 14.53× | 1.72× |
| Barcelona | 5 | 410.423 | 200.672 | 30.939 | 13.27× | 6.49× |
| Winnipeg | 5 | 701.662 | 190.392 | 55.203 | 12.71× | 3.45× |

## Interpretation and reproducibility

- These tests have different baselines. Do not add the percentages or use them to decompose the [Greedy comparison](README.md). The full comparison also changes the subproblem and update schedule.
- Each new component trial timed one call to `solve()` with a relative gap target of 1e-8, 48 inner sweeps at most, relaxation 1.32 and `return_paths=false`. Time includes solver construction and the returned link arrays. Parsing, file output and the external audit are excluded.
- Runs used fresh processes pinned to one logical CPU on a shared AMD EPYC 9V74 with GCC 14.2, C++17, `-O3 -march=native`. Workers for different blocks sometimes overlapped on separate CPUs. Order was balanced within each network where possible. Two overlapping Philadelphia grouping blocks ended when the operating system killed the ungrouped processes. We excluded both incomplete blocks and reran the pair serially. Philadelphia has two curvature pairs and one grouping pair. Treat those estimates and small differences elsewhere as descriptive.
- Every distinct accepted link vector passed a separate [Dijkstra audit](audit.cpp) with gap at most 1e-8, absolute node and centroid imbalance below 1e-5 and minimum link flow at least −1e-7. SHA-256 checks matched the two exact ungrouped implementations, and matched the grouped counter run to the timed grouped solve.
- [Recorded trials](components.csv) include mode, process order, CPU, solve time in milliseconds, rounds, gaps and flow hashes. Equal hashes identify identical output files. The two component tests use different executables and their raw times should only be compared within a test.

From the repository root, summarize the records with Python 3.9 or later.

```sh
python3 benchmarks/ablation.py
```

To repeat the checks, place the [pinned TNTP files](sources.csv) in `data/` under the listed names. The runner uses Linux CPU affinity and g++. Use a fresh output directory. Omit `--network SiouxFalls` for all ten networks. The largest inputs require several GB of memory.

```sh
python3 benchmarks/ablation.py --run data --network SiouxFalls --output build/repeat
```
