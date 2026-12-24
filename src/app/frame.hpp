// What the window, the screenshot and the measurement have in common.
#pragma once

#include "app/sdl_handles.hpp"
#include "rakit_ui_sdl3_gpu.h"
#include "screen/screen.hpp"
#include "sim/texts.hpp"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>

#include <expected>
#include <memory>
#include <string>
#include <string_view>

namespace no_route_home::app {

// The error is a message for the player.
using Result = std::expected<void, std::string>;

// The files and the words that the program found at its start.
struct Assets {
    // With a slash at the end.
    std::string folder;
    sim::Texts texts;
};

// The error with this key. Its place {cause} gets the last error of SDL.
[[nodiscard]] std::unexpected<std::string> sdl_error(const sim::Texts& texts, sim::Key key);

// Starts the first mission, with its textures on the graphics card.
[[nodiscard]] std::expected<std::unique_ptr<screen::Screen>, std::string>
create_screen(rkui_sdl3_gpu_renderer* renderer, const Assets& assets);

// Writes a line for a person who looks for the cause of a problem.
void write_problem(std::string_view problem);

// Records the drawing of the last update into the command buffer. `width` and
// `height` are the size of `target` in pixels. When it gives false, SDL_GetError
// has the cause.
[[nodiscard]] bool draw(const screen::Screen& screen, rkui_sdl3_gpu_renderer* renderer,
                        SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, Uint32 width,
                        Uint32 height);

struct PixelSize {
    Uint32 width;
    Uint32 height;
};

// A picture that draw() can use as its target. It is null after an error.
[[nodiscard]] GpuTexture make_picture(SDL_GPUDevice* gpu, SDL_GPUTextureFormat format,
                                      PixelSize size);

// Sends the commands, and waits until the graphics card did them. When it gives
// false, SDL_GetError has the cause.
[[nodiscard]] bool finish(SDL_GPUDevice* gpu, SDL_GPUCommandBuffer* commands);

} // namespace no_route_home::app
