#include "path_newton.hpp"
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <utility>

using namespace path_newton;

void check(bool ok) {
    if (!ok) throw std::runtime_error("Assignment test failed");
}

void check_routes(const Network& g, const Result& r) {
    std::map<std::pair<int, int>, double> demand;
    std::vector<double> reconstructed(g.links.size());
    for (auto q : g.demands) demand[{q.origin, q.destination}] += q.volume;
    for (const auto& p : r.paths) {
        check(p.flow > 0);
        demand[{p.origin, p.destination}] -= p.flow;
        int v = p.origin;
        for (auto a : p.links) {
            check(g.links.at(a).tail == v);
            reconstructed[a] += p.flow;
            v = g.links[a].head;
        }
        check(v == p.destination);
    }
    for (const auto& entry : demand) check(std::abs(entry.second) < 1e-8);
    for (size_t a = 0; a < reconstructed.size(); ++a)
        check(std::abs(reconstructed[a] - r.flow.at(a)) < 1e-8);
}

int main() {
    // Two origins share two parallel links. Costs are 1+x and 3+x.
    Network g{5, {{1,3,10,1,0}, {2,3,10,1,0}, {3,4,1,1,1,1},
                  {3,4,3,3,1,1}, {4,5,10,1,0}}, {{1,5,6}, {2,5,4}}};
    for (bool group : {false, true}) {
        Options opts;
        opts.group = group;
        Result r = solve(g, opts);
        check(r.converged && r.relative_gap <= 1e-8);
        check_routes(g, r);
        check(std::abs(r.flow[2] - 6) < 1e-6 && std::abs(r.flow[3] - 4) < 1e-6);
    }

    Network bpr{2, {{1,2,5,1}, {1,2,5,1}}, {{1,2,10}}};
    auto r = solve(bpr);
    check(r.converged && std::abs(r.flow[0] - 5) < 1e-5);
    check_routes(bpr, r);
    Options limit;
    limit.max_rounds = 0;
    auto init = solve(bpr, limit);
    check(!init.converged && init.rounds == 0 && init.relative_gap > 0.5);
    check_routes(bpr, init);

    // With centroid blocking, the cheaper route through node 2 is inadmissible.
    Network blocked{3, {{1,2,10,1}, {2,3,10,1}, {1,3,10,9}}, {{1,3,1}}, 3};
    check(solve(blocked).flow.at(2) == 1);
    blocked.links.pop_back();
    try {
        solve(blocked);
        check(false);
    } catch (const std::invalid_argument&) {}
    Network empty{2, {}, {}};
    check(solve(empty).relative_gap == 0);
    std::cout << "All assignment tests passed.\n";
}
