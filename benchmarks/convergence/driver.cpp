// Independent route-based audit for the benchmark. No production links or costs are modified.
#include "path_newton.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <stdexcept>
#include <vector>

using namespace path_newton;
using std::vector;
using Clock = std::chrono::steady_clock;
using Scalar = decltype(Options::tolerance);

namespace {
Clock::time_point start, finish;
double seconds;
}

// These hooks are inserted in the temporary solver source by build.py.
void mark() { finish = Clock::now(); }
bool expired() { return std::chrono::duration<double>(Clock::now() - start).count() >= seconds; }

#ifdef QUAD
#include <quadmath.h>
using Real = __float128;
Real power(Real x, Real y) { return powq(x, y); }
bool finite_value(Real x) { return finiteq(x); }
std::ostream& operator<<(std::ostream& os, Real value) {
    char buffer[96];
    quadmath_snprintf(buffer, sizeof(buffer), "%.32Qe", value);
    return os << buffer;
}
#else
using Real = long double;
static_assert(std::numeric_limits<Real>::digits >= 64, "Use extended precision for the audit");
Real power(Real x, Real y) { return std::pow(x, y); }
bool finite_value(Real x) { return std::isfinite(x); }
#endif

namespace {
struct Sum {
    Real value = 0, correction = 0;
    void add(Real x) {
        const Real y = x - correction, next = value + y;
        correction = (next - value) - y;
        value = next;
    }
};

void check(bool ok) {
    if (!ok) throw std::runtime_error("Invalid assignment in convergence audit");
}

Real magnitude(Real x) { return x < 0 ? -x : x; }

void audit(const Network& net, const Result& result) {
    const int n = net.nodes, m = net.links.size();
    vector<vector<int>> adj(n + 1);
    vector<vector<Demand>> demand(n + 1);
    for (int a = 0; a < m; ++a) adj[net.links[a].tail].push_back(a);
    for (const auto& w : net.demands)
        if (w.volume > 0 && w.origin != w.destination) demand[w.origin].push_back(w);

    // Record OD discrepancies before projecting positive path flows onto demand.
    vector<Sum> flow(m);
    vector<Real> weight(result.paths.size());
    size_t j = 0;
    Real od_error = 0, link_error = 0, minimum = 0;
    for (int o = 1; o <= n; ++o) for (const auto& w : demand[o]) {
        const size_t first = j;
        Real sum = 0;
        while (j < result.paths.size() && result.paths[j].origin == o &&
               result.paths[j].destination == w.destination) sum += result.paths[j++].flow;
        check(sum > 0 && finite_value(sum));
        od_error = std::max(od_error, magnitude(sum - w.volume));
        for (size_t k = first; k < j; ++k) {
            const auto& p = result.paths[k];
            check(finite_value(p.flow) && p.flow > 0);
            weight[k] = Real(p.flow) * w.volume / sum;
            int u = o;
            for (int a : p.links) {
                const auto& e = net.links.at(a);
                check(e.tail == u && (u == o || u >= net.first_through));
                flow[a].add(weight[k]);
                u = e.head;
            }
            check(u == w.destination);
        }
    }
    check(j == result.paths.size());
    for (int a = 0; a < m; ++a) {
        check(finite_value(result.flow[a]));
        link_error = std::max(link_error, magnitude(flow[a].value - result.flow[a]));
        minimum = std::min(minimum, Real(result.flow[a]));
    }
    std::cout << ' ' << od_error << ' ' << link_error << ' ' << minimum;

    // Evaluate both gap formulas on original and reconstructed link flows.
    for (bool rebuilt : {false, true}) {
        vector<Real> cost(m), distance(n + 1);
        Sum total, shortest, excess, route_total;
        for (int a = 0; a < m; ++a) {
            const auto& e = net.links[a];
            Real x = rebuilt ? flow[a].value : result.flow[a];
            cost[a] = Real(e.free_time) * (1 + Real(e.alpha) *
                      power(std::max(Real(0), x) / Real(e.capacity), Real(e.power)));
            total.add(x * cost[a]);
        }
        j = 0;
        for (int o = 1; o <= n; ++o) {
            if (demand[o].empty()) continue;
            using Item = std::pair<Real, int>;
            std::priority_queue<Item, vector<Item>, std::greater<Item>> heap;
            std::fill(distance.begin(), distance.end(), Real(std::numeric_limits<double>::infinity()));
            distance[o] = 0;
            heap.emplace(0, o);
            while (!heap.empty()) {
                const auto [d, u] = heap.top();
                heap.pop();
                if (d != distance[u] || (u != o && u < net.first_through)) continue;
                for (int a : adj[u]) {
                    int v = net.links[a].head;
                    Real dv = d + cost[a];
                    if (dv < distance[v]) {
                        distance[v] = dv;
                        heap.emplace(dv, v);
                    }
                }
            }
            for (const auto& w : demand[o]) {
                const auto best = distance[w.destination];
                shortest.add(Real(w.volume) * best);
                while (j < result.paths.size() && result.paths[j].origin == o &&
                       result.paths[j].destination == w.destination) {
                    Real t = 0;
                    for (int a : result.paths[j].links) t += cost[a];
                    check(finite_value(t) && t >= best);
                    route_total.add(weight[j] * t);
                    excess.add(weight[j] * (t - best));
                    ++j;
                }
            }
        }
        check(j == result.paths.size() && total.value > 0 && route_total.value > 0);
        const Real gap = excess.value / route_total.value;
        check(finite_value(gap));
        std::cout << ' ' << (total.value - shortest.value) / total.value << ' ' << gap;
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    std::string prefix = argv[1];
    auto net = read_tntp(prefix + "_net.tntp", prefix + "_trips.tntp");
    Options opt;
    opt.tolerance = sizeof(Scalar) == sizeof(double) ? std::stod(argv[2]) : std::stold(argv[2]);
    opt.return_paths = std::stoi(argv[3]);
    seconds = std::stod(argv[4]);
    start = Clock::now();
    const auto result = solve(net, opt);
    const double ms = std::chrono::duration<double, std::milli>(finish - start).count();
    std::cout << std::setprecision(20) << ms << ' ' << result.rounds << ' '
              << result.converged << ' ' << result.relative_gap;
    if (opt.return_paths) audit(net, result);
    std::cout << '\n';
}
