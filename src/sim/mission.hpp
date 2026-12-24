// The value that describes a mission. The code of a mission makes it, and the
// simulation reads it.
#pragma once

#include <string>
#include <vector>

namespace no_route_home::sim {

// NOLINTNEXTLINE(misc-no-recursion): a folder has folders, so its copy calls itself.
struct Folder {
    std::string name;
    std::vector<Folder> folders;
    std::vector<std::string> files;
};

struct Computer {
    std::string name;
    std::string user;
    // The home folder of the user.
    Folder home;
};

struct Mission {
    // The computer of the player.
    Computer laptop;
};

} // namespace no_route_home::sim
