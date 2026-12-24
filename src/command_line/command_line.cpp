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

std::size_t characters_of(std::string_view text) {
    return static_cast<std::size_t>(
        std::ranges::count_if(text, [](char byte) { return !is_next_byte(byte); }));
}

std::size_t characters_of(const Line& line) {
    std::size_t count = 0;
    for (const Part& part : line) {
        count += characters_of(part.text);
    }
    return count;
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
            result.free_cells -= characters_of(piece);
            rest.remove_prefix(piece.size());
        }
    }
    return result;
}

// The number of rows that wrap() makes for this number of characters, without the
// work to make them.
std::size_t row_count(std::size_t characters, std::size_t columns) {
    return (std::max<std::size_t>(characters, 1) + columns - 1) / columns;
}

} // namespace

void CommandLine::set_prompt(Line prompt) {
    prompt_ = std::move(prompt);
}

void CommandLine::set_progress(Line progress) {
    progress_ = std::move(progress);
}

void CommandLine::print(Line line) {
    output_.push_back(std::move(line));
}

void CommandLine::clear() noexcept {
    output_.clear();
    scrolled_ = 0;
}

void CommandLine::type(std::string_view text) {
    typed_ += text;
    scrolled_ = 0;
}

void CommandLine::erase() {
    scrolled_ = 0;
    while (!typed_.empty() && is_next_byte(typed_.back())) {
        typed_.pop_back();
    }
    if (!typed_.empty()) {
        typed_.pop_back();
    }
}

std::string CommandLine::enter() {
    scrolled_ = 0;
    return std::exchange(typed_, {});
}

Line CommandLine::input() const {
    Line line = prompt_;
    line.push_back({.text = typed_, .style = typed_style_});
    return line;
}

void CommandLine::scroll(std::ptrdiff_t rows, Size size) {
    // The input line has one more cell, for the caret.
    std::size_t all_rows = row_count(characters_of(input()) + 1, size.columns);
    if (!progress_.empty()) {
        all_rows += row_count(characters_of(progress_), size.columns);
    }
    for (const Line& line : output_) {
        all_rows += row_count(characters_of(line), size.columns);
    }
    const std::size_t most = all_rows > size.rows ? all_rows - size.rows : 0;
    scrolled_ = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(
        static_cast<std::ptrdiff_t>(scrolled_) + rows, 0, static_cast<std::ptrdiff_t>(most)));
}

std::vector<Line> CommandLine::view(Size size) const {
    Rows newest = wrap(input(), size.columns);
    if (newest.free_cells == 0) {
        newest.rows.emplace_back();
    }
    // The rows from the bottom to the top, without the ones below the view, and
    // only as many as the screen has.
    std::vector<Line> view;
    std::size_t below = scrolled_;
    const auto add = [&view, &below, size](std::vector<Line>& wrapped) {
        while (!wrapped.empty() && view.size() < size.rows) {
            if (below > 0) {
                --below;
            } else {
                view.push_back(std::move(wrapped.back()));
            }
            wrapped.pop_back();
        }
    };
    add(newest.rows);
    if (!progress_.empty()) {
        Rows progress = wrap(progress_, size.columns);
        add(progress.rows);
    }
    for (auto line = output_.rbegin(); line != output_.rend() && view.size() < size.rows; ++line) {
        Rows wrapped = wrap(*line, size.columns);
        add(wrapped.rows);
    }
    std::ranges::reverse(view);
    return view;
}

} // namespace no_route_home::command_line
