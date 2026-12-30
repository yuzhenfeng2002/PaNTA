# Convergence at stricter relative gaps

This experiment compares PANTA, two [iGP schedules](../igp.md) and an [optimized Greedy update](greedy.inc) on the same ten [TNTP networks](../sources.csv). The controls are local C++ implementations. The extended build is experimental. The benchmark generates its solver copies under `build/convergence/` and leaves the library untouched.

## Results

The table counts networks that passed both the solver and the independent audit. Speedups use only those networks where both methods passed. Each network contributes one ratio of median times to the geometric mean. This rerun has its own $10^{-8}$ baseline, so its timings differ from the original [default benchmark](../../README.md#default-relative-gap).

| Relative gap | PANTA | iGP | iGP (48) | Greedy |
|---|---:|---:|---:|---:|
| $10^{-8}$ | 10/10 | 10/10 | 10/10 | 10/10 |
| $10^{-12}$ | 10/10 | 10/10 | 10/10 | 9/10 |
| $10^{-15}$ | 6/10 | 5/10 | 6/10 | 0/10 |
| $10^{-15}$, extended | 10/10 | 9/10 | 10/10 | 4/10 |

At $10^{-8}$, PANTA’s geometric mean speedups in this rerun were 1.76× against iGP, 1.21× against iGP (48) and 2.26× against Greedy.

At $10^{-12}$, PANTA was 2.03× as fast as iGP and 1.26× as fast as iGP (48). The latter shares PANTA’s initialization, pricing, gap screening and sweep cap. These comparisons measure the combined effect of several algorithm choices. See the [separate ablations](../ablations.md) for curvature and grouping.

At $10^{-15}$, standard PANTA and iGP (48) each passed six networks, with five in common. With extended arithmetic, both passed all ten. PANTA was faster on all ten with a 1.44× geometric mean speedup. The [main table](../../README.md#tighter-convergence) gives the other comparisons.

## Network comparisons

[160 per-network results](results.csv) · [867 timed solves](trials.csv) · [Seven numerical checks](checks.csv)

Times are medians in milliseconds. Speedup divides the baseline median by PANTA’s median. A dash means the pair did not both pass. The rounds column counts PANTA’s outer rounds.

### Standard arithmetic at $10^{-12}$

| Network | PANTA (ms) | Rounds | vs. iGP | vs. iGP (48) | vs. Greedy |
|---|---:|---:|---:|---:|---:|
| Sioux Falls | 1.42 | 10 | 2.36× | 2.30× | 3.11× |
| EMA | 0.60 | 3 | 2.25× | 0.94× | 1.47× |
| Anaheim | 3.01 | 7 | 1.66× | 1.33× | — |
| Berlin district | 13.02 | 4 | 1.44× | 0.98× | 0.83× |
| Chicago Sketch | 158.25 | 11 | 2.49× | 1.08× | 2.16× |
| Barcelona | 42.36 | 11 | 2.24× | 1.33× | 93.54× |
| Winnipeg | 131.73 | 16 | 1.17× | 1.52× | 4.31× |
| Berlin Center | 2,822.90 | 7 | 1.62× | 0.92× | 14.15× |
| Birmingham | 9,782.27 | 12 | 2.37× | 1.21× | 8.01× |
| Philadelphia | 74,435.07 | 35 | 3.79× | 1.47× | 4.47× |

Greedy reached the 500-round cap on Anaheim. Barcelona had an unusually large effect on the Greedy comparison. Across the nine shared passes, the median speedup was 4.31× and the geometric mean was 4.91×.

### Standard arithmetic at $10^{-15}$

PANTA passed on Sioux Falls, Anaheim, Berlin district, Barcelona, Winnipeg and Berlin Center. The remaining four cases show why the stopping flag and an independent check are both useful.

| Network | Solver gap | Checked gap | Outcome |
|---|---:|---:|---|
| EMA | 1.191e-15 | 1.094e-15 | Round cap |
| Chicago Sketch | 3.543e-15 | 2.595e-16 | No stop |
| Birmingham | 1.079e-14 | 1.312e-15 | Time cap |
| Philadelphia | 9.473e-16 | 1.837e-15 | Audit miss |

On EMA, lowering the exchange cutoff alone reduced the run from 500 rounds to four and gave a checked gap of 8.87e-17. On Philadelphia, widening the solver arithmetic alone gave 5.51e-16. A separate binary128 audit confirmed the same four borderline decisions tested in [checks.csv](checks.csv).

### Extended arithmetic at $10^{-15}$

| Network | PANTA (ms) | Rounds | vs. iGP | vs. iGP (48) | vs. Greedy |
|---|---:|---:|---:|---:|---:|
| Sioux Falls | 8.08 | 13 | 1.71× | 1.89× | 1.89× |
| EMA | 2.28 | 4 | 2.77× | 1.13× | 1.83× |
| Anaheim | 8.29 | 8 | 1.47× | 1.36× | — |
| Berlin district | 31.38 | 5 | 1.53× | 1.13× | — |
| Chicago Sketch | 486.12 | 12 | 1.66× | 1.17× | 4.05× |
| Barcelona | 643.68 | 12 | 1.003× | 1.68× | — |
| Winnipeg | 3,526.49 | 20 | 0.71× | 1.94× | 5.35× |
| Berlin Center | 6,933.24 | 7 | 1.63× | 1.12× | — |
| Birmingham | 71,996.66 | 13 | 1.14× | 1.23× | — |
| Philadelphia | 139,463.47 | 35 | — | 2.18× | — |

The published-schedule iGP hit the Philadelphia time limit. Its Barcelona time was within 1% of PANTA’s. The median times, final gaps and outcomes for every solver are in [results.csv](results.csv).

## How a run passes

The [auditor](driver.cpp) checks path connectivity, valid through nodes and positive route flows. It measures demand error before rescaling each OD’s paths to the original demand. It then rebuilds link flows with compensated summation, recomputes BPR travel times and runs a separate Dijkstra search.

Let $C_p$ and $\ell_w$ be the path cost and shortest OD cost at the rebuilt flows. The audit uses

$$
\hat f_p = \frac{q_w f_p}{\sum_{r\in P_w} f_r},
\qquad
g = \frac{\sum_w \sum_{p\in P_w}\hat f_p (C_p-\ell_w)}
{\sum_w \sum_{p\in P_w}\hat f_p C_p}.
$$

Summing nonnegative excess costs avoids cancellation between two network totals. A pass requires `Result::converged` and $g \leq \varepsilon$ with no extra gap allowance. The pre-normalization OD error and discrepancy between returned and rebuilt link flows must each be below $10^{-5}$ in maximum absolute value. The minimum returned link flow must be at least $-10^{-7}$.

- **Audit miss** means the solver declared convergence but the reconstructed assignment missed the target.
- **No stop** means the reconstructed assignment passed at the limit but the solver did not declare convergence.
- **Time cap** and **round cap** indicate a missed target at a limit. Time is checked between rounds, so a run can exceed its budget by one round.

## Precision and timing

| Setting | Standard | Extended |
|---|---|---|
| Flow and cost updates | `double` | `long double` with a 64-bit significand |
| Minimum cost difference for PANTA, iGP (48) and Greedy | $10^{-14}$ | $10^{-18}$ |
| Time limit per solve | 120 s | 180 s |
| Philadelphia time limit | 360 s | 480 s |
| Outer round limit | 500 | 500 |
| Trials per case | 1–12 | 1–7 |

Both builds read the same binary64 inputs. The published-schedule iGP uses half the preceding relative gap for screening in both builds. The experimental comparison changes arithmetic, screening and time budgets together. Its results cannot isolate the contribution of precision alone.

The experiment used GCC 14.2 with C++17, `-O3 -march=native` and one pinned thread per solver on a shared AMD EPYC 9V74. Separate solves ran concurrently. Standard methods ran in randomized blocks. Extended Greedy and the extended Philadelphia cases ran separately. Birmingham and Philadelphia had one trial per setting. Small margins can reflect timing noise.

Timing includes initialization, solver checks and link output. It excludes parsing, route export and the independent audit. Only the first trial exports routes. Later trials must reproduce its round count, stop flag and reported gap. These networks were also used during solver development.

## Reproduce

To verify the published arithmetic without compiling a solver or downloading networks, run these commands at the repository root with Python 3.9 or later.

```sh
python3 benchmarks/convergence/summarize.py benchmarks/convergence/trials.csv --csv reproduced.csv
diff -u benchmarks/convergence/results.csv reproduced.csv
```

To run new solves, use Linux, Python 3.9+ and GCC with extended `long double`. Place the unmodified input files under `data/` using the names in [sources.csv](../sources.csv). The runner checks each input’s Git blob ID. Run from the repository root with fresh output paths.

```sh
# Smoke test on one network
python3 benchmarks/convergence/run.py data build/quick.csv --network SiouxFalls --once
python3 benchmarks/convergence/summarize.py build/quick.csv

# All four settings and ten networks
python3 benchmarks/convergence/run.py data build/trials.csv
python3 benchmarks/convergence/summarize.py build/trials.csv --csv build/results.csv

# Separate precision and cutoff checks, including GCC binary128 audits
python3 benchmarks/convergence/run.py data build/checks.csv --checks
```

The full suite takes substantial time and several GB of memory. Use `--cpu N` to select a logical CPU. The runner executes solves sequentially. Times and the round at which a time limit is reached will vary.

In the trial log, `matched` means iGP (48). The `signed_*` fields record the difference between total and shortest-path travel time divided by total time. The `excess_*` fields use the path formula above. The suffixes `returned` and `rebuilt` distinguish the two link-flow vectors. Audit fields are blank for repeats. In the summary, `speedup` is baseline time divided by PANTA time and is blank when a comparison is unavailable.

The diagnostics hold the target at $10^{-15}$. The `lower` variant changes only PANTA’s minimum exchange cutoff. The `wide` variant changes only solver arithmetic. The `quad` variant keeps standard solver arithmetic and uses a 113-bit significand in the external audit.
