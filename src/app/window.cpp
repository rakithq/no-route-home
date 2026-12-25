#include "app/window.hpp"

#include "app/frame.hpp"
#include "app/game_window.hpp"
#include "command_line/command_line.hpp"
#include "rakit_ui_sdl3_gpu.h"
#include "screen/screen.hpp"
#include "sim/texts.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <chrono>
#include <cstddef>
#include <expected>
#include <string>

namespace no_route_home::app {

namespace {

constexpr int start_width = 1600;
constexpr int start_height = 900;
constexpr int smallest_width = 1280;
constexpr int smallest_height = 720;

// One notch of the mouse wheel moves the view by this number of rows.
constexpr std::ptrdiff_t rows_of_wheel = 3;

void change_full_screen(SDL_Window* window) {
    const bool full_screen = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (!SDL_SetWindowFullscreen(window, !full_screen)) {
        // The game goes on in the same window.
        write_problem(SDL_GetError());
    }
}

// Ctrl is down, and Alt is not: some keyboards type letters with AltGr, and Windows
// sends AltGr as Ctrl and Alt.
bool is_control(SDL_Keymod keys) {
    return (keys & SDL_KMOD_CTRL) != 0 && (keys & SDL_KMOD_ALT) == 0;
}

void press_key(const SDL_KeyboardEvent& key, SDL_Window* window, screen::Screen& screen) {
    using command_line::Move;
    switch (key.key) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        // A key that stays down does not enter the next line, and does not close the end screen.
        if (!key.repeat) {
            screen.enter();
        }
        break;
    case SDLK_BACKSPACE:
        screen.erase();
        break;
    case SDLK_DELETE:
        screen.erase_next();
        break;
    case SDLK_LEFT:
        screen.move(Move::left);
        break;
    case SDLK_RIGHT:
        screen.move(Move::right);
        break;
    case SDLK_HOME:
        screen.move(Move::start);
        break;
    case SDLK_END:
        screen.move(Move::end);
        break;
    case SDLK_UP:
        screen.older();
        break;
    case SDLK_DOWN:
        screen.newer();
        break;
    case SDLK_TAB:
        screen.complete();
        break;
    case SDLK_PAGEUP:
        screen.scroll_pages(1);
        break;
    case SDLK_PAGEDOWN:
        screen.scroll_pages(-1);
        break;
    case SDLK_C:
        if (is_control(key.mod)) {
            screen.stop();
        }
        break;
    case SDLK_F11:
        if (!key.repeat) {
            change_full_screen(window);
        }
        break;
    default:
        break;
    }
}

// Gives all events since the last call to the screen. Gives false when the
// player closes the window.
bool handle_events(SDL_Window* window, screen::Screen& screen) {
    bool open = true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            open = false;
        } else if (event.type == SDL_EVENT_TEXT_INPUT) {
            // The text of the system, so that each keyboard layout works.
            screen.type(event.text.text);
        } else if (event.type == SDL_EVENT_KEY_DOWN) {
            press_key(event.key, window, screen);
        } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            // Up is more than 0, also when the system turns the direction around.
            screen.scroll(std::ptrdiff_t{event.wheel.integer_y} * rows_of_wheel);
        }
    }
    return open;
}

// Shows one frame after the other. It has all that a frame needs.
class Loop {
  public:
    Loop(SDL_GPUDevice* gpu, const GameWindow& game, const sim::Texts& texts)
        : gpu_(gpu), window_(game.window.get()), renderer_(game.renderer.get()),
          screen_(game.screen.get()), texts_(&texts) {}

    // Gives false when the player closes the window.
    [[nodiscard]] std::expected<bool, std::string> show_frame() {
        SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu_);
        if (commands == nullptr) {
            return sdl_error(*texts_, sim::Key{"error.draw"});
        }
        SDL_GPUTexture* target = nullptr;
        Uint32 width = 0;
        Uint32 height = 0;
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window_, &target, &width, &height)) {
            auto error = sdl_error(*texts_, sim::Key{"error.draw"});
            SDL_CancelGPUCommandBuffer(commands);
            return error;
        }
        // The time also runs while the window is minimized. It moves before the events,
        // so that a new command does not get time from before its start.
        const std::chrono::nanoseconds now{SDL_GetTicksNS()};
        const std::chrono::nanoseconds elapsed = now - last_;
        last_ = now;
        screen_->advance(elapsed);
        // The events come after the wait: a key that the player types during the
        // wait is then in this frame, and not in the next one.
        const bool open = handle_events(window_, *screen_);
        Result result = target == nullptr ? Result{}
                                          : draw_frame(commands, target,
                                                       {.width = width, .height = height}, elapsed);
        if (!SDL_SubmitGPUCommandBuffer(commands) && result) {
            result = sdl_error(*texts_, sim::Key{"error.draw"});
        }
        if (!result) {
            return std::unexpected(result.error());
        }
        if (target == nullptr) {
            // A minimized window has no picture, so nothing waits for the
            // display. Do not use the full processor.
            constexpr Uint32 hidden_delay = 16;
            SDL_Delay(hidden_delay);
        }
        return open;
    }

  private:
    [[nodiscard]] Result draw_frame(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                    PixelSize size, std::chrono::nanoseconds elapsed) {
        const std::chrono::duration<float> delta_time = elapsed;
        Result updated = screen_->update(
            {.width = static_cast<float>(size.width), .height = static_cast<float>(size.height)},
            delta_time.count());
        if (updated && !draw(*screen_, renderer_, commands, target, size.width, size.height)) {
            return sdl_error(*texts_, sim::Key{"error.draw"});
        }
        return updated;
    }

    SDL_GPUDevice* gpu_;
    SDL_Window* window_;
    rkui_sdl3_gpu_renderer* renderer_;
    screen::Screen* screen_;
    const sim::Texts* texts_;
    // The time of the last frame, from the start of the program.
    std::chrono::nanoseconds last_{SDL_GetTicksNS()};
};

} // namespace

Result run_window(SDL_GPUDevice* gpu, const Assets& assets) {
    const std::expected<GameWindow, std::string> game =
        open_game(gpu, assets, start_width, start_height,
                  SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE);
    if (!game) {
        return std::unexpected(game.error());
    }
    if (!SDL_SetWindowMinimumSize(game->window.get(), smallest_width, smallest_height)) {
        return sdl_error(assets.texts, sim::Key{"error.window"});
    }
    Loop loop(gpu, *game, assets.texts);
    while (true) {
        const std::expected<bool, std::string> open = loop.show_frame();
        if (!open) {
            return std::unexpected(open.error());
        }
        if (!*open) {
            return {};
        }
    }
}

} // namespace no_route_home::app
