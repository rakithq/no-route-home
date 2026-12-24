// A window with the first mission in it.
#pragma once

#include "app/frame.hpp"
#include "app/sdl_handles.hpp"
#include "screen/screen.hpp"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include <expected>
#include <memory>
#include <string>

namespace no_route_home::app {

// Each part needs the ones above it until its end.
struct GameWindow {
    Window window;
    ClaimedWindow claimed;
    Renderer renderer;
    std::unique_ptr<screen::Screen> screen;
};

// Opens a window of this size that takes text from the keyboard. `flags` are of
// SDL, for example SDL_WINDOW_RESIZABLE. The error is a message for the player.
[[nodiscard]] std::expected<GameWindow, std::string>
open_game(SDL_GPUDevice* gpu, const Assets& assets, int width, int height, SDL_WindowFlags flags);

} // namespace no_route_home::app
