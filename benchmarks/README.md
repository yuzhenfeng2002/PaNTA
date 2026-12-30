# Benchmark protocol

The timings below come from the original research executables. This repository packages the explicit-path method as a standalone C++ library. On the experiment host, building with GCC 14.2 and `-O3 -march=native` reproduced the original solver's link-flow files byte for byte on all ten networks. Library calls also construct the returned path vectors by default, so application timings can differ.

## Experiments

* **direct** compares the path solver with the [public Open-TNM implementation](https://github.com/junxie016/Open-TNM/tree/a1d4be79c2c79636b32867d3b3cf2220c1c31029/Greedy) of [Xie, Nie and Liu (2018)](https://doi.org/10.1177/0361198118774236) and an optimized control. The public code was ported to Linux and adjusted for raw time units and parallel links. The path solver won all 59 pairs against the public release and 51 of 59 against the control. The seven networks informed parameter selection.
* **path** compares the path solver with the same optimized Greedy control on ten networks. The control shares the path storage, sequential loading, shortest-path routines, gap checks and 48-sweep limit. It solves the diagonal OD quadratic and uses a different update schedule. This comparison measures the combined effect of the updates and scheduling.

Both experiments used one pinned CPU thread per solver on a shared AMD EPYC 9V74 with GCC 14.2. Each randomized block used fresh processes. Timing included initialization and internal gap checks and excluded input parsing, export and external verification. A separate Dijkstra implementation verified the relative gap $(T-S)/T$, where $T$ is total travel time and $S$ is the demand-weighted shortest-path total at the final costs. The target was $10^{-8}$.

## Ten-network comparison

Median milliseconds from **path**. Birmingham and Philadelphia have one measurement per solver. The Berlin district is Mitte–Prenzlauerberg–Friedrichshain.

| Network | Trials | Optimized Greedy | Path Newton | Speedup |
|---|---:|---:|---:|---:|
| Sioux Falls | 17 | 1.483 | 0.555 | 2.67× |
| EMA | 17 | 0.661 | 0.469 | 1.41× |
| Anaheim | 13 | 6.970 | 1.780 | 3.92× |
| Berlin district | 11 | 8.184 | 8.850 | 0.92× |
| Chicago Sketch | 7 | 179.395 | 110.681 | 1.62× |
| Barcelona | 7 | 200.071 | 31.154 | 6.42× |
| Winnipeg | 7 | 188.003 | 54.651 | 3.44× |
| Berlin Center | 3 | 1437.839 | 1395.687 | 1.03× |
| Birmingham | 1 | 16479.479 | 6543.987 | 2.52× |
| Philadelphia | 1 | 121489.191 | 36341.871 | 3.34× |

## Inspect or rerun

Run `python3 benchmarks/summarize.py` with Python 3.8+ to recalculate the tables from [paired measurements](trials.csv). Each row contains the stage, network, method, block, execution order, milliseconds and verified gap. Method codes are `tnm` for Open-TNM, `greedy` for the control and `route` for Path Newton. Speedups use the unrounded ratios of per-network medians with equal weight across networks.

For a new solve, obtain both TNTP files from [the pinned input list](sources.csv), run `make` at the repository root, then use the following command with your local file names.

```sh
./build/solve SiouxFalls_net.tntp SiouxFalls_trips.tntp > sioux.flow
```

The output gives tail, head and flow in input order. Diagnostics go to standard error. The C++ interface uses one-based node IDs and zero-based link indices. Link times follow the BPR function with nonnegative alpha, positive capacity and power zero or at least one. Tolls, distance charges and intrazonal demand are excluded. Set `Options::return_paths` to false to omit route export. Check `Result::converged` when using a round limit.

The original experiments used shortest-path infrastructure from [iTAPAS-cpp](https://github.com/mwlevin/iTAPAS-cpp/tree/85853de6c85be1261ae1846d76fc27156401516f). The standalone library and tests need only C++17. Related methods include [gradient projection](https://escholarship.org/uc/item/2hf4541x) and [paired alternative segments](https://doi.org/10.1016/j.trb.2009.11.004).
