#include "app/screenshot.hpp"

#include "app/frame.hpp"
#include "app/sdl_handles.hpp"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"
#include "screen/screen.hpp"
#include "sim/texts.hpp"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>

#include <expected>
#include <memory>
#include <string>

namespace no_route_home::app {

namespace {

constexpr Uint32 width = 1600;
constexpr Uint32 height = 900;
constexpr Uint32 bytes_per_pixel = 4;
constexpr SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

// The texture of the picture and the memory to read it back.
class Picture {
  public:
    explicit Picture(SDL_GPUDevice* gpu)
        : gpu_(gpu), texture_(make_picture(gpu, format, {.width = width, .height = height})) {
        SDL_GPUTransferBufferCreateInfo memory{};
        memory.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        memory.size = width * height * bytes_per_pixel;
        memory_ = SDL_CreateGPUTransferBuffer(gpu, &memory);
    }
    ~Picture() { SDL_ReleaseGPUTransferBuffer(gpu_, memory_); }
    Picture(const Picture&) = delete;
    Picture& operator=(const Picture&) = delete;
    Picture(Picture&&) = delete;
    Picture& operator=(Picture&&) = delete;

    [[nodiscard]] bool valid() const noexcept { return texture_ != nullptr && memory_ != nullptr; }

    // Draws the screen and waits until the pixels are in the memory.
    [[nodiscard]] bool draw_screen(const screen::Screen& screen,
                                   rkui_sdl3_gpu_renderer* renderer) const {
        SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu_);
        if (commands == nullptr) {
            return false;
        }
        if (!draw(screen, renderer, commands, texture_.get(), width, height)) {
            SDL_CancelGPUCommandBuffer(commands);
            return false;
        }
        SDL_GPUTextureRegion from{};
        from.texture = texture_.get();
        from.w = width;
        from.h = height;
        from.d = 1;
        SDL_GPUTextureTransferInfo to{};
        to.transfer_buffer = memory_;
        SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
        SDL_DownloadFromGPUTexture(pass, &from, &to);
        SDL_EndGPUCopyPass(pass);
        return finish(gpu_, commands);
    }

    [[nodiscard]] bool save(const std::string& file) const {
        void* const pixels = SDL_MapGPUTransferBuffer(gpu_, memory_, false);
        if (pixels == nullptr) {
            return false;
        }
        const Surface surface(SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels,
                                                    width * bytes_per_pixel));
        const bool saved = surface != nullptr && SDL_SavePNG(surface.get(), file.c_str());
        SDL_UnmapGPUTransferBuffer(gpu_, memory_);
        return saved;
    }

  private:
    SDL_GPUDevice* gpu_;
    GpuTexture texture_;
    SDL_GPUTransferBuffer* memory_ = nullptr;
};

} // namespace

Result save_screenshot(SDL_GPUDevice* gpu, const Assets& assets, const std::string& file) {
    const Picture picture(gpu);
    rkui_sdl3_gpu_renderer* made = nullptr;
    if (!picture.valid() || rkui_sdl3_gpu_renderer_create(gpu, format, &made) != RKUI_OK) {
        return sdl_error(assets.texts, sim::Key{"error.graphics"});
    }
    const Renderer renderer(made);
    const std::expected<std::unique_ptr<screen::Screen>, std::string> screen =
        create_screen(made, assets);
    if (!screen) {
        return std::unexpected(screen.error());
    }
    if (Result updated = (*screen)->update(
            {.width = static_cast<float>(width), .height = static_cast<float>(height)}, 0.0F);
        !updated) {
        return updated;
    }
    if (!picture.draw_screen(**screen, made)) {
        return sdl_error(assets.texts, sim::Key{"error.draw"});
    }
    if (!picture.save(file)) {
        return sdl_error(assets.texts, sim::Key{"error.save"});
    }
    return {};
}

} // namespace no_route_home::app
