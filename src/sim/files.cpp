#include "sim/files.hpp"

#include "sim/mission.hpp"

#include <algorithm>
#include <expected>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::sim {

namespace {

std::string absolute(const User& user, std::string_view from, std::string_view path) {
    if (path.starts_with('/')) {
        return std::string(path);
    }
    if (path == "~" || path.starts_with("~/")) {
        return user.home + std::string(path.substr(1));
    }
    return std::string(from) + "/" + std::string(path);
}

// The path of the last folder, when each folder is in the one before it.
std::string path_of(const std::vector<const Folder*>& folders) {
    std::string path;
    for (const Folder* const folder : folders | std::views::drop(1)) {
        path += "/" + folder->name;
    }
    return path.empty() ? "/" : path;
}

bool has_right(const std::vector<std::string>& rights, std::string_view folder) {
    return std::ranges::any_of(rights, [folder](const std::string& right) {
        return right == "/" || folder == right || folder.starts_with(right + "/");
    });
}

// A user can go through a folder on the way to a folder that they can read.
bool can_pass(const User& user, const std::string& folder) {
    const std::string start = folder + "/";
    return has_right(user.can_read, folder) ||
           std::ranges::any_of(user.can_read, [&start](const std::string& right) {
               return right.starts_with(start);
           });
}

} // namespace

std::expected<Place, PathError> find_place(const Folder& root, const User& user,
                                           std::string_view from, std::string_view path) {
    if (path.empty()) {
        return std::unexpected(PathError::missing);
    }
    std::vector<const Folder*> folders{&root};
    const File* file = nullptr;
    const auto can_read = [&] { return has_right(user.can_read, path_of(folders)); };
    const auto fail = [&](PathError error) {
        return std::unexpected(can_read() ? error : PathError::no_right_to_read);
    };
    for (const auto part : std::views::split(absolute(user, from, path), '/')) {
        const std::string_view name(part.begin(), part.end());
        if (file != nullptr) {
            // Only a slash after the name asks for a folder with this name.
            return fail(name.empty() ? PathError::not_a_folder : PathError::missing);
        }
        if (name.empty() || name == ".") {
            continue;
        }
        if (name == "..") {
            // As in Linux, the folder above the root folder is the root folder.
            if (folders.size() > 1) {
                folders.pop_back();
            }
            continue;
        }
        const Folder& folder = *folders.back();
        if (const auto inner = std::ranges::find(folder.folders, name, &Folder::name);
            inner != folder.folders.end()) {
            folders.push_back(&*inner);
            // Without this check, a path with .. after the name shows that it exists.
            if (!can_pass(user, path_of(folders))) {
                return std::unexpected(PathError::no_right_to_read);
            }
        } else if (const auto found = std::ranges::find(folder.files, name, &File::name);
                   found != folder.files.end()) {
            file = &*found;
        } else {
            return fail(PathError::missing);
        }
    }
    if (!can_read()) {
        return std::unexpected(PathError::no_right_to_read);
    }
    return Place{.folder = folders.back(), .folder_path = path_of(folders), .file = file};
}

std::vector<std::string> names_in(const Folder& folder) {
    std::vector<std::string> names;
    names.reserve(folder.files.size() + folder.folders.size());
    for (const File& file : folder.files) {
        names.push_back(file.name);
    }
    for (const Folder& inner : folder.folders) {
        names.push_back(inner.name + "/");
    }
    std::ranges::sort(names);
    return names;
}

Folder& make_folder(Folder& root, std::string_view path) {
    Folder* folder = &root;
    for (const auto part : std::views::split(path, '/')) {
        const std::string_view name(part.begin(), part.end());
        if (name.empty()) {
            continue;
        }
        auto inner = std::ranges::find(folder->folders, name, &Folder::name);
        if (inner == folder->folders.end()) {
            inner = folder->folders.insert(inner,
                                           {.name = std::string(name), .folders = {}, .files = {}});
        }
        folder = &*inner;
    }
    return *folder;
}

bool can_write(const User& user, std::string_view folder) {
    return has_right(user.can_write, folder);
}

} // namespace no_route_home::sim
