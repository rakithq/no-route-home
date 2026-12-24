// The value that describes a mission. The code of a mission makes it, and the
// simulation reads it.
#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace no_route_home::sim {

// The size of a file that has no text to show.
struct Kilobytes {
    std::uint32_t count;
};

struct File {
    std::string name;
    // The text has a \n between its lines.
    std::variant<std::string, Kilobytes> content;
};

// NOLINTNEXTLINE(misc-no-recursion): a folder has folders, so its copy calls itself.
struct Folder {
    std::string name;
    std::vector<Folder> folders;
    std::vector<File> files;
};

// All paths are absolute, with no slash at the end, for example "/home/ann". The
// path of the root folder is "/".
struct User {
    std::string name;
    std::string home;
    // A right for a folder is also a right for all that is in it.
    std::vector<std::string> can_read;
    std::vector<std::string> can_write;
};

struct Computer {
    std::string name;
    std::string address;
    // The root folder has no name.
    Folder root;
    std::vector<User> users;
};

struct Mission {
    // The computer of the player. The player is its first user, so it has one or
    // more.
    Computer laptop;
};

} // namespace no_route_home::sim
