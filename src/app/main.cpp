#include "app/frame.hpp"
#include "app/measure.hpp"
#include "app/measurement.hpp"
#include "app/options.hpp"
#include "app/screenshot.hpp"
#include "app/sdl_handles.hpp"
#include "app/window.hpp"
#include "sim/texts.hpp"
#include "sim/version.hpp"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_main.h> // IWYU pragma: keep, it gives Windows its entry point.
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>

#include <cstddef>
#include <cstdio>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace no_route_home;

bool write_version() {
    std::string line = "No Route Home ";
    line += sim::version();
    return std::puts(line.c_str()) >= 0;
}

// The assets are next to the program, not in the current folder.
std::expected<app::Assets, std::string> find_assets() {
    const char* const base = SDL_GetBasePath();
    const std::string folder = std::string(base == nullptr ? "" : base) + "assets/";
    const std::string file = folder + "text/en.txt";
    std::size_t size = 0;
    void* const data = SDL_LoadFile(file.c_str(), &size);
    if (data == nullptr) {
        // This message cannot come from the text file.
        return std::unexpected("The game cannot read its text file: " + file);
    }
    app::Assets assets{
        .folder = folder,
        .texts =
            sim::Texts(std::string_view(static_cast<const char*>(data), size), app::write_problem),
    };
    SDL_free(data);
    return assets;
}

app::Result run(const app::Options& options, app::Clock::time_point start) {
    const std::expected<app::Assets, std::string> assets = find_assets();
    if (!assets) {
        return std::unexpected(assets.error());
    }
    // The graphics card needs the video part of SDL, also with no window.
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return app::sdl_error(assets->texts, sim::Key{"error.window"});
    }
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the macro is from SDL3.
    const app::GpuDevice gpu(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr));
    if (gpu == nullptr) {
        return app::sdl_error(assets->texts, sim::Key{"error.graphics"});
    }
    if (!options.screenshot.empty()) {
        return app::save_screenshot(gpu.get(), *assets, options.screenshot);
    }
    if (!options.measure.empty()) {
        return app::measure(gpu.get(), *assets, options.measure, start);
    }
    return app::run_window(gpu.get(), *assets);
}

} // namespace

int main(int argc, char* argv[]) {
    const app::Clock::time_point start = app::Clock::now();
    const std::span<const char* const> arguments(argv, static_cast<std::size_t>(argc));
    const std::optional<app::Options> options =
        app::read_options(arguments.empty() ? arguments : arguments.subspan(1));
    if (!options) {
        // This line is for scripts and developers, as the options are.
        app::write_problem("usage: no-route-home "
                           "[--version | --screenshot FILE.png | --measure FILE.csv]");
        return 2;
    }
    if (options->version) {
        return write_version() ? 0 : 1;
    }
    const app::Result result = run(*options, start);
    if (!result) {
        app::write_problem(result.error());
        // The other two are for scripts, and a script cannot close a message box.
        if (options->screenshot.empty() && options->measure.empty()) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "No Route Home", result.error().c_str(),
                                     nullptr);
        }
    }
    SDL_Quit();
    return result ? 0 : 1;
}
