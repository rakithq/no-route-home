// The game in a window.
#pragma once

#include "app/frame.hpp"

#include <SDL3/SDL_gpu.h>

namespace no_route_home::app {

// Runs the game until the player closes the window.
[[nodiscard]] Result run_window(SDL_GPUDevice* gpu, const Assets& assets);

} // namespace no_route_home::app
