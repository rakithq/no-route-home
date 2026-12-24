#include "sim/version.hpp"

#include <cstdio>
#include <string>

// The program has no window yet. It writes its name and its version.
int main() {
    std::string line = "No Route Home ";
    line += no_route_home::sim::version();
    return std::puts(line.c_str()) < 0 ? 1 : 0;
}
