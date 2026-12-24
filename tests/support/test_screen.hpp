// The real screen with the real assets, and no window.
#pragma once

#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "screen/screen.hpp"
#include "test_texts.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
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

    explicit TestScreen(std::string assets_folder = NO_ROUTE_HOME_ASSETS,
                        rkui_texture_interface textures = {}) {
        auto made = screen::Screen::create({
            .assets_folder = std::move(assets_folder),
            .textures = textures,
            .mission = mission::first_mission(),
            .texts = real_texts(problems),
            .report = report_to(problems),
        });
        if (made) {
            screen = std::move(*made);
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

    // The text of each row of the shell, from the top. A row with the caret has
    // one space at its end.
    [[nodiscard]] std::vector<std::string> rows() const {
        std::vector<std::string> texts;
        for (const rkui_element row : find_all(".row")) {
            texts.push_back(text_of(row));
        }
        return texts;
    }

    [[nodiscard]] rkui_rect box_of(rkui_element element) const {
        rkui_element_layout layout{};
        layout.struct_size = sizeof(layout);
        CHECK(rkui_element_get_layout(screen->ui(), element, &layout) == RKUI_OK);
        return layout.border_box;
    }
};

} // namespace no_route_home::test
