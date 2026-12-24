// Owners of the SDL and library objects of the program.
#pragma once

#include "rakit_ui_sdl3_gpu.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <memory>

namespace no_route_home::app {

struct Close {
    void operator()(SDL_Window* window) const noexcept { SDL_DestroyWindow(window); }
    void operator()(SDL_GPUDevice* gpu) const noexcept { SDL_DestroyGPUDevice(gpu); }
    void operator()(SDL_Surface* surface) const noexcept { SDL_DestroySurface(surface); }
    void operator()(rkui_sdl3_gpu_renderer* renderer) const noexcept {
        rkui_sdl3_gpu_renderer_destroy(renderer);
    }
};

// The graphics card must let go of the window before the window closes.
struct ReleaseWindow {
    SDL_GPUDevice* gpu;
    void operator()(SDL_Window* window) const noexcept {
        SDL_ReleaseWindowFromGPUDevice(gpu, window);
    }
};

using ClaimedWindow = std::unique_ptr<SDL_Window, ReleaseWindow>;
using Window = std::unique_ptr<SDL_Window, Close>;
using GpuDevice = std::unique_ptr<SDL_GPUDevice, Close>;
using Surface = std::unique_ptr<SDL_Surface, Close>;
using Renderer = std::unique_ptr<rkui_sdl3_gpu_renderer, Close>;

} // namespace no_route_home::app
