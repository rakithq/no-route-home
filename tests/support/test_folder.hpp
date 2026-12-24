// A folder for the files of one test.
#pragma once

#include "rakit_test.hpp"

#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace no_route_home::test {

// Each one is a new folder, so that two runs of a test at the same time do not change
// the files of each other. It is in the build directory and goes away with this object.
class TestFolder {
  public:
    TestFolder() {
        std::filesystem::create_directories(NO_ROUTE_HOME_TEST_FILES);
        std::random_device random;
        do {
            path_ = NO_ROUTE_HOME_TEST_FILES "/" + std::to_string(random());
        } while (!std::filesystem::create_directory(path_));
    }
    ~TestFolder() {
        // Another program can still read a file, for example a virus scanner. Then the
        // folder stays, and this is not an error of the game.
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }
    TestFolder(const TestFolder&) = delete;
    TestFolder& operator=(const TestFolder&) = delete;
    TestFolder(TestFolder&&) = delete;
    TestFolder& operator=(TestFolder&&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }

  private:
    std::filesystem::path path_;
};

// A copy of the assets without this file.
class AssetsWithout {
  public:
    explicit AssetsWithout(const std::filesystem::path& file) {
        std::filesystem::copy(NO_ROUTE_HOME_ASSETS, folder_.path(),
                              std::filesystem::copy_options::recursive);
        CHECK(std::filesystem::remove(folder_.path() / file));
    }

    // With a slash at the end.
    [[nodiscard]] std::string path() const { return folder_.path().generic_string() + "/"; }

  private:
    TestFolder folder_;
};

} // namespace no_route_home::test
