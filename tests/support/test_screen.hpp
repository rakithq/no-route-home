// The real screen with the real assets, and no window.
#pragma once

#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "screen/screen.hpp"
#include "sim/mission.hpp"
#include "test_texts.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace no_route_home::test {

struct TestScreen {
    std::vector<std::string> problems;
    // The message for the player when the screen does not start.
    std::string error;
    std::unique_ptr<screen::Screen> screen;

    // The shell of a new game has its first line only with `first_line`.
    explicit TestScreen(std::string assets_folder = NO_ROUTE_HOME_ASSETS,
                        rkui_texture_interface textures = {}, bool first_line = false,
                        sim::Mission mission = mission::first_mission()) {
        auto made = screen::Screen::create({
            .assets_folder = std::move(assets_folder),
            .textures = textures,
            .mission = std::move(mission),
            .texts = real_texts(problems),
            .report = report_to(problems),
        });
        if (made) {
            screen = std::move(*made);
            if (!first_line) {
                run("clear");
            }
        } else {
            error = made.error();
        }
    }

    [[nodiscard]] bool update(float width = 1600.0F, float height = 900.0F) const {
        return screen->update({.width = width, .height = height}, 1.0F / 60.0F).has_value();
    }

    void run(std::string_view line) const {
        screen->type(line);
        screen->enter();
    }

    // Lets this time pass, in frames of 250 ms or less.
    void pass(std::chrono::nanoseconds time) const {
        constexpr std::chrono::nanoseconds longest = std::chrono::milliseconds{250};
        for (; time.count() > 0; time -= longest) {
            screen->advance(std::min(time, longest));
        }
    }

    [[nodiscard]] std::vector<rkui_element> find_all(std::string_view selector) const {
        std::vector<rkui_element> elements(256);
        std::size_t count = 0;
        CHECK(rkui_document_query_selector_all(screen->ui(), screen->document(), selector.data(),
                                               selector.size(), elements.data(), elements.size(),
                                               &count) == RKUI_OK);
        elements.resize(count);
        return elements;
    }

    [[nodiscard]] std::string text_of(rkui_element element) const {
        std::array<char, 512> text{};
        std::size_t length = 0;
        CHECK(rkui_element_get_text(screen->ui(), element, text.data(), text.size(), &length) ==
              RKUI_OK);
        return {text.data(), length};
    }

    [[nodiscard]] std::string style_of(rkui_element element, std::string_view property) const {
        std::array<char, 64> value{};
        std::size_t length = 0;
        CHECK(rkui_element_get_computed_style(screen->ui(), element, property.data(),
                                              property.size(), value.data(), value.size(),
                                              &length) == RKUI_OK);
        return {value.data(), std::min(length, value.size())};
    }

    // The text of each row of the shell, from the top. A row with the caret has
    // one space at its end.
    [[nodiscard]] std::vector<std::string> rows() const {
        std::vector<std::string> texts;
        for (const rkui_element row : find_all(".row")) {
            texts.push_back(text_of(row));
        }
        return texts;
    }

    // Empty when the shell has no row.
    [[nodiscard]] std::string last_row() const {
        const std::vector<std::string> texts = rows();
        return texts.empty() ? std::string{} : texts.back();
    }

    [[nodiscard]] rkui_rect box_of(rkui_element element) const {
        rkui_element_layout layout{};
        layout.struct_size = sizeof(layout);
        CHECK(rkui_element_get_layout(screen->ui(), element, &layout) == RKUI_OK);
        return layout.border_box;
    }

    // The box around the element in the picture of the last update. The layout does not know
    // that a transform moves an element, but the picture does. Only for an element with a
    // background and round corners.
    [[nodiscard]] rkui_rect drawn_box_of(rkui_element element) const {
        rkui_draw_list list{};
        list.struct_size = sizeof(list);
        CHECK(rkui_render(screen->ui(), &list) == RKUI_OK);
        const rkui_rect box = box_of(element);
        // The library moves the sides to whole pixels.
        constexpr float near = 2.0F;
        for (std::uint32_t command = 0; command < list.command_count; ++command) {
            const rkui_rect& shape = list.material_data[command].shape.rect;
            if (list.commands[command].material == RKUI_MATERIAL_ROUNDED_BOX &&
                std::hypot(shape.x - box.x, shape.y - box.y) < near &&
                std::hypot(shape.width - box.width, shape.height - box.height) < near) {
                return bounds_of(list, list.commands[command]);
            }
        }
        constexpr bool is_in_the_picture = false;
        CHECK(is_in_the_picture);
        return {};
    }

  private:
    // The box around the vertices of the command.
    static rkui_rect bounds_of(const rkui_draw_list& list, const rkui_draw_command& command) {
        float left = std::numeric_limits<float>::max();
        float top = left;
        float right = -left;
        float bottom = -left;
        for (std::uint32_t place = 0; place < command.index_count; ++place) {
            const std::uint32_t at = command.index_offset + place;
            const std::uint32_t index = list.index_size == sizeof(std::uint16_t)
                                            ? static_cast<const std::uint16_t*>(list.indices)[at]
                                            : static_cast<const std::uint32_t*>(list.indices)[at];
            const rkui_vertex& vertex = list.vertices[command.vertex_offset + index];
            left = std::min(left, vertex.x);
            right = std::max(right, vertex.x);
            top = std::min(top, vertex.y);
            bottom = std::max(bottom, vertex.y);
        }
        return {.x = left, .y = top, .width = right - left, .height = bottom - top};
    }
};

[[nodiscard]] inline bool overlap(const rkui_rect& one, const rkui_rect& two) {
    return one.x < two.x + two.width && two.x < one.x + one.width && one.y < two.y + two.height &&
           two.y < one.y + one.height;
}

// The box of the only element that the selector finds, as the layout gives it. Empty when
// there is no such one.
[[nodiscard]] inline rkui_rect box_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    CHECK(found.size() == 1);
    return found.size() == 1 ? test.box_of(found[0]) : rkui_rect{};
}

// The same, as the picture shows it.
[[nodiscard]] inline rkui_rect drawn_box_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    CHECK(found.size() == 1);
    return found.size() == 1 ? test.drawn_box_of(found[0]) : rkui_rect{};
}

// The text of the only element that the selector finds, or "no element".
[[nodiscard]] inline std::string text_at(const TestScreen& test, std::string_view selector) {
    const std::vector<rkui_element> found = test.find_all(selector);
    return found.size() == 1 ? test.text_of(found[0]) : "no element";
}

} // namespace no_route_home::test
