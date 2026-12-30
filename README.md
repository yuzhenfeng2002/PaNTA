# Path Newton for traffic assignment

A C++17 solver for static user equilibrium that returns link flows and explicit routes.

## Network notation

On $G=(V,A)$, OD pair $w$ has demand $q_w$ and paths $P_w$. Path $p$ has incidence vector $b_p$ and flow $f_p$. Link costs $t(x)$ have Jacobian $H=\operatorname{diag}(t'_a(x_a))$.

$$
x=\sum_w\sum_{p\in P_w} b_p f_p, \qquad
\sum_{p\in P_w} f_p=q_w, \qquad f_p\ge 0.
$$

## Algorithm

1. Load demand by origin. Add shortest paths and shift flow toward them.
2. Pair each alternative with the highest-flow path. Group equal directions $c=b_p-b_r$ across OD pairs.
3. Clip the relaxed Newton shift $-\omega c^\top t(x)/(c^\top Hc)$ to available donor flow and redistribute it within each group.
4. Repeat until a full shortest-path check meets the gap tolerance or the round limit is reached.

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
