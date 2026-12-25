#include "command_line/command_line.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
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

// The place of the character before this place, which is not 0.
std::size_t place_before(std::string_view text, std::size_t place) {
    --place;
    while (place > 0 && is_next_byte(text[place])) {
        --place;
    }
    return place;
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

// Divides the line into rows. An empty line is one empty row.
std::vector<Line> wrap(const Line& line, std::size_t columns) {
    std::vector<Line> rows(1);
    std::size_t free_cells = columns;
    for (const Part& part : line) {
        std::string_view rest = part.text;
        while (!rest.empty()) {
            if (free_cells == 0) {
                rows.emplace_back();
                free_cells = columns;
            }
            const std::string_view piece = rest.substr(0, size_of(rest, free_cells));
            rows.back().push_back({.text = std::string(piece), .style = part.style});
            free_cells -= characters_of(piece);
            rest.remove_prefix(piece.size());
        }
    }
    return rows;
}

} // namespace

void CommandLine::set_prompt(Line prompt) {
    prompt_ = std::move(prompt);
    if (top_) {
        set_top(*top_);
    }
}

void CommandLine::set_progress(Line progress) {
    progress_ = std::move(progress);
    if (top_) {
        set_top(*top_);
    }
}

void CommandLine::print(Line line) {
    const std::size_t rows = rows_of(line);
    output_.push_back({.line = std::move(line), .rows = rows});
    output_rows_ += rows;
    if (output_.size() > most_lines) {
        const std::size_t removed = output_.front().rows;
        output_.pop_front();
        output_rows_ -= removed;
        if (top_) {
            *top_ -= std::min(*top_, removed);
        }
    }
}

void CommandLine::clear() noexcept {
    output_.clear();
    output_rows_ = 0;
    show_newest();
}

void CommandLine::start_again() {
    clear();
    replace_typed({});
    shown_command_ = commands_.size();
}

void CommandLine::show_newest() noexcept {
    names_are_next_ = false;
    top_.reset();
}

void CommandLine::replace_typed(std::string text) {
    typed_ = std::move(text);
    caret_ = typed_.size();
}

void CommandLine::type(std::string_view text) {
    show_newest();
    typed_.insert(caret_, text);
    caret_ += text.size();
}

void CommandLine::erase() {
    show_newest();
    if (caret_ > 0) {
        const std::size_t start = place_before(typed_, caret_);
        typed_.erase(start, caret_ - start);
        caret_ = start;
    }
}

void CommandLine::erase_next() {
    show_newest();
    typed_.erase(caret_, size_of(std::string_view(typed_).substr(caret_), 1));
}

void CommandLine::move(Move move) {
    show_newest();
    switch (move) {
    case Move::left:
        caret_ = caret_ > 0 ? place_before(typed_, caret_) : 0;
        break;
    case Move::right:
        caret_ += size_of(std::string_view(typed_).substr(caret_), 1);
        break;
    case Move::start:
        caret_ = 0;
        break;
    case Move::end:
        caret_ = typed_.size();
        break;
    }
}

void CommandLine::older() {
    show_newest();
    if (shown_command_ == 0) {
        return;
    }
    if (shown_command_ == commands_.size()) {
        new_line_ = typed_;
    }
    --shown_command_;
    replace_typed(commands_[shown_command_]);
}

void CommandLine::newer() {
    show_newest();
    if (shown_command_ == commands_.size()) {
        return;
    }
    ++shown_command_;
    replace_typed(shown_command_ == commands_.size() ? new_line_ : commands_[shown_command_]);
}

void CommandLine::complete(std::size_t start, std::string_view text,
                           std::span<const std::string> names) {
    const bool list = names_are_next_;
    show_newest();
    if (names.empty()) {
        return;
    }
    typed_.replace(start, caret_ - start, text);
    caret_ = start + text.size();
    names_are_next_ = names.size() > 1;
    if (list && names_are_next_) {
        print_names(names);
    }
}

void CommandLine::print_names(std::span<const std::string> names) {
    constexpr std::string_view space = "   ";
    std::string row;
    for (const std::string& name : names) {
        if (!row.empty() &&
            characters_of(row) + space.size() + characters_of(name) > size_.columns) {
            print({{.text = std::exchange(row, {}), .style = styles_.names}});
        }
        if (!row.empty()) {
            row += space;
        }
        row += name;
    }
    print({{.text = std::move(row), .style = styles_.names}});
}

std::string CommandLine::enter() {
    show_newest();
    const bool blank = typed_.find_first_not_of(' ') == std::string::npos;
    if (!blank && (commands_.empty() || commands_.back() != typed_)) {
        commands_.push_back(typed_);
        if (commands_.size() > most_commands) {
            commands_.pop_front();
        }
    }
    shown_command_ = commands_.size();
    caret_ = 0;
    return std::exchange(typed_, {});
}

Line CommandLine::input() const {
    const std::string_view text = typed_;
    const std::string_view after = text.substr(caret_);
    const std::size_t under_caret = size_of(after, 1);
    Line line = prompt_;
    line.push_back({.text = std::string(text.substr(0, caret_)), .style = styles_.typed});
    line.push_back({
        .text = after.empty() ? " " : std::string(after.substr(0, under_caret)),
        .style = styles_.caret,
    });
    line.push_back({.text = std::string(after.substr(under_caret)), .style = styles_.typed});
    return line;
}

// The same number as the one of wrap(), without the work to make the rows.
std::size_t CommandLine::rows_of(const Line& line) const {
    return (std::max<std::size_t>(characters_of(line), 1) + size_.columns - 1) / size_.columns;
}

std::size_t CommandLine::progress_rows() const {
    return progress_.empty() ? 0 : rows_of(progress_);
}

std::size_t CommandLine::most_above() const {
    const std::size_t all = output_rows_ + progress_rows() + rows_of(input());
    return all > size_.rows ? all - size_.rows : 0;
}

std::size_t CommandLine::newest_top() const {
    // A very long typed text does not fit in the view, and the caret can be in its first
    // rows.
    const std::size_t before_caret =
        characters_of(prompt_) + characters_of(std::string_view(typed_).substr(0, caret_));
    const std::size_t caret_row = output_rows_ + progress_rows() + (before_caret / size_.columns);
    return std::min(most_above(), caret_row);
}

std::size_t CommandLine::top() const {
    return top_ ? *top_ : newest_top();
}

void CommandLine::set_top(std::size_t top) {
    top = std::min(top, most_above());
    if (top == newest_top()) {
        top_.reset();
    } else {
        top_ = top;
    }
}

void CommandLine::scroll(std::ptrdiff_t rows) {
    names_are_next_ = false;
    const auto above = static_cast<std::ptrdiff_t>(top());
    set_top(static_cast<std::size_t>(std::max<std::ptrdiff_t>(above - rows, 0)));
}

void CommandLine::scroll_pages(std::ptrdiff_t pages) {
    const std::size_t page = std::max<std::size_t>(size_.rows, 2) - 1;
    scroll(pages * static_cast<std::ptrdiff_t>(page));
}

std::vector<Line> CommandLine::view() const {
    std::vector<Line> view;
    std::size_t above = top();
    const auto add = [&](const Line& line, std::size_t rows) {
        if (above >= rows) {
            above -= rows;
            return;
        }
        for (Line& row : wrap(line, size_.columns)) {
            if (above > 0) {
                --above;
            } else if (view.size() < size_.rows) {
                view.push_back(std::move(row));
            }
        }
    };
    for (const Output& output : output_) {
        if (view.size() == size_.rows) {
            return view;
        }
        add(output.line, output.rows);
    }
    if (!progress_.empty()) {
        add(progress_, rows_of(progress_));
    }
    const Line line = input();
    add(line, rows_of(line));
    return view;
}

} // namespace no_route_home::command_line
