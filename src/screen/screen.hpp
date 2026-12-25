// What the player sees and types: this connects the simulation and the command line
// to the UI.
#pragma once

#include "command_line/command_line.hpp"
#include "rakit_ui.h"
#include "screen/route.hpp"
#include "sim/mission.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::screen {

struct ScreenOptions {
    // The folder of the assets (UTF-8), with a slash at the end.
    std::string assets_folder;
    // Makes the textures of the UI. All zero: the UI has no textures, for a test
    // that draws nothing.
    rkui_texture_interface textures{};
    sim::Mission mission;
    sim::Texts texts;
    // Gets each problem that does not stop the game, for example a warning about
    // a style sheet.
    std::function<void(std::string_view)> report;
};

// The size of a picture in pixels.
struct Size {
    float width;
    float height;
};

// It has no window: the app gives it the keys and the size, and draws the UI.
class Screen {
  public:
    // Loads the UI documents. The error is a message for the player.
    [[nodiscard]] static std::expected<std::unique_ptr<Screen>, std::string>
    create(ScreenOptions options);

    ~Screen() = default;
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;
    Screen(Screen&&) = delete;
    Screen& operator=(Screen&&) = delete;

    // The player typed this text (UTF-8).
    void type(std::string_view text);
    // The player pressed Backspace.
    void erase();
    // The player pressed Delete.
    void erase_next();
    // The player pressed an arrow key to the left or right, Home or End.
    void move(command_line::Move move);
    // The player pressed Up or Down: shows an old command.
    void older();
    void newer();
    // The player pressed Tab: completes the word before the caret. A second Tab lists the
    // possible names.
    void complete();
    // The player pressed Enter. While a slow command runs, this only shows the newest row,
    // and the typed text stays. On an end screen, it starts the mission again, but only one
    // second after the end screen opens. Then a player who still types does not close it.
    // The other keys for the line do nothing there.
    void enter();
    // The player pressed Ctrl+C: stops the slow command.
    void stop();
    // Moves the view of the shell by this number of rows or pages: to older ones, or to
    // newer ones when it is less than 0.
    void scroll(std::ptrdiff_t rows);
    void scroll_pages(std::ptrdiff_t pages);

    // Moves the game forward by the time of one frame, at most by 250 ms. A longer time
    // is not the time of a frame: the computer was in sleep mode, or the system gave the
    // program no time while the player moved the window.
    void advance(std::chrono::nanoseconds elapsed);

    // Makes the next frame for a window of this size. The error is a message for
    // the player.
    [[nodiscard]] std::expected<void, std::string> update(Size size, float delta_time);

    // Gives the draw list.
    [[nodiscard]] rkui_context* ui() const noexcept { return ui_.get(); }
    [[nodiscard]] rkui_document document() const noexcept { return document_; }

  private:
    struct Destroy {
        void operator()(rkui_context* context) const noexcept { rkui_context_destroy(context); }
    };
    // A part of a row, as the UI reads it.
    struct Cell {
        std::string text;
        const char* style = "";
    };
    using Row = std::vector<Cell>;
    struct Words {
        std::string no_trace;
        std::string time_left;
        std::string stopped;
        std::string you;
        std::string restart;
    };
    // The end screen.
    struct End {
        std::string title;
        std::vector<std::string> rows;
    };

    explicit Screen(ScreenOptions options);

    [[nodiscard]] bool create_ui();
    [[nodiscard]] bool load_document();
    // Gives the text to the model. The UI reads it from here until the next call.
    [[nodiscard]] bool bind_text(std::string_view name, const std::string& text) const;
    [[nodiscard]] bool bind(std::string_view name, const rkui_binding& binding) const;
    [[nodiscard]] bool bind_flag(std::string_view name, const bool& value) const;
    [[nodiscard]] bool bind_list(std::string_view name, const rkui_list& list) const;
    // The words that never change.
    [[nodiscard]] bool bind_words() const;
    // Changes the text that the UI reads from `place`.
    [[nodiscard]] bool show_text(std::string_view name, std::string& place, std::string text) const;
    // Changes the clock in the top bar when a new minute starts.
    [[nodiscard]] bool show_clock();
    // Changes the panel of the trace, and the route on the city.
    [[nodiscard]] bool show_trace();
    [[nodiscard]] bool show_job() const;
    [[nodiscard]] bool show_end();
    // The words for the end of the mission.
    [[nodiscard]] End end_of(const sim::Complete& complete) const;
    [[nodiscard]] End end_of(const sim::Found& found) const;
    void restart();
    void read_simulation();
    void fill_rows();
    [[nodiscard]] std::unexpected<std::string> missing_file_error() const;

    // The user data of each callback is the screen.
    static rkui_result load_file(void* user_data, const char* path, std::size_t path_length,
                                 const void** out_data, std::size_t* out_size);
    static void release_file(void* user_data, const void* data, std::size_t size);
    static void report_diagnostic(void* user_data, const rkui_diagnostic* diagnostic);
    static std::uint32_t count_rows(void* user_data);
    static void bind_row(void* user_data, std::uint32_t index, rkui_item* item);
    static std::uint32_t count_legs(void* user_data);
    static void bind_leg(void* user_data, std::uint32_t index, rkui_item* item);
    static std::uint32_t count_goals(void* user_data);
    static void bind_goal(void* user_data, std::uint32_t index, rkui_item* item);
    static std::uint32_t count_end_rows(void* user_data);
    static void bind_end_row(void* user_data, std::uint32_t index, rkui_item* item);

    std::string assets_folder_;
    rkui_texture_interface textures_;
    // A restart needs the mission again.
    sim::Mission mission_;
    sim::Texts texts_;
    std::function<void(std::string_view)> report_;
    // The UI reads these from here.
    std::string clock_;
    Words words_;
    bool connected_ = false;
    std::string laptop_place_;
    std::string target_name_;
    std::string target_address_;
    std::string target_place_;
    std::vector<Leg> route_;
    bool trace_started_ = false;
    bool trace_stopped_ = false;
    std::string trace_clock_;
    std::string trace_done_;
    sim::JobReading job_;
    std::optional<End> end_;
    bool ended_ = false;
    bool can_restart_ = false;
    sim::Simulation simulation_;
    command_line::CommandLine command_line_;
    std::chrono::local_seconds now_;
    std::optional<sim::OpenConnection> connection_;
    sim::TraceReading trace_;
    // The clock in the top bar shows this time.
    std::optional<std::chrono::local_time<std::chrono::minutes>> shown_minute_;
    // A slow command runs.
    bool busy_ = false;
    // The time since the end screen opened.
    std::chrono::nanoseconds end_age_{0};
    // The time that is not a full millisecond yet.
    std::chrono::nanoseconds rest_{0};
    std::vector<Row> rows_;
    rkui_file_interface files_{};
    // A file that the UI did not get.
    std::string missing_file_;
    std::unique_ptr<rkui_context, Destroy> ui_;
    rkui_model model_ = 0;
    rkui_document document_ = 0;
};

} // namespace no_route_home::screen
