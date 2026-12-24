// What --measure does and writes.
#pragma once

#include "screen/screen.hpp"

#include <chrono>
#include <optional>
#include <ratio>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::app {

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

// Something that the player does, for some seconds.
struct Action {
    std::string_view name;
    // Does the part of the frame with this number, from 0.
    void (*run)(screen::Screen& screen, int frame);
};

// 10 seconds on a display with 60 pictures per second.
constexpr int frames_of_action = 600;

// All actions, in their order. Each one starts where the one before it ends.
[[nodiscard]] std::span<const Action> measured_actions() noexcept;

struct FrameTime {
    // The name of the action.
    std::string_view action;
    // From the start of the frame until the graphics card has the picture ready.
    Milliseconds time;
};

struct Measurement {
    std::string version;
    std::string graphics_card;
    // The size of the picture in pixels.
    int width = 0;
    int height = 0;
    // From the start of the program to the first picture.
    Milliseconds start{};
    // The most memory that the program had. Not each system tells it.
    std::optional<double> memory_megabytes;
    // One or more. The frames of one action are together.
    std::vector<FrameTime> frames;
};

// Three tables with commas: the program with its graphics card, a summary of each
// action, and all frames. A slow frame needs 16.7 ms or more.
[[nodiscard]] std::string to_text(const Measurement& measurement);

} // namespace no_route_home::app
