// The value that describes a mission. The code of a mission makes it, and the
// simulation reads it.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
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
    // A user without a password cannot log in.
    std::optional<std::string> password = std::nullopt;
};

// Who gets in through a service.
enum class Access : std::uint8_t {
    // Everybody, as the user `guest`.
    open,
    // A user with a password.
    login,
    // A user with a password, and also `guest` without one.
    weak,
};

// A program that waits on a port. The name and the version are invented.
struct Service {
    std::uint16_t port;
    std::string name;
    std::string version;
    Access access;
};

// The start numbers of the trace of a computer.
struct TraceNumbers {
    // The time from the first connection to the start of the trace, when the player makes
    // no noise.
    std::chrono::seconds start_delay;
    // The time that the trace then needs to find the player, when no noise makes it
    // faster. Not 0.
    std::chrono::seconds length;
};

// Where two streets of the city meet. The numbers are the ones in scripts/draw-city.py,
// which draws the city.
struct Crossing {
    int column;
    int row;
};

struct Computer {
    std::string name;
    std::string address;
    // The root folder has no name.
    Folder root;
    std::vector<User> users;
    // With a service that is open or weak, the computer needs the user `guest`. The
    // laptop has no services.
    std::vector<Service> services;
    // The absolute path of the folder that gets a log for each new connection.
    std::string log_folder = "/log";
    // A computer without services has no trace, because nobody can connect to it.
    TraceNumbers trace{};
    // Its place in the city.
    Crossing crossing{};
};

// The units of work of the slow commands. Not 0.
struct Work {
    std::uint32_t scan;
    std::uint32_t connect;
};

struct Mission {
    // The computer of the player. The player is its first user, so it has one or
    // more.
    Computer laptop;
    // The computers that the laptop can connect to.
    std::vector<Computer> others;
    // The game clock at the start.
    std::chrono::local_seconds start;
    Work work;
};

} // namespace no_route_home::sim
