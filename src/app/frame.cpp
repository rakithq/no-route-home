#include "app/frame.hpp"

#include "app/sdl_handles.hpp"
#include "mission/first_mission.hpp"
#include "rakit_ui.h"
#include "rakit_ui_sdl3_gpu.h"
#include "screen/screen.hpp"
#include "sim/texts.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>

#include <array>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace no_route_home::app {

std::unexpected<std::string> sdl_error(const sim::Texts& texts, sim::Key key) {
    return std::unexpected(texts.get(key, {{.place = "cause", .text = SDL_GetError()}}));
}

void write_problem(std::string_view problem) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): SDL has no other log function.
    SDL_Log("%s", std::string(problem).c_str());
}

std::expected<std::unique_ptr<screen::Screen>, std::string>
create_screen(rkui_sdl3_gpu_renderer* renderer, const Assets& assets) {
    screen::ScreenOptions options{
        .assets_folder = assets.folder,
        .textures = {},
        .mission = mission::first_mission(),
        .texts = assets.texts,
        .report = write_problem,
    };
    if (rkui_sdl3_gpu_renderer_get_texture_interface(renderer, &options.textures) != RKUI_OK) {
        return sdl_error(assets.texts, sim::Key{"error.graphics"});
    }
    return screen::Screen::create(std::move(options));
}

bool draw(const screen::Screen& screen, rkui_sdl3_gpu_renderer* renderer,
          SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, Uint32 width, Uint32 height) {
    rkui_draw_list list{};
    list.struct_size = sizeof(list);
    if (rkui_render(screen.ui(), &list) != RKUI_OK) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): the function is from SDL3.
        return SDL_SetError("the UI has no draw list");
    }
    if (rkui_sdl3_gpu_renderer_upload(renderer, commands, &list) != RKUI_OK) {
        return false;
    }
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    color.clear_color = {.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands, &color, 1, nullptr);
    const rkui_result drawn = rkui_sdl3_gpu_renderer_draw(renderer, commands, pass, width, height);
    SDL_EndGPURenderPass(pass);
    return drawn == RKUI_OK;
}

GpuTexture make_picture(SDL_GPUDevice* gpu, SDL_GPUTextureFormat format, PixelSize size) {
    SDL_GPUTextureCreateInfo picture{};
    picture.type = SDL_GPU_TEXTURETYPE_2D;
    picture.format = format;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the macros are from SDL3.
    picture.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    picture.width = size.width;
    picture.height = size.height;
    picture.layer_count_or_depth = 1;
    picture.num_levels = 1;
    return {SDL_CreateGPUTexture(gpu, &picture), ReleaseTexture{gpu}};
}

bool finish(SDL_GPUDevice* gpu, SDL_GPUCommandBuffer* commands) {
    const GpuFence done(SDL_SubmitGPUCommandBufferAndAcquireFence(commands), ReleaseFence{gpu});
    const std::array<SDL_GPUFence*, 1> fences{done.get()};
    return done != nullptr && SDL_WaitForGPUFences(gpu, true, fences.data(), 1);
}

} // namespace no_route_home::app
