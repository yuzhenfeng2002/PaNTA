#include "path_newton.hpp"
#include <exception>
#include <iomanip>
#include <iostream>

int main(int argc, char** argv) try {
    if (argc != 3) {
        std::cerr << "Usage: solve network_net.tntp network_trips.tntp\n";
        return 2;
    }
    const auto net = path_newton::read_tntp(argv[1], argv[2]);
    const auto result = path_newton::solve(net);
    std::cerr << std::setprecision(12) << "gap=" << result.relative_gap
              << " rounds=" << result.rounds << " paths=" << result.paths.size() << '\n';
    std::cout << std::setprecision(17);
    for (size_t a = 0; a < net.links.size(); ++a)
        std::cout << net.links[a].tail << ' ' << net.links[a].head << ' ' << result.flow[a] << '\n';
    return result.converged ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 2;
}
