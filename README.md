# PAth Newton for Traffic Assignment (PANTA)

A C++17 solver for static user equilibrium. It maintains feasible route flows while updating link costs.

## Network notation and objective

On the directed network $G=(V,A)$, origin–destination (OD) pair $w$ has demand $q_w$ and feasible paths $P_w$. Each path $p$ has link incidence vector $b_p$ and flow $f_p$. Link $a$ carries flow $x_a$ and has nondecreasing travel time $t_a(x_a)$. For capacity $u_a$ and free-flow time $t_a^0$, the solver uses $t_a(x_a)=t_a^0[1+\alpha_a(x_a/u_a)^{\beta_a}]$. It minimizes the Beckmann objective

$$
\Phi(x)=\sum_{a\in A}\int_0^{x_a} t_a(z) dz
$$

over feasible assignments

$$
x=\sum_w\sum_{p\in P_w} b_p f_p,\qquad
\sum_{p\in P_w} f_p=q_w,\qquad f_p\ge 0.
$$

## Algorithm

**1. Generate paths.** Load each origin's demand onto its shortest paths, updating travel times between origins. In each round, update the previous shortest-path trees, insert missing paths and try local exchanges with the newly priced paths. Remove empty paths.

**2. Compute the Newton direction.** For each OD pair, use the largest-flow path as a pivot and pair it with each alternative. Moving $\delta$ units from path $r$ to path $p$ changes link flows by $\delta c$, where $c=b_p-b_r$. The slope and curvature of $\Phi(x+\delta c)$ at zero are

$$
g=c^\top t(x),\qquad
\kappa=c^\top Hc=\sum_{a\in A}c_a^2 t'_a(x_a).
$$

Here $H$ is diagonal with $H_{aa}=t'_a(x_a)$. A link common to both paths has $c_a=0$. If shared links contribute 9 to each path derivative and the exclusive portions contribute 1 each, the sum of path derivatives is 20. The exact curvature is 2. Solving $g+\kappa\delta=0$ then gives a tenfold larger trial shift before clipping.

**3. Pool identical exchanges.** Cancel shared links and group identical remaining link sequences, reversing the direction of a pair if needed. Orient each group toward the cheaper path so the saving $d=-g$ is positive. Each member $j$ can donate at most its current flow $f_{r_j}$. All members produce the same link change per unit shifted. For positive curvature the relaxed step is

$$
U=\sum_j f_{r_j},\qquad
\delta=\min\left(U,\frac{\omega d}{\kappa}\right).
$$

Use $\omega=1$ for local exchanges and $\omega=1.32$ for up to 48 grouped sweeps per round. Skip negligible cost differences. If $\kappa=0$, try $U$. If the new cost advantage $d'$ falls below $-(\omega-0.9)d$, shorten the step to $\delta d/(d-d')$.

**4. Update flows.** Allocate the accepted shift across donors in order, taking no more than each has. Each allocation $\delta_j$ preserves its OD demand, and $\sum_j\delta_j=\delta$.

$$
f_{r_j}\leftarrow f_{r_j}-\delta_j,\qquad
f_{p_j}\leftarrow f_{p_j}+\delta_j,\qquad
x\leftarrow x+\delta c.
$$

Refresh affected link costs and read the remaining donor flows before the next exchange.

**5. Check equilibrium.** Let $\ell_w(x)$ be the shortest travel time for OD pair $w$ at fixed link costs. Repeat until a full check satisfies

$$
\frac{x^\top t(x)-\sum_w q_w\ell_w(x)}{x^\top t(x)}
\le \varepsilon.
$$

Each OD contributes nonnegative excess cost, so a partial sum can reject a round early. At the default 500-round limit, inspect `Result::converged`.

## Results

### What did each idea contribute?

Each percentage is the reduction in median solve time when enabling one feature, measured on a single CPU thread at relative gap $10^{-8}$. **Negative means slower.** Philadelphia has two paired runs for curvature and one for grouping. Small differences can reflect timing noise.

- **Curvature** replaces the sum of the two path derivatives with the exact directional curvature. Grouping stays off and both versions scan the same links.
- **Grouping** switches `Options::group` from false to true with exact curvature in both runs.
- **Candidates → groups** counts exchanges before and after merging, summed over rounds of the grouped run. The two percentages come from separate experiments and cannot be added.

| Network | Curvature | Grouping | Candidates → groups |
|---|---:|---:|---:|
| Sioux Falls | +2.2% | +13.8% | 504 → 331 |
| EMA | +22.0% | −13.7% | 72 → 52 |
| Anaheim | +57.5% | +2.6% | 222 → 149 |
| Berlin district | −20.7% | +5.9% | 109 → 56 |
| Chicago Sketch | +17.7% | +4.7% | 12,059 → 4,267 |
| Barcelona | +64.3% | +4.0% | 2,260 → 1,102 |
| Winnipeg | +40.9% | +11.7% | 3,711 → 2,211 |
| Berlin Center | −17.4% | −1.0% | 1,424 → 697 |
| Birmingham | −7.0% | +21.4% | 71,734 → 26,901 |
| Philadelphia | +16.1% | +16.9% | 1,794,248 → 588,708 |

Exact curvature reduced median time on **7 of 10 networks** and grouping on **8 of 10**. Chicago Sketch had 64.6% fewer directions but saved only 4.7% of solve time. On EMA, grouping added a round and cost 13.7% more time.

### Full solver versus optimized Greedy

Both methods share path storage, shortest-path routines, initialization and the 48-sweep cap. This comparison includes differences in scheduling and update rules. Times are median milliseconds.

| Network | Runs | Greedy (ms) | Path Newton (ms) | Speedup | Time saved |
|---|---:|---:|---:|---:|---:|
| Sioux Falls | 17 | 1.483 | 0.555 | 2.67× | +62.6% |
| EMA | 17 | 0.661 | 0.469 | 1.41× | +29.1% |
| Anaheim | 13 | 6.970 | 1.780 | 3.92× | +74.5% |
| Berlin district | 11 | 8.184 | 8.850 | 0.92× | −8.1% |
| Chicago Sketch | 7 | 179.395 | 110.681 | 1.62× | +38.3% |
| Barcelona | 7 | 200.071 | 31.154 | 6.42× | +84.4% |
| Winnipeg | 7 | 188.003 | 54.651 | 3.44× | +70.9% |
| Berlin Center | 3 | 1,437.839 | 1,395.687 | 1.03× | +2.9% |
| Birmingham | 1 | 16,479.479 | 6,543.987 | 2.52× | +60.3% |
| Philadelphia | 1 | 121,489.191 | 36,341.871 | 3.34× | +70.1% |

The full solver won **9 of 10 networks** with a **2.31×** geometric mean speedup. Birmingham and Philadelphia have one run per solver in this comparison. In a separate seven-network test against the [public Greedy implementation](https://github.com/junxie016/Open-TNM/tree/a1d4be79c2c79636b32867d3b3cf2220c1c31029/Greedy), the speedup was **13.18×**. That figure also includes implementation differences.

[Component tests and timings](benchmarks/ablations.md) · [Greedy trials](benchmarks/README.md) · [C++ API](include/path_newton.hpp) · [Example](examples/solve.cpp)

## C++

Run `make && make test`. Link against `build/libpath_newton.a`.

```cpp
#include "path_newton.hpp"

int main() {
    path_newton::Network net{2, {{1,2,5,1}, {1,2,5,1}}, {{1,2,10}}};
    auto result = path_newton::solve(net);  // Five units on each link.
    return result.converged ? 0 : 1;
}
```
