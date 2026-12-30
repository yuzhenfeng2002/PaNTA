#include "path_newton.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace path_newton {
namespace {
using std::vector;
constexpr double infinity = std::numeric_limits<double>::infinity();

struct Route {
    double flow;
    int begin, end, next; // Range in the reverse-order arc pool and sibling index.
};
struct Member {
    int plus, minus, next;
};
struct Group {
    int begin, middle, end; // Signed direction in the compacted arc pool.
    int first_member, next_group;
};
struct Origin {
    int root;
    vector<int> pred;
    vector<std::pair<int, double>> demand;
    int first_route = 0;
};

class Solver {
    const Options opt;
    const int n, m, first;
    vector<int> tail, head, start, original;
    vector<double> base, power, coefficient, x, time, derivative;
    vector<Origin> origins;
    vector<double> label;
    vector<int> chain, queue;
    vector<unsigned char> pending;
    vector<Route> routes;
    vector<int> arcs, marks, positive, negative, packed, buckets;
    vector<Member> members;
    vector<Group> groups;
    double threshold = 0;
    int stamp = 0;

    void update(int a) {
        const double f = std::max(0.0, x[a]);
        const double p = power[a];
        double marginal = 0;
        if (p == 1) marginal = coefficient[a];
        else if (p == 4) marginal = coefficient[a] * (f * f) * f;
        else if (f > 0 && coefficient[a] != 0) marginal = coefficient[a] * std::pow(f, p - 1);
        time[a] = base[a] + marginal * f;
        derivative[a] = p * marginal;
        if (!std::isfinite(time[a])) throw std::overflow_error("Nonfinite travel time");
    }

    // Seed the first tree by a deque search. Only the origin can leave a blocked centroid.
    void initialize_tree(Origin& o) {
        std::fill(label.begin(), label.end(), infinity);
        std::fill(pending.begin(), pending.end(), 0);
        o.pred.assign(n, -1);
        std::deque<int> todo{o.root};
        label[o.root] = 0;
        while (!todo.empty()) {
            const int i = todo.front();
            todo.pop_front();
            pending[i] = 2;
            for (int a = start[i]; a < start[i + 1]; ++a) {
                int j = head[a];
                double cost = label[i] + time[a];
                if (cost >= label[j]) continue;
                label[j] = cost;
                o.pred[j] = a;
                if (j < first || pending[j] == 1) continue;
                if (pending[j]) todo.push_front(j);
                else todo.push_back(j);
                pending[j] = 1;
            }
        }
        std::fill(pending.begin(), pending.end(), 0);
    }

    // Reprice a feasible tree, then propagate improvements until the queue is empty.
    // During a gap check keep the previous generation tree intact.
    template<bool change_tree>
    void price(Origin& o, double factor) {
        std::fill(label.begin(), label.end(), infinity);
        label[o.root] = 0;
        for (int i = 0; i < n; ++i) {
            if (o.pred[i] < 0 || label[i] != infinity) continue;
            int j = i;
            while (label[j] == infinity) {
                if (o.pred[j] < 0 || chain.size() >= static_cast<size_t>(n))
                    throw std::logic_error("Invalid predecessor tree");
                chain.push_back(j);
                j = tail[o.pred[j]];
            }
            while (!chain.empty()) {
                const int v = chain.back();
                chain.pop_back();
                label[v] = label[j] + time[o.pred[v]];
                j = v;
            }
        }
        int front = 0, back = 0;
        auto relax = [&](int a, double cost) {
            const int j = head[a];
            if (cost < label[j] * factor) {
                label[j] = cost;
                if (change_tree) o.pred[j] = a;
                if (j >= first && !pending[j]) {
                    pending[j] = 1;
                    queue[back++] = j;
                    if (back > n) back = 0;
                }
            }
        };
        if (o.root < first)
            for (int a = start[o.root]; a < start[o.root + 1]; ++a) relax(a, time[a]);
        for (int a = start[first]; a < m; ++a) relax(a, label[tail[a]] + time[a]);
        while (front != back) {
            const int i = queue[front++];
            if (front > n) front = 0;
            pending[i] = 0;
            for (int a = start[i]; a < start[i + 1]; ++a) relax(a, label[i] + time[a]);
        }
    }

    int append(const Origin& o, int dest, double flow, int next) {
        const int begin = static_cast<int>(arcs.size());
        for (int j = dest; j != o.root; ) {
            const int a = o.pred[j];
            if (a < 0) throw std::invalid_argument("Unreachable demand");
            if (arcs.size() - begin >= static_cast<size_t>(n))
                throw std::logic_error("Cyclic route");
            arcs.push_back(a);
            j = tail[a];
        }
        routes.push_back({flow, begin, static_cast<int>(arcs.size()), next});
        return static_cast<int>(routes.size()) - 1;
    }

    void load() {
        for (auto& o : origins) {
            if (o.demand.empty()) continue;
            initialize_tree(o);
            o.first_route = static_cast<int>(routes.size());
            for (auto [dest, q] : o.demand) {
                int id = append(o, dest, q, -1);
                for (int k = routes[id].begin; k < routes[id].end; ++k) {
                    int a = arcs[k];
                    x[a] += q;
                    update(a);
                }
            }
        }
    }

    // A lower bound on excess cost can reject a trial early. Only a full pass
    // can certify convergence. The internal scale uses the shortest-path denominator.
    double gap(bool full) {
        long double total = 0, shortest = 0;
        for (int a = 0; a < m; ++a) total += static_cast<long double>(x[a]) * time[a];
        const double limit = opt.tolerance * total;
        const int zones = static_cast<int>(origins.size());
        const int stride = std::max(1, zones / 16);
        double excess = 0;
        int seen = 0;
        for (int k = 0; k < stride; ++k) {
            for (int i = k; i < zones; i += stride) {
                auto& o = origins[i];
                if (o.demand.empty()) continue;
                price<false>(o, 1);
                ++seen;
                int id = o.first_route;
                for (auto [v, q] : o.demand) {
                    if (!full && seen <= std::max(8, zones / 8)) {
                        for (int j = id; j >= 0; j = routes[j].next) {
                            double t = 0;
                            for (int h = routes[j].begin; h < routes[j].end; ++h) t += time[arcs[h]];
                            excess += routes[j].flow * (t - label[v]);
                        }
                    }
                    shortest += q * label[v];
                    ++id;
                }
                if (!full && seen >= 4 && excess > 1.0001 * limit)
                    return std::max(1.001 * opt.tolerance / (1 - opt.tolerance),
                                    excess / std::max(1., static_cast<double>(shortest)));
            }
        }
        if (!std::isfinite(total) || !std::isfinite(shortest))
            throw std::overflow_error("Nonfinite travel time total");
        if (total == 0) return 0;
        return std::max(0., static_cast<double>(total / shortest - 1));
    }

    // Cancel common links, including common portions between separate divergences.
    void difference(int p, int q) {
        positive.clear();
        negative.clear();
        if (++stamp == std::numeric_limits<int>::max()) {
            std::fill(marks.begin(), marks.end(), 0);
            stamp = 1;
        }
        auto a = routes[p], b = routes[q];
        for (int i = a.begin; i < a.end; ++i) marks[arcs[i]] = stamp;
        for (int i = b.begin; i < b.end; ++i) {
            int e = arcs[i];
            if (marks[e] == stamp) marks[e] = 0;
            else negative.push_back(e);
        }
        for (int i = a.begin; i < a.end; ++i)
            if (marks[arcs[i]] == stamp) positive.push_back(arcs[i]);
    }

    void group(int p, int q) {
        if (positive.empty() || negative.empty()) return;
        if (positive.front() > negative.front()) {
            positive.swap(negative);
            std::swap(p, q);
        }
        int e = positive.front();
        int h = opt.group ? buckets[e] : -1;
        for (; h >= 0; h = groups[h].next_group) {
            const auto& b = groups[h];
            if (b.middle - b.begin == static_cast<int>(positive.size()) &&
                b.end - b.middle == static_cast<int>(negative.size()) &&
                std::equal(positive.begin(), positive.end(), packed.begin() + b.begin) &&
                std::equal(negative.begin(), negative.end(), packed.begin() + b.middle)) break;
        }
        if (h < 0) {
            int begin = static_cast<int>(packed.size());
            packed.insert(packed.end(), positive.begin(), positive.end());
            int middle = static_cast<int>(packed.size());
            packed.insert(packed.end(), negative.begin(), negative.end());
            h = static_cast<int>(groups.size());
            groups.push_back({begin, middle, static_cast<int>(packed.size()), -1, buckets[e]});
            buckets[e] = h;
        }
        members.push_back({p, q, groups[h].first_member});
        groups[h].first_member = static_cast<int>(members.size()) - 1;
    }

    // A singleton also uses this routine. Live donor bounds keep shared pivots feasible.
    bool exchange(const int* p, int np, const int* q, int nq, int first_member, double omega) {
        double a_cost = 0, b_cost = 0, curvature = 0;
        for (int i = 0; i < np; ++i) {
            a_cost += time[p[i]];
            curvature += derivative[p[i]];
        }
        for (int i = 0; i < nq; ++i) {
            b_cost += time[q[i]];
            curvature += derivative[q[i]];
        }
        const double diff = std::abs(b_cost - a_cost);
        if (diff <= threshold) return false;
        const bool reverse = b_cost < a_cost;
        if (reverse) {
            std::swap(p, q);
            std::swap(np, nq);
        }
        auto donor = [&](int j) { return reverse ? members[j].plus : members[j].minus; };
        const double step = curvature > 0 ? omega * diff / curvature : infinity;
        double amount = 0;
        for (int j = first_member; j >= 0 && amount < step; j = members[j].next)
            amount += routes[donor(j)].flow;
        amount = std::min(amount, step);
        if (amount <= 0) return false;

        auto apply = [&](const int* edges, int len, double delta) {
            double cost = 0;
            for (int i = 0; i < len; ++i) {
                int a = edges[i];
                x[a] += delta;
                update(a);
                cost += time[a];
            }
            return cost;
        };
        double plus_cost = apply(p, np, amount);
        double after = apply(q, nq, -amount) - plus_cost;
        if (after < -(omega - 0.9) * diff) {
            double undo = amount * (-after) / (diff - after);
            apply(p, np, -undo);
            apply(q, nq, undo);
            amount -= undo;
        }
        for (int j = first_member; j >= 0 && amount > 0; j = members[j].next) {
            int from = donor(j), to = reverse ? members[j].minus : members[j].plus;
            double f = std::min(amount, routes[from].flow);
            routes[from].flow -= f;
            routes[to].flow += f;
            amount -= f;
        }
        return true;
    }

    void prune(int id) {
        while (routes[id].flow <= 0 && routes[id].next >= 0) routes[id] = routes[routes[id].next];
        for (int j = id; routes[j].next >= 0; ) {
            int k = routes[j].next;
            if (routes[k].flow <= 0) routes[j].next = routes[k].next;
            else j = k;
        }
    }

    void visit(Origin& o, double factor) {
        price<true>(o, factor);
        int id = o.first_route;
        for (const auto& trip : o.demand) {
            const int i = id++;
            prune(i);
            int best = i;
            for (; best >= 0; best = routes[best].next) {
                int k = routes[best].begin;
                while (k < routes[best].end && o.pred[head[arcs[k]]] == arcs[k]) ++k;
                if (k == routes[best].end) break;
            }
            if (best < 0) {
                best = append(o, trip.first, 0, routes[i].next);
                routes[i].next = best;
            }
            if (routes[i].next < 0) continue;
            for (int j = i; j >= 0; j = routes[j].next) {
                if (j == best) continue;
                difference(best, j);
                members.push_back({best, j, -1});
                exchange(positive.data(), positive.size(), negative.data(), negative.size(),
                         static_cast<int>(members.size()) - 1, 1);
                members.pop_back();
            }
            prune(i);
            int pivot = i;
            for (int j = i; j >= 0; j = routes[j].next)
                if (routes[j].flow > routes[pivot].flow) pivot = j;
            for (int j = i; j >= 0; j = routes[j].next) {
                if (j == pivot) continue;
                difference(pivot, j);
                group(pivot, j);
            }
        }
    }

    Result output(int rounds, double scale) const {
        double rg = std::isinf(scale) ? 1.0 : scale / (1 + scale);
        Result out{rg <= opt.tolerance, rounds, rg, vector<double>(m), vector<double>(m), {}};
        for (int a = 0; a < m; ++a) {
            out.flow[original[a]] = x[a];
            out.cost[original[a]] = time[a];
        }
        if (opt.return_paths) {
            for (const auto& o : origins) {
                int id = o.first_route;
                for (const auto& trip : o.demand) {
                    for (int j = id; j >= 0; j = routes[j].next) {
                        const auto& r = routes[j];
                        if (r.flow <= 0) continue;
                        Path path{o.root + 1, trip.first + 1, r.flow, {}};
                        path.links.reserve(r.end - r.begin);
                        for (int k = r.end; k > r.begin; --k) path.links.push_back(original[arcs[k - 1]]);
                        out.paths.push_back(std::move(path));
                    }
                    ++id;
                }
            }
        }
        return out;
    }

public:
    Solver(const Network& net, const Options& settings)
        : opt(settings), n(net.nodes), m(static_cast<int>(net.links.size())),
          first(net.first_through - 1), tail(m), head(m), start(n + 1), original(m),
          base(m), power(m), coefficient(m), x(m), time(m), derivative(m),
          label(n), queue(n + 1), pending(n), marks(m), buckets(m) {
        auto valid = [&](int v) { return v >= 1 && v <= n; };
        for (const auto& e : net.links) {
            if (!valid(e.tail) || !valid(e.head) || e.capacity <= 0 || e.free_time < 0 ||
                e.alpha < 0 || (e.power != 0 && e.power < 1) || !std::isfinite(e.capacity) ||
                !std::isfinite(e.free_time) || !std::isfinite(e.alpha) || !std::isfinite(e.power))
                throw std::invalid_argument("Invalid link or BPR parameters");
            ++start[e.tail];
        }
        std::partial_sum(start.begin(), start.end(), start.begin());
        auto cursor = start;
        for (int i = 0; i < m; ++i) {
            const auto& e = net.links[i];
            int a = cursor[e.tail - 1]++;
            original[a] = i;
            tail[a] = e.tail - 1;
            head[a] = e.head - 1;
            base[a] = e.free_time;
            power[a] = e.power;
            if (e.power == 0) base[a] += e.free_time * e.alpha;
            else coefficient[a] = e.free_time * e.alpha / std::pow(e.capacity, e.power);
            update(a);
        }
        for (auto d : net.demands) {
            if (!valid(d.origin) || !valid(d.destination) || d.volume < 0 || !std::isfinite(d.volume))
                throw std::invalid_argument("Invalid demand");
            if (d.origin == d.destination || d.volume == 0) continue;
            const int end = std::max(d.origin, d.destination);
            if (end > static_cast<int>(origins.size())) origins.resize(end);
            auto& o = origins[d.origin - 1];
            o.root = d.origin - 1;
            o.demand.emplace_back(d.destination - 1, d.volume);
        }
        routes.reserve(2 * net.demands.size());
        arcs.reserve(25 * net.demands.size());
    }

    Result run() {
        load();
        const double target = opt.tolerance / (1 - opt.tolerance);
        for (int rounds = 0; ; ++rounds) {
            const bool last = rounds == opt.max_rounds;
            double scale = gap(last);
            if (last || scale <= target) return output(rounds, scale);
            scale = std::min(scale, std::ldexp(1., 11 - rounds));
            threshold = std::max(1e-14, 0.001 * scale);
            const double factor = 1 - std::min(0.001, 0.05 * scale);
            members.clear();
            groups.clear();
            packed.clear();
            std::fill(buckets.begin(), buckets.end(), -1);
            for (auto& o : origins)
                if (!o.demand.empty()) visit(o, factor);
            for (int k = 0; k < opt.sweeps; ++k) {
                bool moved = false;
                for (const auto& g : groups)
                    moved |= exchange(packed.data() + g.begin, g.middle - g.begin,
                                      packed.data() + g.middle, g.end - g.middle,
                                      g.first_member, opt.relaxation);
                if (!moved) break;
            }
        }
    }
};
} // namespace

Result solve(const Network& net, const Options& opt) {
    if (net.nodes <= 0 || net.nodes == std::numeric_limits<int>::max() ||
        net.first_through < 1 || net.first_through > net.nodes + 1 ||
        net.links.size() >= static_cast<size_t>(std::numeric_limits<int>::max()))
        throw std::invalid_argument("Invalid network size or first through node");
    if (!(opt.tolerance > 0 && opt.tolerance < 1) || opt.max_rounds < 0 ||
        opt.sweeps <= 0 || !(opt.relaxation >= 1 && opt.relaxation < 2))
        throw std::invalid_argument("Invalid solver options");
    return Solver(net, opt).run();
}
} // namespace path_newton
