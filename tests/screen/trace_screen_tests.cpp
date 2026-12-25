// The trace on the screen: the panel with the clock, and the route on the city.
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "screen/screen.hpp"
#include "test_screen.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace std::chrono_literals;
using no_route_home::test::TestScreen;
namespace screen = no_route_home::screen;

namespace {

struct Point {
    float x;
    float y;
};

Point middle_of(const rkui_rect& box) {
    return {.x = box.x + (box.width / 2.0F), .y = box.y + (box.height / 2.0F)};
}

bool is_near(Point one, Point two) {
    return std::hypot(one.x - two.x, one.y - two.y) < 1.5F;
}

bool overlap(const rkui_rect& one, const rkui_rect& two) {
    return one.x < two.x + two.width && two.x < one.x + one.width && one.y < two.y + two.height &&
           two.y < one.y + one.height;
}

// The box of the only element that the selector finds, as the layout gives it. Empty when
// there is no such one.
rkui_rect box_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    CHECK(found.size() == 1);
    return found.size() == 1 ? test.box_of(found[0]) : rkui_rect{};
}

// The same, as the picture shows it.
rkui_rect drawn_box_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    CHECK(found.size() == 1);
    return found.size() == 1 ? test.drawn_box_of(found[0]) : rkui_rect{};
}

// The color of the only element that the selector finds. A ring shows it as its border.
std::string color_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    if (found.size() != 1) {
        return "no element";
    }
    return test.style_of(found[0], selector.ends_with(".ring") ? "border-left-color" : "color");
}

// The text of the only element that the selector finds, or "no element".
std::string text_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    return found.size() == 1 ? test.text_of(found[0]) : "no element";
}

struct Route {
    float length = 0.0F;
    float red = 0.0F;
};

// The part of the bar that is full, from 0 to 1.
float bar_of(const TestScreen& test) {
    return box_at(test, "#trace-done").width / box_at(test, "#trace-bar").width;
}

bool has_route(const TestScreen& test) {
    return !test.find_all(".leg").empty() || !test.find_all(".end").empty();
}

// The length of the route, and of the red part of it.
Route route_of(const TestScreen& test) {
    const std::vector<rkui_element> legs = test.find_all(".leg");
    const std::vector<rkui_element> red = test.find_all(".red");
    CHECK(red.size() == legs.size());
    if (red.size() != legs.size()) {
        return {};
    }
    Route route;
    for (std::size_t leg = 0; leg < legs.size(); ++leg) {
        const rkui_rect line = test.box_of(legs[leg]);
        const rkui_rect red_line = test.box_of(red[leg]);
        const bool flat = line.width > line.height;
        route.length += flat ? line.width : line.height;
        route.red += flat ? red_line.width : red_line.height;
    }
    return route;
}

// Port 21 of the practice computer is weak, so its trace starts at once. It needs 60
// seconds.
void connect_with_noise(const TestScreen& test) {
    test.run("connect 192.0.2.10 21 -u guest");
    test.pass(2s);
}

} // namespace

TEST_CASE("the panel says that there is no trace, also during the start delay") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update());
    CHECK(text_at(test, "#no-trace") == "No trace");
    CHECK(test.find_all("#trace-clock").empty());
    CHECK(test.find_all("#trace-bar").empty());
    test.run("connect 192.0.2.10 80");
    test.pass(2s + 44s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#no-trace") == "No trace");
    CHECK(test.find_all("#trace-clock").empty());
    // The delay is 45 seconds.
    test.pass(1s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#trace-clock") == "01:00");
    CHECK(test.problems.empty());
}

TEST_CASE("the panel shows the time left as a clock and as a bar, and the shell one warning") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    REQUIRE(test.update());
    CHECK(test.find_all("#no-trace").empty());
    CHECK(text_at(test, "#trace-clock") == "01:00");
    CHECK(text_at(test, "#trace-caption") == "left before the trace finds you");
    CHECK(test.find_all("#trace-stopped").empty());
    CHECK(bar_of(test) < 0.001F);
    CHECK(text_at(test, ".warning") == "! A trace started. Disconnect before it finds you");
    test.pass(15s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#trace-clock") == "00:45");
    CHECK(std::abs(bar_of(test) - 0.25F) < 0.002F);
    CHECK(test.find_all(".warning").size() == 1);
    CHECK(test.problems.empty());
}

TEST_CASE("the clock shows 0 only when the trace found the player") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    test.pass(59s + 10ms);
    REQUIRE(test.update());
    CHECK(text_at(test, "#trace-clock") == "00:01");
    test.pass(1s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#trace-clock") == "00:00");
    CHECK(test.find_all("#trace-stopped").empty());
    CHECK(std::abs(bar_of(test) - 1.0F) < 0.001F);
    CHECK(test.rows()[test.rows().size() - 2] ==
          "! The trace found you, and 192.0.2.10 closed the connection");
    CHECK(test.rows().back() == "kite@laptop:~$  ");
    CHECK(test.problems.empty());
}

TEST_CASE("noise takes time from the clock at once, and does not move the bar") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    test.pass(15s);
    test.run("scan 192.0.2.10 &");
    REQUIRE(test.update());
    CHECK(text_at(test, "#trace-clock") == "00:30");
    CHECK(std::abs(bar_of(test) - 0.25F) < 0.002F);
}

TEST_CASE("after a disconnect, the clock stands still with the word stopped") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    test.pass(15s);
    test.run("disconnect");
    test.pass(20s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#trace-clock") == "00:45");
    CHECK(text_at(test, "#trace-stopped") == "stopped");
    CHECK(std::abs(bar_of(test) - 0.25F) < 0.002F);
    connect_with_noise(test);
    REQUIRE(test.update());
    // The second noise makes the trace faster.
    CHECK(text_at(test, "#trace-clock") == "00:30");
    CHECK(test.find_all("#trace-stopped").empty());
}

TEST_CASE("the clock has a dim color while the trace is stopped") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    REQUIRE(test.update());
    CHECK(color_at(test, "#trace-clock") == "rgb(255, 181, 102)");
    test.run("disconnect");
    REQUIRE(test.update());
    CHECK(color_at(test, "#trace-clock") == "rgb(146, 127, 139)");
}

TEST_CASE("the end at the target becomes red when the trace starts") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("connect 192.0.2.10 80");
    test.pass(2s);
    REQUIRE(test.update());
    CHECK(color_at(test, "#target .ring") == "rgb(150, 238, 228)");
    test.pass(45s);
    REQUIRE(test.update());
    CHECK(color_at(test, "#target .ring") == "rgb(255, 90, 60)");
    CHECK(color_at(test, "#you .ring") == "rgb(150, 238, 228)");
}

TEST_CASE("the names on the city are not turned as the streets are") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    REQUIRE(test.update());
    for (const std::string_view label : {"#you .label", "#target .label"}) {
        // A turned box needs 5 more units.
        CHECK(drawn_box_at(test, label).height - box_at(test, label).height < 2.5F);
    }
}

TEST_CASE("the route goes from the player to the connected computer, with their names") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("connect 192.0.2.10 80");
    REQUIRE(test.update());
    CHECK(!has_route(test));
    test.pass(2s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#you .name") == "You");
    CHECK(text_at(test, "#you .address") == "198.51.100.7");
    CHECK(text_at(test, "#target .name") == "practice");
    CHECK(text_at(test, "#target .address") == "192.0.2.10");
    test.run("disconnect");
    REQUIRE(test.update());
    CHECK(!has_route(test));
    CHECK(test.problems.empty());
}

TEST_CASE("the route is on the streets of the picture") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    REQUIRE(test.update());
    // Two crossings of streets in the picture of the city.
    CHECK(is_near(middle_of(drawn_box_at(test, "#you .ring")), {.x = 1062.0F, .y = 656.4F}));
    CHECK(is_near(middle_of(drawn_box_at(test, "#target .ring")), {.x = 1345.0F, .y = 368.6F}));
    // Along the streets: 3 rows up, 5 columns to the right, and 3 rows up.
    const std::vector<rkui_element> legs = test.find_all(".leg");
    REQUIRE(legs.size() == 3);
    CHECK(is_near(middle_of(test.drawn_box_of(legs[0])), {.x = 1057.9F, .y = 589.0F}));
    CHECK(is_near(middle_of(test.drawn_box_of(legs[1])), {.x = 1203.5F, .y = 512.5F}));
    CHECK(is_near(middle_of(test.drawn_box_of(legs[2])), {.x = 1349.1F, .y = 436.0F}));
    CHECK(std::abs(route_of(test).length - 570.0F) < 20.0F);
}

TEST_CASE("the route becomes red from the target to the player, as much as the bar") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    for (int count = 0; count < 9; ++count) {
        REQUIRE(test.update());
        const auto [length, red] = route_of(test);
        CHECK(std::abs((red / length) - bar_of(test)) < 0.002F);
        test.pass(6s);
    }
}

TEST_CASE("only the start of the route is not red near the end of the trace") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    // 90 of 100 parts.
    test.pass(54s);
    REQUIRE(test.update());
    const std::vector<rkui_element> legs = test.find_all(".leg");
    const std::vector<rkui_element> red = test.find_all(".red");
    REQUIRE(legs.size() == 3);
    const rkui_rect first = test.box_of(legs[0]);
    const rkui_rect first_red = test.box_of(red[0]);
    CHECK(std::abs(first_red.y - first.y) < 1.0F);
    CHECK(first.y + first.height > first_red.y + first_red.height + 50.0F);
    // The other two legs are all red, and the red is as wide as the line.
    for (std::size_t leg = 1; leg < legs.size(); ++leg) {
        const rkui_rect line = test.box_of(legs[leg]);
        const rkui_rect red_line = test.box_of(red[leg]);
        CHECK(std::hypot(red_line.x - line.x, red_line.y - line.y) < 0.5F);
        CHECK(std::hypot(red_line.width - line.width, red_line.height - line.height) < 0.5F);
    }
}

TEST_CASE("the red part starts at the end of the target") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    test.pass(6s);
    REQUIRE(test.update());
    const std::vector<rkui_element> legs = test.find_all(".leg");
    const std::vector<rkui_element> red = test.find_all(".red");
    REQUIRE(red.size() == 3);
    // 57 of 570 units, on the last leg, which goes up to the target.
    CHECK(std::abs(test.box_of(red[2]).y - test.box_of(legs[2]).y) < 1.0F);
    CHECK(std::abs(test.box_of(red[2]).height - 57.0F) < 4.0F);
    CHECK(test.box_of(red[1]).width < 1.0F);
    CHECK(test.box_of(red[0]).height < 1.0F);
}

TEST_CASE("the panel of the trace covers nothing else") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    for (const screen::Size size : {
             screen::Size{.width = 1280, .height = 720},
             screen::Size{.width = 1600, .height = 900},
             screen::Size{.width = 1920, .height = 1200},
             screen::Size{.width = 3440, .height = 1440},
             screen::Size{.width = 1280, .height = 1024},
             screen::Size{.width = 1280, .height = 1400},
         }) {
        REQUIRE(test.update(size.width, size.height));
        const rkui_rect trace = box_at(test, "#trace");
        CHECK(!overlap(trace, box_at(test, "#panel")));
        CHECK(!overlap(trace, box_at(test, "#top")));
        CHECK(!overlap(trace, drawn_box_at(test, "#you .label")));
        CHECK(!overlap(trace, drawn_box_at(test, "#target .label")));
        CHECK(trace.x + trace.width < size.width);
        CHECK(trace.y + trace.height < size.height);
    }
}

TEST_CASE("the player sees the full route, but not in a window with less width than 16:10") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    for (const screen::Size size : {
             screen::Size{.width = 1280, .height = 720},
             screen::Size{.width = 1920, .height = 1200},
             screen::Size{.width = 3440, .height = 1440},
         }) {
        REQUIRE(test.update(size.width, size.height));
        const rkui_rect target = drawn_box_at(test, "#target .label");
        CHECK(!overlap(drawn_box_at(test, "#you .ring"), box_at(test, "#panel")));
        CHECK(target.x + target.width < size.width);
    }
}

TEST_CASE("the player sees the target of the route also in a window of 4:3") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    connect_with_noise(test);
    REQUIRE(test.update(1280.0F, 960.0F));
    const rkui_rect label = drawn_box_at(test, "#target .label");
    CHECK(label.x + label.width < 1280.0F);
    CHECK(!overlap(drawn_box_at(test, "#target .ring"), box_at(test, "#panel")));
}
