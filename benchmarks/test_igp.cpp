#include "path_newton.hpp"
#include <cmath>
#include <stdexcept>
#include <iostream>

using namespace path_newton;

void check(const Result& result, std::vector<double> expected, double tolerance) {
    if (result.flow.size() != expected.size()) throw std::logic_error("Incorrect dimensions");
    for (size_t i = 0; i < expected.size(); ++i) {
        if (!(std::abs(result.flow[i] - expected[i]) < tolerance)) {
            for (double f : result.flow) std::cerr << f << " ";
            throw std::logic_error("Incorrect GP step");
        }
    }
}

int main() {
    // A shared prefix with slope 5 and three parallel options with costs 1+x, 2+x, 3+x.
    Network g{3, {{1,2,1,1,5,1}, {2,3,1,1,1,1}, {2,3,2,2,1,1}, {2,3,3,3,1,1}}, {{1,3,9}}};
    Options o;
    o.sweeps = 1;
    o.max_rounds = 1;
    check(solve(g, o), {9,5,4,0}, 1e-10);
#if !PAPER
    // Both donors send 1.5 to the new route before repricing. One inner sweep
    // then moves 0.75 to the first route, which wins the tie for cheapest.
    o.max_rounds = 2;
    check(solve(g, o), {9,4.25,2.5,2.25}, 1e-10);
#endif
    auto result = solve(g);
    if (!result.converged) throw std::logic_error("GP did not converge");
    check(result, {9,4,3,2}, 1e-4);
}
