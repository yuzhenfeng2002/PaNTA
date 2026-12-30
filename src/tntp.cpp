#include "path_newton.hpp"

#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace path_newton {
namespace {
std::ifstream open_input(const std::string& name) {
    std::ifstream file(name);
    if (!file) throw std::runtime_error("Cannot open " + name);
    return file;
}

int number_after(const std::string& line, char delimiter) {
    return std::stoi(line.substr(line.find(delimiter) + 1));
}
} // namespace

Network read_tntp(const std::string& network_file, const std::string& trips_file) {
    auto net = open_input(network_file);
    Network graph{};
    int zones = 0, count = -1;
    std::string line;
    while (std::getline(net, line)) {
        std::istringstream row(line);
        row >> std::ws;
        if (row.eof() || row.peek() == '~') continue;
        if (row.peek() == '<') {
            auto tag = line.substr(line.find('<'), line.find('>') - line.find('<') + 1);
            if (tag == "<NUMBER OF NODES>") graph.nodes = number_after(line, '>');
            if (tag == "<NUMBER OF ZONES>") zones = number_after(line, '>');
            if (tag == "<NUMBER OF LINKS>") count = number_after(line, '>');
            if (tag == "<FIRST THRU NODE>") graph.first_through = number_after(line, '>');
            continue;
        }
        Link l{};
        double distance;
        if (!(row >> l.tail >> l.head >> l.capacity >> distance >> l.free_time >> l.alpha >> l.power))
            throw std::invalid_argument("Malformed TNTP link in " + network_file);
        graph.links.push_back(l);
    }
    if (zones <= 0 || zones > graph.nodes || count != static_cast<int>(graph.links.size()))
        throw std::invalid_argument("Inconsistent TNTP network header");

    auto trips = open_input(trips_file);
    int origin = 0;
    while (std::getline(trips, line)) {
        std::istringstream row(line);
        row >> std::ws;
        if (row.eof() || row.peek() == '~') continue;
        if (row.peek() == '<') {
            if (line.find("<NUMBER OF ZONES>") != std::string::npos && number_after(line, '>') != zones)
                throw std::invalid_argument("Network and trips zone counts differ");
            continue;
        }
        if (row.peek() == 'O' || row.peek() == 'o') {
            std::string word;
            if (!(row >> word >> origin) || origin < 1 || origin > zones)
                throw std::invalid_argument("Invalid TNTP origin");
        }
        while (row >> std::ws && !row.eof() && row.peek() != '~') {
            int dest;
            char colon, end;
            double volume;
            if (!(row >> dest >> colon >> volume >> end) || colon != ':' || end != ';' ||
                !origin || dest < 1 || dest > zones || volume < 0 || !std::isfinite(volume))
                throw std::invalid_argument("Invalid TNTP trip entry");
            if (origin != dest && volume > 0) graph.demands.push_back({origin, dest, volume});
        }
    }
    return graph;
}
} // namespace path_newton
