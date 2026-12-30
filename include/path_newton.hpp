#pragma once

#include <string>
#include <vector>

namespace path_newton {

// Node numbers start at 1. Parallel links retain separate identities.
struct Link {
    int tail, head;
    double capacity, free_time;
    double alpha = 0.15, power = 4;
};

struct Demand {
    int origin, destination;
    double volume;
};

struct Network {
    int nodes;
    std::vector<Link> links;
    std::vector<Demand> demands;
    int first_through = 1;
};

struct Options {
    double tolerance = 1e-8;
    int max_rounds = 500;
    int sweeps = 48;
    double relaxation = 1.32;
    bool group = true;
    bool return_paths = true;
};

struct Path {
    int origin, destination;
    double flow;
    std::vector<int> links;  // Zero-based indices into Network::links, in travel order.
};

struct Result {
    bool converged;
    int rounds;
    double relative_gap;     // (total travel time - shortest-path total) / total
    std::vector<double> flow, cost;  // Same order as the input links.
    std::vector<Path> paths;         // Positive flows only.
};

// Reads standard TNTP network and trips files. Ignores tolls, distance and intrazonal trips.
Network read_tntp(const std::string& network_file, const std::string& trips_file);

// Throws on invalid inputs or unreachable demand. At the round limit the result
// still contains a feasible assignment and a full gap evaluation.
Result solve(const Network& network, const Options& options = {});

} // namespace path_newton
