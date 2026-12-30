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

### Default relative gap

All solvers reached a verified gap of $10^{-8}$ or less on one CPU thread. **Speedup** divides the baseline median time by PANTA’s median time. Above 1× favors PANTA.

- **Algorithms.** Our [iGP reimplementation](benchmarks/igp.md) follows the schedule of Xie, Nie and Liu (2018). **iGP (48)** shares PANTA's initialization, pricing rule, gap checks and 48-sweep cap. Both cancel shared links. [Optimized Greedy](benchmarks/README.md) also allows 48 sweeps.
- **Ablations.** [Time saved](benchmarks/ablations.md) compares exact curvature with summed path derivatives (grouping off), then grouped with individual exchanges (exact curvature). Negative means slower. The two savings are measured separately.

| Network | iGP | iGP (48) | Greedy | Curvature | Grouping |
|---|---:|---:|---:|---:|---:|
| Sioux Falls | 1.93× | 1.59× | 2.67× | +2.2% | +13.8% |
| EMA | 1.50× | 0.86× | 1.41× | +22.0% | −13.7% |
| Anaheim | 1.72× | 1.49× | 3.92× | +57.5% | +2.6% |
| Berlin district | 1.37× | 1.01× | 0.92× | −20.7% | +5.9% |
| Chicago Sketch | 2.20× | 1.05× | 1.62× | +17.7% | +4.7% |
| Barcelona | 1.75× | 1.14× | 6.42× | +64.3% | +4.0% |
| Winnipeg | 1.51× | 1.55× | 3.44× | +40.9% | +11.7% |
| Berlin Center | 1.74× | 0.98× | 1.03× | −17.4% | −1.0% |
| Birmingham | 2.05× | 0.996× | 2.52× | −7.0% | +21.4% |
| Philadelphia | 3.85× | 1.42× | 3.34× | +16.1% | +16.9% |
| **Wins** | **10/10** | **7/10** | **9/10** | **7/10** | **8/10** |
| **Geometric mean** | **1.88×** | **1.18×** | **2.31×** | **+23.2%** | **+7.1%** |

Geometric means weight networks equally. Philadelphia has one run per solver in each comparison. Small differences can reflect timing noise.

[iGP benchmark code](benchmarks/compare_igp.py) · [Greedy runs](benchmarks/trials.csv) · [Ablation runs](benchmarks/components.csv) · [Direction counts](benchmarks/directions.csv)

### Tighter convergence

In a [separate rerun](benchmarks/convergence/), a pass required both solver convergence and an independent gap check on flows rebuilt from the returned paths. Speedups are geometric means. Parentheses show PANTA wins among networks **both methods passed**. A dash means no shared passes.

| Relative gap | PANTA passed | vs. iGP | vs. iGP (48) | vs. Greedy |
|---|---:|---:|---:|---:|
| $10^{-12}$ | 10/10 | 2.03× (10/10) | 1.26× (7/10) | 4.91× (8/9) |
| $10^{-15}$ | 6/10 | 1.93× (4/4) | 1.25× (5/5) | — |
| $10^{-15}$, extended | 10/10 | 1.42× (8/9) | 1.44× (10/10) | 2.94× (4/4) |

The experimental build uses extended precision, a lower exchange cutoff where applicable and longer time limits. PANTA’s geometric mean runtime at $10^{-15}$ with these changes was 4.77× its standard runtime at $10^{-12}$. The package default remains $10^{-8}$.

## C++

[Build with CMake](PACKAGE.md) and link `PaNTA::PaNTA`, or run `make && make test` and link `build/libpath_newton.a`.

```cpp
#include "path_newton.hpp"

int main() {
    path_newton::Network net{2, {{1,2,5,1}, {1,2,5,1}}, {{1,2,10}}};
    auto result = path_newton::solve(net);  // Five units on each link.
    return result.converged ? 0 : 1;
}
```
