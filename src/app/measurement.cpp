#include "app/measurement.hpp"

#include "screen/screen.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::app {

namespace {

// Two searches, one on the laptop and one on the practice computer.
constexpr std::string_view laptop_line = "cat notes.txt|grep light";
constexpr std::string_view practice_line = "cat readme.txt|grep user";
constexpr int frames_of_line = static_cast<int>(laptop_line.size()) + 1;
static_assert(practice_line.size() == laptop_line.size());
static_assert(frames_of_action % frames_of_line == 0, "the last frame has to be Enter");

// One character in each frame, and then Enter.
void type(screen::Screen& screen, int frame, std::string_view line) {
    const auto place = static_cast<std::size_t>(frame % frames_of_line);
    if (place < line.size()) {
        screen.type(line.substr(place, 1));
    } else {
        screen.enter();
    }
}

void type_lines(screen::Screen& screen, int frame) {
    type(screen, frame, laptop_line);
}

// Almost a full panel of new rows in each frame.
void show_output(screen::Screen& screen, int /*frame*/) {
    screen.type("cat notes.txt");
    screen.enter();
}

// To older rows, and then back to the newest one.
void scroll_rows(screen::Screen& screen, int frame) {
    constexpr int rows = 3;
    screen.scroll(frame < frames_of_action / 2 ? rows : -rows);
}

// The value that `percent` of 100 frames do not go over.
double value_at(std::span<const double> sorted, std::size_t percent) {
    constexpr std::size_t all = 100;
    return sorted[(((sorted.size() * percent) + all - 1) / all) - 1];
}

// A name can have commas, for example the one of a software driver.
std::string in_quotes(std::string_view text) {
    std::string quoted = "\"";
    for (const char sign : text) {
        quoted += sign;
        if (sign == '"') {
            quoted += sign;
        }
    }
    return quoted + '"';
}

template <class Frames> std::string summary_of(std::string_view name, const Frames& frames) {
    constexpr double slow = 16.7;
    constexpr std::size_t half = 50;
    constexpr std::size_t almost_all = 99;
    std::vector<double> times;
    times.reserve(std::ranges::size(frames));
    for (const FrameTime& frame : frames) {
        times.push_back(frame.time.count());
    }
    std::ranges::sort(times);
    return std::format("{},{},{},{:.3f},{:.3f},{:.3f}\n", name, times.size(),
                       std::ranges::count_if(times, [](double time) { return time >= slow; }),
                       value_at(times, half), value_at(times, almost_all), times.back());
}

// A running trace moves the clock, the bar and the route in each frame. The player types at
// the same time, because the player has to be fast then.
void run_trace(screen::Screen& screen, int frame) {
    if (frame == 0) {
        // The noise of this port starts the trace of the practice computer.
        screen.type("connect 192.0.2.10 21 -u guest");
        screen.enter();
        // Two seconds, until the connection is open.
        constexpr std::chrono::milliseconds longest_frame{250};
        constexpr int frames = 8;
        for (int count = 0; count < frames; ++count) {
            screen.advance(longest_frame);
        }
    }
    type(screen, frame, practice_line);
}

} // namespace

std::span<const Action> measured_actions() noexcept {
    static constexpr std::array actions{
        Action{.name = "typing", .run = type_lines},
        Action{.name = "output", .run = show_output},
        Action{.name = "scrolling", .run = scroll_rows},
        Action{.name = "trace", .run = run_trace},
    };
    return actions;
}

std::string to_text(const Measurement& measurement) {
    std::string text =
        std::format("version,{}\ngraphics_card,{}\nsize,{}x{}\nstart_ms,{:.1f}\n",
                    measurement.version, in_quotes(measurement.graphics_card), measurement.width,
                    measurement.height, measurement.start.count());
    if (measurement.memory_megabytes) {
        text += std::format("memory_mb,{:.1f}\n", *measurement.memory_megabytes);
    }
    text += "\naction,frames,slow_frames,median_ms,p99_ms,max_ms\n";
    // Not const: this view keeps the place of its first part.
    auto actions =
        measurement.frames | std::views::chunk_by([](const FrameTime& one, const FrameTime& next) {
            return one.action == next.action;
        });
    for (const auto& frames : actions) {
        text += summary_of(frames.front().action, frames);
    }
    text += summary_of("all", measurement.frames);
    text += "\naction,frame,ms\n";
    for (const auto& frames : actions) {
        int number = 0;
        for (const FrameTime& frame : frames) {
            ++number;
            text += std::format("{},{},{:.3f}\n", frame.action, number, frame.time.count());
        }
    }
    return text;
}

} // namespace no_route_home::app
