// What the shell writes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace no_route_home::sim {

// The simulation does not know colors.
enum class Style : std::uint8_t { prompt, command, normal, dim, warning };

struct Part {
    std::string text;
    Style style = Style::normal;
    friend bool operator==(const Part&, const Part&) = default;
};

// A line has at most this number of parts, because the UI has a fixed number
// of places for them.
constexpr std::size_t max_parts = 6;
using Line = std::vector<Part>;

// A line with one part.
[[nodiscard]] inline Line line_of(std::string text, Style style = Style::normal) {
    return {{.text = std::move(text), .style = style}};
}

} // namespace no_route_home::sim
