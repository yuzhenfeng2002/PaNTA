    // Solve the separable OD quadratic with an active set of sorted intercepts.
    struct Fit { int path; double intercept, slope; };
    struct Job { int path; double volume, spread; };
    vector<Fit> fit;
    vector<Job> jobs;

    double distribute(int i, double q) {
        fit.clear();
        double hi = -infinity, lo = infinity;
        for (int j = i; j >= 0; j = routes[j].next) {
            const auto p = routes[j];
            double t = 0, h = 0;
            for (int k = p.begin; k < p.end; ++k) {
                int a = arcs[k];
                t += time[a];
                h += std::max(derivative[a], 1e-15);
            }
            hi = std::max(hi, t);
            lo = std::min(lo, t);
            fit.push_back({j, t - h * p.flow, h});
        }
        if (hi - lo <= threshold) return hi - lo;
        if (fit.size() == 2) {
            const auto a = fit[0], b = fit[1];
            double f = std::clamp((b.intercept - a.intercept + q * b.slope) /
                                  (a.slope + b.slope), 0., q);
            double change = f - routes[a.path].flow;
            if (change != 0) {
                difference(a.path, b.path);
                for (int e : positive) { x[e] += change; update(e); }
                for (int e : negative) { x[e] -= change; update(e); }
                routes[a.path].flow = f;
                routes[b.path].flow = q - f;
            }
            return hi - lo;
        }
        std::sort(fit.begin(), fit.end(), [](const Fit& a, const Fit& b) {
            return a.intercept < b.intercept;
        });
        double base = fit[0].intercept, s = q, den = 0, y = 0;
        for (auto a : fit) {
            double c = a.intercept - base;
            if (den > 0 && c >= y) break;
            den += 1. / a.slope;
            s += c / a.slope;
            y = s / den;
        }
        double left = q;
        for (int k = int(fit.size()) - 1; k >= 0; --k) {
            auto a = fit[k];
            auto& p = routes[a.path];
            double f = k ? std::clamp((y - (a.intercept - base)) / a.slope, 0., left) : left;
            double change = f - p.flow;
            left -= f;
            p.flow = f;
            if (change != 0) for (int j = p.begin; j < p.end; ++j) {
                int e = arcs[j];
                x[e] += change;
                update(e);
            }
        }
        return hi - lo;
    }

    void restricted() {
        vector<int> todo;
        for (int k = 0; k < opt.sweeps; ++k) {
            if (k % 5 == 0) {
                todo.resize(jobs.size());
                std::iota(todo.begin(), todo.end(), 0);
            }
            int n = 0;
            for (int j : todo) {
                auto& w = jobs[j];
                if (routes[w.path].next < 0) continue;
                w.spread = distribute(w.path, w.volume);
                prune(w.path);
                if (w.spread > threshold && routes[w.path].next >= 0) todo[n++] = j;
            }
            todo.resize(n);
            if (!n) break;
        }
    }
