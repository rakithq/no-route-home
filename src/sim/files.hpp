// The files of a computer: paths and rights.
#pragma once

#include "sim/mission.hpp"

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::sim {

// Each copy goes to this folder in the home folder of the player.
constexpr std::string_view loot_folder = "loot";

// What a path leads to.
struct Place {
    // The folder itself, or the folder that has the file.
    const Folder* folder;
    // The absolute path of the folder.
    std::string folder_path;
    // Null when the path leads to a folder.
    const File* file;
};

enum class PathError : std::uint8_t { missing, not_a_folder, no_right_to_read };

// Follows a path that a user typed. A path that is not absolute starts in the
// folder `from`, and ~ is the home folder. The user needs the right to read the
// folder. Without it, the error does not tell what is in there.
[[nodiscard]] std::expected<Place, PathError>
find_place(const Folder& root, const User& user, std::string_view from, std::string_view path);

// The names of the files and folders, in the order of the alphabet. The name of a folder
// ends with a slash.
[[nodiscard]] std::vector<std::string> names_in(const Folder& folder);

// Gives the folder with this absolute path. Makes each folder of the path that is
// not there.
[[nodiscard]] Folder& make_folder(Folder& root, std::string_view path);

// The folder is an absolute path.
[[nodiscard]] bool can_write(const User& user, std::string_view folder);

} // namespace no_route_home::sim
