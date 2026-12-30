// Time only the public solve() call. The independent link-flow audit runs separately.
#include "path_newton.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: ablate TNTP_PREFIX grouped|single|unit OUTPUT.flow\n";
        return 2;
    }
    std::string prefix = argv[1], mode = argv[2];
    const auto net = path_newton::read_tntp(prefix + "_net.tntp", prefix + "_trips.tntp");
    path_newton::Options opt;
    opt.return_paths = false;
    if (mode == "single") opt.group = false;
    else if (mode == "unit") opt.relaxation = 1.0;
    else if (mode != "grouped") return 2;
    const auto t0 = std::chrono::steady_clock::now();
    const auto sol = path_newton::solve(net, opt);
    const auto t1 = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    std::cout << std::setprecision(16) << ms << ' ' << sol.rounds << ' ' << sol.relative_gap << '\n';
    std::ofstream out(argv[3]);
    out << std::setprecision(17);
    for (size_t a = 0; a < net.links.size(); ++a)
        out << net.links[a].tail << ' ' << net.links[a].head << ' ' << sol.flow[a] << '\n';
    out.close();
    return sol.converged && out ? 0 : 1;
}
