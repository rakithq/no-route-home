#include "app/measurement.hpp"
#include "rakit_test.hpp"
#include "test_screen.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace no_route_home;

namespace {

// Runs all frames of the action, and gives the rows of the shell after the last
// one.
std::vector<std::string> run(const test::TestScreen& test, std::string_view name) {
    for (const app::Action& action : app::measured_actions()) {
        if (action.name == name) {
            for (int frame = 0; frame < app::frames_of_action; ++frame) {
                action.run(*test.screen, frame);
            }
        }
    }
    CHECK(test.update());
    return test.rows();
}

} // namespace

TEST_CASE("the file of a measurement has a summary, and then the time of each frame") {
    const app::Measurement measurement{
        .version = "1.2.3",
        .graphics_card = "A \"fast\" card, 256 bits",
        .width = 1920,
        .height = 1080,
        .start = app::Milliseconds(412.34),
        .memory_megabytes = 98.76,
        .frames =
            {
                {.action = "typing", .time = app::Milliseconds(2)},
                {.action = "typing", .time = app::Milliseconds(16.7)},
                {.action = "typing", .time = app::Milliseconds(1.5)},
                {.action = "output", .time = app::Milliseconds(16.69)},
            },
    };
    CHECK(app::to_text(measurement) == "version,1.2.3\n"
                                       "graphics_card,\"A \"\"fast\"\" card, 256 bits\"\n"
                                       "size,1920x1080\n"
                                       "start_ms,412.3\n"
                                       "memory_mb,98.8\n"
                                       "\n"
                                       "action,frames,slow_frames,median_ms,p99_ms,max_ms\n"
                                       "typing,3,1,2.000,16.700,16.700\n"
                                       "output,1,0,16.690,16.690,16.690\n"
                                       "all,4,1,2.000,16.700,16.700\n"
                                       "\n"
                                       "action,frame,ms\n"
                                       "typing,1,2.000\n"
                                       "typing,2,16.700\n"
                                       "typing,3,1.500\n"
                                       "output,1,16.690\n");
}

TEST_CASE("of 200 frames, two can be slower than the p99") {
    app::Measurement measurement{
        .version = "1",
        .graphics_card = "A card",
        .memory_megabytes = 1.0,
        .frames = {},
    };
    for (int time = 200; time > 0; --time) {
        measurement.frames.push_back({.action = "typing", .time = app::Milliseconds(time)});
    }
    CHECK(app::to_text(measurement).contains("typing,200,184,100.000,198.000,200.000\n"));
}

TEST_CASE("a system that does not tell the memory has no line for it") {
    const app::Measurement measurement{
        .version = "1",
        .graphics_card = "A card",
        .memory_megabytes = std::nullopt,
        .frames = {{.action = "typing", .time = app::Milliseconds(1)}},
    };
    CHECK(!app::to_text(measurement).contains("memory"));
}

TEST_CASE("the measured typing changes the line in each frame, and ends with an empty line") {
    // Two lines. The other frames do the same.
    constexpr int checked_frames = 50;
    const test::TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update());
    std::string before = test.rows().back();
    int changed = 0;
    for (int frame = 0; frame < app::frames_of_action; ++frame) {
        app::measured_actions()[0].run(*test.screen, frame);
        if (frame >= checked_frames && frame + 1 < app::frames_of_action) {
            continue;
        }
        REQUIRE(test.update());
        const std::string now = test.rows().back();
        changed += now == before ? 0 : 1;
        before = now;
    }
    CHECK(changed >= checked_frames);
    CHECK(before == "kite@laptop:~$  ");
    CHECK(test.problems.empty());
}

TEST_CASE("the measured output comes in each frame, and fills the panel") {
    const test::TestScreen test;
    REQUIRE(test.screen != nullptr);
    const std::vector<std::string> rows = run(test, "output");
    REQUIRE(rows.size() == 17);
    CHECK(rows[16] == "kite@laptop:~$  ");
    CHECK(rows[15].contains("Never write a password"));
}

TEST_CASE("the measured trace changes the route in each frame, while the player types") {
    const test::TestScreen test;
    REQUIRE(test.screen != nullptr);
    const app::Action& action = app::measured_actions().back();
    CHECK(action.name == "trace");
    // Each action starts where the one before it ends.
    static_cast<void>(run(test, "scrolling"));
    const auto red = [&test] { return test.box_of(test.find_all(".red").back()).height; };
    constexpr std::chrono::milliseconds frame_time{16};
    constexpr int checked_frames = 50;
    float before = 0.0F;
    std::string line_before;
    int changed_lines = 0;
    for (int frame = 0; frame < checked_frames; ++frame) {
        action.run(*test.screen, frame);
        test.screen->advance(frame_time);
        REQUIRE(test.update());
        REQUIRE(test.find_all(".red").size() == 3);
        CHECK(red() > before);
        before = red();
        const std::string line = test.rows().back();
        changed_lines += line == line_before ? 0 : 1;
        line_before = line;
    }
    CHECK(changed_lines == checked_frames);
    // Each typed line searches in a file, as in the first action.
    const std::vector<std::string> rows = test.rows();
    CHECK(rows.at(rows.size() - 2).starts_with("user robin"));
}

TEST_CASE("the measured trace does not end before the last frame, also on a slow display") {
    const test::TestScreen test;
    REQUIRE(test.screen != nullptr);
    constexpr std::chrono::milliseconds frame_time{33};
    for (int frame = 0; frame < app::frames_of_action; ++frame) {
        app::measured_actions().back().run(*test.screen, frame);
        test.screen->advance(frame_time);
    }
    REQUIRE(test.update());
    CHECK(test.find_all(".red").size() == 3);
    CHECK(test.find_all("#trace-clock").size() == 1);
    CHECK(test.problems.empty());
}

TEST_CASE("the measured scrolling goes to older rows and back") {
    const test::TestScreen test;
    REQUIRE(test.screen != nullptr);
    const std::vector<std::string> newest = run(test, "output");
    constexpr int checked_frames = 20;
    int changed = 0;
    std::vector<std::string> before = newest;
    for (int frame = 0; frame < app::frames_of_action; ++frame) {
        app::measured_actions()[2].run(*test.screen, frame);
        // Some frames at the start, and some at the end.
        if (frame >= checked_frames && frame < app::frames_of_action - checked_frames) {
            continue;
        }
        REQUIRE(test.update());
        std::vector<std::string> now = test.rows();
        changed += now == before ? 0 : 1;
        before = std::move(now);
    }
    CHECK(changed >= (2 * checked_frames) - 1);
    CHECK(before == newest);
}
