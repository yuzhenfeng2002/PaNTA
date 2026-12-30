    // Philadelphia only. Reclaim discarded paths between rounds without changing
    // OD order, path order, link order, the predecessor trees or any flow.
    void compact() {
        if (arcs.size() < 150000000) return;
        size_t count = 0;
        for (const auto& o : origins) count += o.demand.size();
        vector<Route> live(count);
        live.reserve(count * 2);
        vector<int> links;
        links.reserve(count * 50);
        for (const auto& o : origins) {
            for (int i = o.first_route; i < o.first_route + static_cast<int>(o.demand.size()); ++i) {
                int dest = i;
                for (int j = i; j >= 0; j = routes[j].next) {
                    const auto& r = routes[j];
                    int start = static_cast<int>(links.size());
                    links.insert(links.end(), arcs.begin() + r.begin, arcs.begin() + r.end);
                    const int next = r.next < 0 ? -1 : static_cast<int>(live.size());
                    live[dest] = {r.flow, start, static_cast<int>(links.size()), next};
                    if (next >= 0) live.emplace_back();
                    dest = next;
                }
            }
        }
        routes.swap(live);
        arcs.swap(links);
    }
