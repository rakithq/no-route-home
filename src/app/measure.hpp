// Runs the fixed actions of --measure in a window.
#pragma once

#include "app/frame.hpp"
#include "app/measurement.hpp"

#include <SDL3/SDL_gpu.h>

#include <string>

namespace no_route_home::app {

// Measures the start, the memory and the time of each frame, and writes them to
// `file`. `start` is when the program started.
[[nodiscard]] Result measure(SDL_GPUDevice* gpu, const Assets& assets, const std::string& file,
                             Clock::time_point start);

} // namespace no_route_home::app
