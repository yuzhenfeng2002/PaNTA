# Path Newton for traffic assignment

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

## Comparison

Single thread, relative gap $10^{-8}$. Speedups are geometric means of median solve-time ratios.

| Greedy baseline | Networks won | Speedup |
|---|---:|---:|
| [Open-TNM](https://doi.org/10.1177/0361198118774236) | 7/7 | 13.18× |
| Optimized control | 9/10 | 2.31× |

[Trials and methods](benchmarks/README.md) · [C++ API](include/path_newton.hpp) · [Example](examples/solve.cpp)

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
