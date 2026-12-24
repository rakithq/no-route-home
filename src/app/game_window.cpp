#include "app/game_window.hpp"

#include "app/frame.hpp"
#include "app/sdl_handles.hpp"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"
#include "sim/texts.hpp"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

#include <expected>
#include <string>
#include <utility>

namespace no_route_home::app {

std::expected<GameWindow, std::string> open_game(SDL_GPUDevice* gpu, const Assets& assets,
                                                 int width, int height, SDL_WindowFlags flags) {
    GameWindow game;
    game.window.reset(SDL_CreateWindow("No Route Home", width, height, flags));
    SDL_Window* const window = game.window.get();
    if (window == nullptr || !SDL_ClaimWindowForGPUDevice(gpu, window)) {
        return sdl_error(assets.texts, sim::Key{"error.window"});
    }
    game.claimed = ClaimedWindow(window, ReleaseWindow{gpu});
    rkui_sdl3_gpu_renderer* renderer = nullptr;
    if (rkui_sdl3_gpu_renderer_create(gpu, SDL_GetGPUSwapchainTextureFormat(gpu, window),
                                      &renderer) != RKUI_OK) {
        return sdl_error(assets.texts, sim::Key{"error.graphics"});
    }
    game.renderer.reset(renderer);
    auto screen = create_screen(renderer, assets);
    if (!screen) {
        return std::unexpected(screen.error());
    }
    game.screen = std::move(*screen);
    if (!SDL_StartTextInput(window)) {
        return sdl_error(assets.texts, sim::Key{"error.window"});
    }
    return game;
}

} // namespace no_route_home::app
