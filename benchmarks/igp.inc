    // Benchmark-only OD update for Xie, Nie and Liu's Algorithm 2 with GP.
    // The harness inserts this inside Solver, retaining its shared path machinery.
    struct Work { int id; double spread; };
    vector<Work> work;
    vector<std::pair<int, double>> costs;
    vector<int> touched;

    double step(double saving, double h, double available) const {
        if (saving <= 0) return 0;
        return h > 0 ? std::min(available, GP_ALPHA * saving / h) : available;
    }

    // All donors in one OD see the same costs and derivatives. Process ODs in order.
    // Return the pre-shift cost spread, also used to screen subsequent sweeps.
    double project(int i, double cutoff) {
        const int j = routes[i].next;
        if (j < 0) return 0;
        if (routes[j].next < 0) {
            difference(i, j);
            double ci = 0, cj = 0, h = 0;
            for (int a : positive) { ci += time[a]; h += derivative[a]; }
            for (int a : negative) { cj += time[a]; h += derivative[a]; }
            const double spread = std::abs(ci - cj);
            if (spread > cutoff) {
                const double d = cj > ci ? step(spread, h, routes[j].flow)
                                         : -step(spread, h, routes[i].flow);
                routes[i].flow += d;
                routes[j].flow -= d;
                for (int a : positive) { x[a] += d; update(a); }
                for (int a : negative) { x[a] -= d; update(a); }
            }
            return spread;
        }
        costs.clear();
        double lo = infinity, hi = 0;
        int best = i;
        for (int r = i; r >= 0; r = routes[r].next) {
            double c = 0;
            for (int k = routes[r].begin; k < routes[r].end; ++k) c += time[arcs[k]];
            if (c < lo) { best = r; lo = c; }
            hi = std::max(hi, c);
            costs.emplace_back(r, c);
        }
        if (hi - lo <= cutoff) return hi - lo;
        touched.clear();
        for (auto [r, cost] : costs) {
            if (cost <= lo || routes[r].flow == 0) continue;
            difference(best, r);
            double h = 0;
            for (int a : positive) h += derivative[a];
            for (int a : negative) h += derivative[a];
            const double d = step(cost - lo, h, routes[r].flow);
            routes[r].flow -= d;
            routes[best].flow += d;
            for (int a : positive) { x[a] += d; touched.push_back(a); }
            for (int a : negative) { x[a] -= d; touched.push_back(a); }
        }
        for (int a : touched) update(a);
        return hi - lo;
    }

    void sweeps(double cutoff) {
        for (int k = 1; k <= (PAPER ? 1000 : opt.sweeps); ++k) {
            const bool refresh = k % (PAPER ? 100 : 5) == 0;
            bool active = false;
            for (auto& w : work) {
                if (!refresh && w.spread <= cutoff) continue;
                w.spread = project(w.id, refresh ? cutoff : 0);
                active |= !refresh || w.spread > cutoff;
                prune(w.id);
                if (routes[w.id].next < 0) w.spread = 0;
            }
            if (!active) break;
        }
    }
