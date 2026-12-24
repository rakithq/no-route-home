#include "screen/screen.hpp"

#include "command_line/command_line.hpp"
#include "rakit_ui.h"
#include "rakit_ui_desktop.h"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace no_route_home::screen {

namespace {

// The size of the shell panel in assets/ui/shell.css. It is the same for each
// size of the window, because all sizes in the panel follow the window.
constexpr command_line::Size panel{.columns = 66, .rows = 17};

// The places for the parts of a line in assets/ui/shell.html. The line that the player
// types also fits: the prompt, and three parts with the caret in the middle.
constexpr std::size_t panel_parts = sim::max_parts;

// One frame moves the game forward by this time at most.
constexpr std::chrono::nanoseconds longest_frame = std::chrono::milliseconds{250};

// The word with this number, from 0, in a text with one space between its words.
std::string_view word_at(std::string_view text, std::size_t number) {
    for (; number > 0; --number) {
        text.remove_prefix(std::min(text.find(' '), text.size() - 1) + 1);
    }
    return text.substr(0, text.find(' '));
}

constexpr int style_number(sim::Style style) noexcept {
    return static_cast<int>(style);
}

// The simulation has no caret, so its style comes after the ones of the simulation.
constexpr int caret_style = style_number(sim::Style::warning) + 1;

// The class in the style sheet.
const char* class_of(int style) noexcept {
    if (style == caret_style) {
        return "caret";
    }
    switch (static_cast<sim::Style>(style)) {
    case sim::Style::prompt:
        return "prompt";
    case sim::Style::command:
        return "command";
    case sim::Style::normal:
        return "normal";
    case sim::Style::dim:
        return "dim";
    case sim::Style::warning:
        return "warning";
    }
    return "";
}

// The command line knows no simulation, so it has its own type for a line.
command_line::Line to_command_line(const sim::Line& line) {
    command_line::Line result;
    for (const sim::Part& part : line) {
        result.push_back({.text = part.text, .style = style_number(part.style)});
    }
    return result;
}

void* allocate(void* /*user_data*/, std::size_t size, std::size_t alignment,
               rkui_memory_tag /*tag*/) {
    return ::operator new(size, std::align_val_t{alignment}, std::nothrow);
}

void deallocate(void* /*user_data*/, void* memory, std::size_t /*size*/, std::size_t alignment,
                rkui_memory_tag /*tag*/) {
    ::operator delete(memory, std::align_val_t{alignment});
}

} // namespace

std::expected<std::unique_ptr<Screen>, std::string> Screen::create(ScreenOptions options) {
    std::unique_ptr<Screen> screen(new Screen(std::move(options)));
    const bool loaded = screen->create_ui() && screen->load_document();
    // The UI also starts without a font, but then the game does not look right.
    if (!screen->missing_file_.empty()) {
        return screen->missing_file_error();
    }
    if (!loaded) {
        return std::unexpected(screen->texts_.get(sim::Key{"error.screen"}));
    }
    return screen;
}

Screen::Screen(ScreenOptions options)
    : assets_folder_(std::move(options.assets_folder)), textures_(options.textures),
      texts_(options.texts), report_(std::move(options.report)),
      laptop_name_(options.mission.laptop.name), laptop_address_(options.mission.laptop.address),
      simulation_(std::move(options.mission), std::move(options.texts)),
      command_line_(panel, {
                               .typed = style_number(sim::Style::command),
                               .caret = caret_style,
                               .names = style_number(sim::Style::dim),
                           }) {
    read_simulation();
}

bool Screen::create_ui() {
    rkui_context_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.version = RKUI_VERSION;
    desc.allocator.allocate = allocate;
    desc.allocator.deallocate = deallocate;
    desc.files.user_data = this;
    desc.files.load = load_file;
    desc.files.release = release_file;
    desc.diagnostics.user_data = this;
    desc.diagnostics.report = report_diagnostic;
    desc.textures = textures_;
    rkui_context* context = nullptr;
    if (rkui_desktop_get_file_interface(&files_) != RKUI_OK ||
        rkui_context_create(&desc, &context) != RKUI_OK) {
        return false;
    }
    ui_.reset(context);
    return true;
}

bool Screen::load_document() {
    constexpr std::string_view model_name = "shell";
    constexpr std::string_view list_name = "rows";
    rkui_binding rows{};
    rows.struct_size = sizeof(rows);
    rows.type = RKUI_BINDING_LIST;
    rows.list = {.user_data = this, .count = count_rows, .bind_item = bind_row};
    const std::string path = assets_folder_ + "ui/shell.html";
    return rkui_model_create(ui(), model_name.data(), model_name.size(), &model_) == RKUI_OK &&
           bind_text("name", laptop_name_) && bind_text("address", laptop_address_) &&
           show_clock() &&
           rkui_model_bind(ui(), model_, list_name.data(), list_name.size(), &rows) == RKUI_OK &&
           rkui_document_load(ui(), path.data(), path.size(), &document_) == RKUI_OK;
}

bool Screen::bind_text(std::string_view name, const std::string& text) const {
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = RKUI_BINDING_STRING;
    binding.data = text.c_str();
    return rkui_model_bind(ui(), model_, name.data(), name.size(), &binding) == RKUI_OK;
}

bool Screen::show_clock() {
    const auto minute = std::chrono::floor<std::chrono::minutes>(now_);
    if (minute == shown_minute_) {
        return true;
    }
    shown_minute_ = minute;
    const auto day = std::chrono::floor<std::chrono::local_days::duration>(minute);
    const std::chrono::year_month_day date{day};
    const std::string weekdays = texts_.get(sim::Key{"clock.weekdays"});
    const std::string months = texts_.get(sim::Key{"clock.months"});
    clock_ = texts_.get(
        sim::Key{"clock.now"},
        {
            {.place = "weekday", .text = word_at(weekdays, std::chrono::weekday{day}.c_encoding())},
            {.place = "day", .text = std::format("{}", static_cast<unsigned>(date.day()))},
            {.place = "month", .text = word_at(months, static_cast<unsigned>(date.month()) - 1)},
            {.place = "year", .text = std::format("{}", static_cast<int>(date.year()))},
            {.place = "time", .text = std::format("{:%H:%M}", minute)},
        });
    return bind_text("clock", clock_);
}

void Screen::type(std::string_view text) {
    command_line_.type(text);
}

void Screen::erase() {
    command_line_.erase();
}

void Screen::erase_next() {
    command_line_.erase_next();
}

void Screen::move(command_line::Move move) {
    command_line_.move(move);
}

void Screen::older() {
    command_line_.older();
}

void Screen::newer() {
    command_line_.newer();
}

void Screen::complete() {
    const sim::Completion completion =
        simulation_.complete(command_line_.typed(), command_line_.caret());
    command_line_.complete(completion.start, completion.text, completion.names);
}

void Screen::enter() {
    if (busy_) {
        command_line_.show_newest();
        return;
    }
    simulation_.run(command_line_.enter());
    read_simulation();
}

void Screen::scroll(std::ptrdiff_t rows) {
    command_line_.scroll(rows);
}

void Screen::scroll_pages(std::ptrdiff_t pages) {
    command_line_.scroll_pages(pages);
}

void Screen::stop() {
    command_line_.show_newest();
    simulation_.stop();
    read_simulation();
}

void Screen::advance(std::chrono::nanoseconds elapsed) {
    rest_ += std::min(elapsed, longest_frame);
    const auto full = std::chrono::floor<std::chrono::milliseconds>(rest_);
    rest_ -= full;
    simulation_.advance(full);
    read_simulation();
}

std::expected<void, std::string> Screen::update(Size size, float delta_time) {
    fill_rows();
    if (!show_clock()) {
        return std::unexpected(texts_.get(sim::Key{"error.screen"}));
    }
    rkui_viewport viewport{};
    viewport.struct_size = sizeof(viewport);
    viewport.width = size.width;
    viewport.height = size.height;
    if (rkui_set_viewport(ui(), &viewport) != RKUI_OK || rkui_update(ui(), delta_time) != RKUI_OK) {
        return std::unexpected(texts_.get(sim::Key{"error.screen"}));
    }
    // The UI loads the pictures only here, and not with the document.
    if (!missing_file_.empty()) {
        return missing_file_error();
    }
    return {};
}

std::unexpected<std::string> Screen::missing_file_error() const {
    return std::unexpected(
        texts_.get(sim::Key{"error.file"}, {{.place = "file", .text = missing_file_}}));
}

void Screen::read_simulation() {
    const sim::Reading reading = simulation_.read();
    if (reading.cleared) {
        command_line_.clear();
    }
    for (const sim::Line& line : reading.new_lines) {
        command_line_.print(to_command_line(line));
    }
    command_line_.set_prompt(to_command_line(reading.prompt));
    command_line_.set_progress(to_command_line(reading.progress));
    busy_ = !reading.progress.empty();
    now_ = reading.now;
}

void Screen::fill_rows() {
    std::vector<command_line::Line> lines = command_line_.view();
    rows_.clear();
    for (command_line::Line& line : lines) {
        Row& row = rows_.emplace_back();
        for (command_line::Part& part : line) {
            row.push_back({.text = std::move(part.text), .style = class_of(part.style)});
        }
    }
}

rkui_result Screen::load_file(void* user_data, const char* path, std::size_t path_length,
                              const void** out_data, std::size_t* out_size) {
    auto& screen = *static_cast<Screen*>(user_data);
    const rkui_file_interface& files = screen.files_;
    const rkui_result result = files.load(files.user_data, path, path_length, out_data, out_size);
    if (result != RKUI_OK) {
        screen.missing_file_ = std::string(path, path_length);
    }
    return result;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the UI library gives the order.
void Screen::release_file(void* user_data, const void* data, std::size_t size) {
    const rkui_file_interface& files = static_cast<const Screen*>(user_data)->files_;
    files.release(files.user_data, data, size);
}

void Screen::report_diagnostic(void* user_data, const rkui_diagnostic* diagnostic) {
    static_cast<const Screen*>(user_data)->report_(
        std::format("{}:{}:{}: {}", std::string_view(diagnostic->file, diagnostic->file_length),
                    diagnostic->line, diagnostic->column,
                    std::string_view(diagnostic->message, diagnostic->message_length)));
}

std::uint32_t Screen::count_rows(void* user_data) {
    return static_cast<std::uint32_t>(static_cast<const Screen*>(user_data)->rows_.size());
}

void Screen::bind_row(void* user_data, std::uint32_t index, rkui_item* item) {
    const Row& row = static_cast<const Screen*>(user_data)->rows_[index];
    // Each place needs a value, so a row with fewer parts has empty ones.
    for (std::size_t part = 0; part < panel_parts; ++part) {
        rkui_binding binding{};
        binding.struct_size = sizeof(binding);
        binding.type = RKUI_BINDING_STRING;
        const std::string text = std::format("text{}", part);
        binding.data = part < row.size() ? row[part].text.c_str() : "";
        rkui_item_bind(item, text.data(), text.size(), &binding);
        const std::string style = std::format("style{}", part);
        binding.data = part < row.size() ? row[part].style : "";
        rkui_item_bind(item, style.data(), style.size(), &binding);
    }
}

} // namespace no_route_home::screen
