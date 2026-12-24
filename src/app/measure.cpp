#include "app/measure.hpp"

#include "app/frame.hpp"
#include "app/game_window.hpp"
#include "app/measurement.hpp"
#include "app/sdl_handles.hpp"
#include "screen/screen.hpp"
#include "sim/texts.hpp"
#include "sim/version.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

#include <array>
#include <chrono>
#include <expected>
#include <fstream>
#include <functional>
#include <optional>
#include <string>

namespace no_route_home::app {

namespace {

// The size of the speed targets. The window can have another size.
constexpr Uint32 picture_width = 1920;
constexpr Uint32 picture_height = 1080;
constexpr int window_width = 1280;
constexpr int window_height = 720;

// Linux has the largest memory of this program in a file. Other systems have no
// such file.
std::optional<double> most_memory() {
    std::ifstream status("/proc/self/status");
    std::string word;
    while (status >> word) {
        double kibibytes = 0;
        if (word == "VmHWM:" && status >> kibibytes) {
            constexpr double megabytes_of_kibibyte = 1024.0 / 1e6;
            return kibibytes * megabytes_of_kibibyte;
        }
    }
    return std::nullopt;
}

// Reads all events. The keys of the player do not change the measurement. Gives
// false when the player closes the window.
bool read_events() {
    bool open = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        open = open && event.type != SDL_EVENT_QUIT;
    }
    return open;
}

GpuTexture make_picture(SDL_GPUDevice* gpu, SDL_GPUTextureFormat format) {
    SDL_GPUTextureCreateInfo picture{};
    picture.type = SDL_GPU_TEXTURETYPE_2D;
    picture.format = format;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the macros are from SDL3.
    picture.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    picture.width = picture_width;
    picture.height = picture_height;
    picture.layer_count_or_depth = 1;
    picture.num_levels = 1;
    return {SDL_CreateGPUTexture(gpu, &picture), ReleaseTexture{gpu}};
}

// Draws each frame in a picture of its own, and copies the picture to the window
// later. A frame that draws in the window waits on the graphics card until the
// display lets go of an old picture, and its time is then the time of the
// display.
class Stopwatch {
  public:
    Stopwatch(SDL_GPUDevice* gpu, const GameWindow& game, const sim::Texts& texts)
        : gpu_(gpu), game_(&game), texts_(&texts),
          picture_(make_picture(gpu, SDL_GetGPUSwapchainTextureFormat(gpu, game.window.get()))) {}

    [[nodiscard]] bool valid() const noexcept { return picture_ != nullptr; }

    // The time from the start of `act` until the picture is ready.
    [[nodiscard]] std::expected<Milliseconds, std::string>
    time_frame(const std::function<void()>& act) {
        const Clock::time_point start = Clock::now();
        act();
        const std::chrono::duration<float> delta_time = start - last_;
        last_ = start;
        constexpr screen::Size size{
            .width = static_cast<float>(picture_width),
            .height = static_cast<float>(picture_height),
        };
        if (Result updated = game_->screen->update(size, delta_time.count()); !updated) {
            return std::unexpected(updated.error());
        }
        SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu_);
        if (commands == nullptr) {
            return draw_error();
        }
        const bool drawn = draw(*game_->screen, game_->renderer.get(), commands, picture_.get(),
                                picture_width, picture_height);
        if (!finish(commands) || !drawn) {
            return draw_error();
        }
        return Clock::now() - start;
    }

    // Shows the last picture. Waits until the graphics card is ready with it, so
    // that the next frame starts with nothing before it.
    [[nodiscard]] Result show() {
        SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu_);
        if (commands == nullptr) {
            return draw_error();
        }
        SDL_GPUBlitInfo copy{};
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, game_->window.get(),
                                                   &copy.destination.texture, &copy.destination.w,
                                                   &copy.destination.h)) {
            auto error = draw_error();
            SDL_CancelGPUCommandBuffer(commands);
            return error;
        }
        // A hidden window has no texture.
        if (copy.destination.texture != nullptr) {
            copy.source.texture = picture_.get();
            copy.source.w = picture_width;
            copy.source.h = picture_height;
            copy.load_op = SDL_GPU_LOADOP_DONT_CARE;
            copy.filter = SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(commands, &copy);
        }
        return finish(commands) ? Result{} : draw_error();
    }

  private:
    [[nodiscard]] std::unexpected<std::string> draw_error() const {
        return sdl_error(*texts_, sim::Key{"error.draw"});
    }

    // Sends the commands, and waits until the graphics card did them.
    [[nodiscard]] bool finish(SDL_GPUCommandBuffer* commands) const {
        const GpuFence done(SDL_SubmitGPUCommandBufferAndAcquireFence(commands),
                            ReleaseFence{gpu_});
        const std::array<SDL_GPUFence*, 1> fences{done.get()};
        return done != nullptr && SDL_WaitForGPUFences(gpu_, true, fences.data(), 1);
    }

    SDL_GPUDevice* gpu_;
    const GameWindow* game_;
    const sim::Texts* texts_;
    GpuTexture picture_;
    Clock::time_point last_ = Clock::now();
};

} // namespace

Result measure(SDL_GPUDevice* gpu, const Assets& assets, const std::string& file,
               Clock::time_point start) {
    const std::expected<GameWindow, std::string> game =
        open_game(gpu, assets, window_width, window_height, SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!game) {
        return std::unexpected(game.error());
    }
    Stopwatch stopwatch(gpu, *game, assets.texts);
    if (!stopwatch.valid()) {
        return sdl_error(assets.texts, sim::Key{"error.graphics"});
    }
    if (const auto first = stopwatch.time_frame([] {}); !first) {
        return std::unexpected(first.error());
    }
    if (Result shown = stopwatch.show(); !shown) {
        return shown;
    }
    Measurement measurement{
        .version = std::string(sim::version()),
        .graphics_card = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(gpu),
                                               SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown"),
        .width = picture_width,
        .height = picture_height,
        .start = Clock::now() - start,
        .memory_megabytes = std::nullopt,
        .frames = {},
    };
    for (const Action& action : measured_actions()) {
        for (int frame = 0; frame < frames_of_action; ++frame) {
            const std::expected<Milliseconds, std::string> time =
                stopwatch.time_frame([&action, &game, frame] { action.run(*game->screen, frame); });
            if (!time) {
                return std::unexpected(time.error());
            }
            measurement.frames.push_back({.action = action.name, .time = *time});
            if (Result shown = stopwatch.show(); !shown) {
                return shown;
            }
            if (!read_events()) {
                // Only scripts and developers see this line.
                return std::unexpected("Somebody closed the window, so there is no measurement.");
            }
        }
    }
    measurement.memory_megabytes = most_memory();
    const std::string text = to_text(measurement);
    if (!SDL_SaveFile(file.c_str(), text.data(), text.size())) {
        return sdl_error(assets.texts, sim::Key{"error.save"});
    }
    return {};
}

} // namespace no_route_home::app
