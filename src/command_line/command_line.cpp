#include "command_line/command_line.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace no_route_home::command_line {

namespace {

// A character in UTF-8 has one first byte, and possibly some next bytes.
bool is_next_byte(char byte) noexcept {
    constexpr unsigned mask = 0xC0;
    constexpr unsigned next = 0x80;
    return (static_cast<unsigned char>(byte) & mask) == next;
}

// The number of bytes in the first `characters` characters of the text.
std::size_t size_of(std::string_view text, std::size_t characters) {
    std::size_t size = 0;
    for (; characters > 0 && size < text.size(); --characters) {
        ++size;
        while (size < text.size() && is_next_byte(text[size])) {
            ++size;
        }
    }
    return size;
}

struct Rows {
    std::vector<Line> rows;
    // The number of free cells in the last row.
    std::size_t free_cells;
};

// Divides the line into rows. An empty line is one empty row.
Rows wrap(const Line& line, std::size_t columns) {
    Rows result{.rows = {{}}, .free_cells = columns};
    for (const Part& part : line) {
        std::string_view rest = part.text;
        while (!rest.empty()) {
            if (result.free_cells == 0) {
                result.rows.emplace_back();
                result.free_cells = columns;
            }
            const std::string_view piece = rest.substr(0, size_of(rest, result.free_cells));
            result.rows.back().push_back({.text = std::string(piece), .style = part.style});
            result.free_cells -= static_cast<std::size_t>(
                std::ranges::count_if(piece, [](char byte) { return !is_next_byte(byte); }));
            rest.remove_prefix(piece.size());
        }
    }
    return result;
}

} // namespace

void CommandLine::set_prompt(Line prompt) {
    prompt_ = std::move(prompt);
}

void CommandLine::print(Line line) {
    output_.push_back(std::move(line));
}

void CommandLine::clear() noexcept {
    output_.clear();
}

void CommandLine::type(std::string_view text) {
    typed_ += text;
}

void CommandLine::erase() {
    while (!typed_.empty() && is_next_byte(typed_.back())) {
        typed_.pop_back();
    }
    if (!typed_.empty()) {
        typed_.pop_back();
    }
}

std::string CommandLine::enter() {
    return std::exchange(typed_, {});
}

std::vector<Line> CommandLine::view(Size size) const {
    Line input = prompt_;
    input.push_back({.text = typed_, .style = typed_style_});
    Rows newest = wrap(input, size.columns);
    if (newest.free_cells == 0) {
        newest.rows.emplace_back();
    }
    // The rows from the bottom to the top, and only as many as the screen has.
    std::vector<Line> view;
    const auto add = [&view, size](std::vector<Line>& wrapped) {
        while (!wrapped.empty() && view.size() < size.rows) {
            view.push_back(std::move(wrapped.back()));
            wrapped.pop_back();
        }
    };
    add(newest.rows);
    for (auto line = output_.rbegin(); line != output_.rend() && view.size() < size.rows; ++line) {
        Rows wrapped = wrap(*line, size.columns);
        add(wrapped.rows);
    }
    std::ranges::reverse(view);
    return view;
}

} // namespace no_route_home::command_line
