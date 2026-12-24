// A picture of the game with no window.
#pragma once

#include "app/frame.hpp"

#include <SDL3/SDL_gpu.h>

#include <string>

namespace no_route_home::app {

// Draws the first frame and saves it to a PNG file.
[[nodiscard]] Result save_screenshot(SDL_GPUDevice* gpu, const Assets& assets,
                                     const std::string& file);

} // namespace no_route_home::app
