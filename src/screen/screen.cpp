#include "screen/screen.hpp"

#include "command_line/command_line.hpp"
#include "rakit_ui.h"
#include "rakit_ui_desktop.h"
#include "screen/route.hpp"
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
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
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

// The end screen does not take the Enter key before this time.
constexpr std::chrono::nanoseconds shortest_end = std::chrono::seconds{1};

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

rkui_binding to_binding(const char* text) noexcept {
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = RKUI_BINDING_STRING;
    binding.data = text;
    return binding;
}

void bind_to_item(rkui_item* item, std::string_view name, const char* text) {
    const rkui_binding binding = to_binding(text);
    rkui_item_bind(item, name.data(), name.size(), &binding);
}

void bind_to_item(rkui_item* item, std::string_view name, const bool& value) {
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = RKUI_BINDING_BOOLEAN;
    binding.data = &value;
    rkui_item_bind(item, name.data(), name.size(), &binding);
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
      mission_(std::move(options.mission)), texts_(std::move(options.texts)),
      report_(std::move(options.report)), words_({
                                              .no_trace = texts_.get(sim::Key{"trace.none"}),
                                              .time_left = texts_.get(sim::Key{"trace.left"}),
                                              .stopped = texts_.get(sim::Key{"trace.stopped"}),
                                              .you = texts_.get(sim::Key{"route.you"}),
                                              .restart = texts_.get(sim::Key{"end.restart"}),
                                          }),
      laptop_place_(place_of(mission_.laptop.crossing)), simulation_(mission_, texts_),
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
    const std::string path = assets_folder_ + "ui/shell.html";
    return rkui_model_create(ui(), model_name.data(), model_name.size(), &model_) == RKUI_OK &&
           bind_words() && show_clock() && show_trace() && show_job() && show_end() &&
           bind_flag("connected", connected_) && bind_flag("ended", ended_) &&
           bind_flag("can_restart", can_restart_) && bind_flag("trace_started", trace_started_) &&
           bind_flag("trace_stopped", trace_stopped_) &&
           bind_list("rows", {.user_data = this, .count = count_rows, .bind_item = bind_row}) &&
           bind_list("legs", {.user_data = this, .count = count_legs, .bind_item = bind_leg}) &&
           bind_list("goals", {.user_data = this, .count = count_goals, .bind_item = bind_goal}) &&
           bind_list("end_rows",
                     {.user_data = this, .count = count_end_rows, .bind_item = bind_end_row}) &&
           rkui_document_load(ui(), path.data(), path.size(), &document_) == RKUI_OK;
}

bool Screen::bind(std::string_view name, const rkui_binding& binding) const {
    return rkui_model_bind(ui(), model_, name.data(), name.size(), &binding) == RKUI_OK;
}

bool Screen::bind_text(std::string_view name, const std::string& text) const {
    return bind(name, to_binding(text.c_str()));
}

bool Screen::bind_flag(std::string_view name, const bool& value) const {
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = RKUI_BINDING_BOOLEAN;
    binding.data = &value;
    return bind(name, binding);
}

bool Screen::bind_list(std::string_view name, const rkui_list& list) const {
    rkui_binding binding{};
    binding.struct_size = sizeof(binding);
    binding.type = RKUI_BINDING_LIST;
    binding.list = list;
    return bind(name, binding);
}

bool Screen::bind_words() const {
    return bind_text("name", mission_.laptop.name) &&
           bind_text("address", mission_.laptop.address) &&
           bind_text("no_trace", words_.no_trace) && bind_text("time_left", words_.time_left) &&
           bind_text("stopped", words_.stopped) && bind_text("you", words_.you) &&
           bind_text("you_place", laptop_place_) && bind_text("restart", words_.restart);
}

bool Screen::show_text(std::string_view name, std::string& place, std::string text) const {
    place = std::move(text);
    return bind_text(name, place);
}

bool Screen::show_trace() {
    trace_started_ = trace_.state != sim::TraceState::quiet;
    trace_stopped_ = trace_.state == sim::TraceState::stopped;
    // Rounded up, so that the clock shows 0 only when the trace found the player.
    const auto time_left = std::chrono::ceil<std::chrono::seconds>(trace_.time_left);
    constexpr double all = 100.0;
    connected_ = connection_.has_value();
    const sim::OpenConnection target = connection_.value_or(sim::OpenConnection{});
    route_ = connected_ ? make_route(mission_.laptop.crossing, target.crossing, trace_.way)
                        : std::vector<Leg>{};
    return show_text("trace_clock", trace_clock_, std::format("{:%M:%S}", time_left)) &&
           show_text("trace_done", trace_done_,
                     std::format("width: {:.2f}%", all * trace_.way / sim::full_way)) &&
           show_text("target_name", target_name_, target.name) &&
           show_text("target_address", target_address_, target.address) &&
           show_text("target_place", target_place_, place_of(target.crossing));
}

bool Screen::show_job() const {
    return bind_text("job_title", job_.title) && bind_text("job_text", job_.text);
}

bool Screen::show_end() {
    static const std::string nothing;
    ended_ = end_.has_value();
    can_restart_ = ended_ && end_age_ >= shortest_end;
    return bind_text("end_title", ended_ ? end_->title : nothing);
}

Screen::End Screen::end_of(const sim::Complete& complete) const {
    // The minutes can be more than 59.
    const auto minutes = std::chrono::floor<std::chrono::minutes>(complete.time_used);
    const std::string time =
        std::format("{:02}:{:02}", minutes.count(), (complete.time_used - minutes).count());
    return {
        .title = texts_.get(sim::Key{"end.complete"}),
        .rows =
            {
                texts_.get(sim::Key{"end.time"}, {{.place = "time", .text = time}}),
                complete.trace_started ? texts_.get(sim::Key{"end.trace"})
                                       : texts_.get(sim::Key{"end.no_trace"}),
            },
    };
}

Screen::End Screen::end_of(const sim::Found& found) const {
    End end{
        .title = texts_.get(sim::Key{"end.found"}),
        .rows =
            {
                found.cause == sim::TraceCause::noise ? texts_.get(sim::Key{"end.noise"})
                                                      : texts_.get(sim::Key{"end.too_long"}),
                texts_.get(sim::Key{"end.more_noise"},
                           {{.place = "count", .text = std::to_string(found.more_noise)}}),
            },
    };
    // A mission without a job has no goal.
    if (!found.open_goal.empty()) {
        end.rows.push_back(
            texts_.get(sim::Key{"end.open_goal"}, {{.place = "goal", .text = found.open_goal}}));
    }
    return end;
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
    if (!end_) {
        command_line_.type(text);
    }
}

void Screen::erase() {
    if (!end_) {
        command_line_.erase();
    }
}

void Screen::erase_next() {
    if (!end_) {
        command_line_.erase_next();
    }
}

void Screen::move(command_line::Move move) {
    if (!end_) {
        command_line_.move(move);
    }
}

void Screen::older() {
    if (!end_) {
        command_line_.older();
    }
}

void Screen::newer() {
    if (!end_) {
        command_line_.newer();
    }
}

void Screen::complete() {
    if (end_) {
        return;
    }
    const sim::Completion completion =
        simulation_.complete(command_line_.typed(), command_line_.caret());
    command_line_.complete(completion.start, completion.text, completion.names);
}

void Screen::enter() {
    if (end_) {
        if (end_age_ >= shortest_end) {
            restart();
        }
        return;
    }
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

void Screen::restart() {
    simulation_ = sim::Simulation(mission_, texts_);
    command_line_.start_again();
    end_.reset();
    end_age_ = {};
    rest_ = {};
    read_simulation();
}

void Screen::advance(std::chrono::nanoseconds elapsed) {
    const std::chrono::nanoseconds frame = std::min(elapsed, longest_frame);
    if (end_) {
        end_age_ += frame;
        return;
    }
    rest_ += frame;
    const auto full = std::chrono::floor<std::chrono::milliseconds>(rest_);
    rest_ -= full;
    simulation_.advance(full);
    read_simulation();
}

std::expected<void, std::string> Screen::update(Size size, float delta_time) {
    fill_rows();
    if (!show_clock() || !show_trace() || !show_job() || !show_end()) {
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
    connection_ = reading.connection;
    trace_ = reading.trace;
    job_ = reading.job;
    if (reading.ending) {
        end_ = std::visit([this](const auto& ending) { return end_of(ending); }, *reading.ending);
    }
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
        const bool used = part < row.size();
        bind_to_item(item, std::format("text{}", part), used ? row[part].text.c_str() : "");
        bind_to_item(item, std::format("style{}", part), used ? row[part].style : "");
    }
}

std::uint32_t Screen::count_legs(void* user_data) {
    return static_cast<std::uint32_t>(static_cast<const Screen*>(user_data)->route_.size());
}

void Screen::bind_leg(void* user_data, std::uint32_t index, rkui_item* item) {
    const Leg& leg = static_cast<const Screen*>(user_data)->route_[index];
    bind_to_item(item, "place", leg.place.c_str());
    bind_to_item(item, "red", leg.red.c_str());
}

std::uint32_t Screen::count_goals(void* user_data) {
    return static_cast<std::uint32_t>(static_cast<const Screen*>(user_data)->job_.goals.size());
}

void Screen::bind_goal(void* user_data, std::uint32_t index, rkui_item* item) {
    const sim::GoalReading& goal = static_cast<const Screen*>(user_data)->job_.goals[index];
    bind_to_item(item, "text", goal.text.c_str());
    bind_to_item(item, "done", goal.done);
}

std::uint32_t Screen::count_end_rows(void* user_data) {
    const std::optional<End>& end = static_cast<const Screen*>(user_data)->end_;
    return end ? static_cast<std::uint32_t>(end->rows.size()) : 0;
}

void Screen::bind_end_row(void* user_data, std::uint32_t index, rkui_item* item) {
    // Only an open end screen has rows.
    if (const std::optional<End>& end = static_cast<const Screen*>(user_data)->end_) {
        bind_to_item(item, "text", end->rows[index].c_str());
    }
}

} // namespace no_route_home::screen
