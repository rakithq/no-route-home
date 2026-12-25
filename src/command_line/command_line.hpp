// The text line that the player edits, and the output lines above it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::command_line {

// A piece of text with one look. The numbers of the styles belong to the caller.
struct Part {
    std::string text;
    int style = 0;
    friend bool operator==(const Part&, const Part&) = default;
};

using Line = std::vector<Part>;

// The size of a part of the screen in characters. Not 0.
struct Size {
    std::size_t columns;
    std::size_t rows;
};

// The styles of the parts that the command line makes itself.
struct Styles {
    // The text that the player types.
    int typed;
    // The cell with the caret.
    int caret;
    // The list of the possible names.
    int names;
};

// Where the caret goes.
enum class Move : std::uint8_t { left, right, start, end };

// The numbers of output lines and of old commands that it keeps.
constexpr std::size_t most_lines = 2000;
constexpr std::size_t most_commands = 200;

// It knows nothing about commands: it gives the typed line to the caller, and
// the caller gives it the output. All text is UTF-8, and one character takes one
// cell of the screen.
//
// The view shows the newest rows, until the player goes to older ones with scroll().
// Then it shows the same rows, also when new output comes. Each function that is a
// key of the player for the line moves the view back to the newest rows.
class CommandLine {
  public:
    // The size is the one of the view.
    CommandLine(Size size, Styles styles) : size_(size), styles_(styles) {}

    void set_prompt(Line prompt);

    // Sets a line that changes and is not a part of the output. It is directly above
    // the prompt. An empty line takes no row.
    void set_progress(Line progress);

    // Adds an output line below the other ones.
    void print(Line line);

    // Removes all output lines. The old commands stay.
    void clear() noexcept;

    // Removes all output lines and the typed text, for a new game. The old commands stay.
    void start_again();

    // Adds text at the caret.
    void type(std::string_view text);

    // Deletes the character before the caret.
    void erase();

    // Deletes the character at the caret.
    void erase_next();

    void move(Move move);

    // Shows the command before this one, with the caret at its end. A change of an old
    // command goes away when the player leaves it, but a new line stays: newer() comes
    // back to it.
    void older();
    void newer();

    // Puts the text in the place of the word that starts at the byte `start` and ends at
    // the caret. `names` are the possible names. When there is more than one, the
    // second call one after the other also lists them. Without names, it changes nothing.
    void complete(std::size_t start, std::string_view text, std::span<const std::string> names);

    // Gives the typed text, and starts a new empty line. The text is then the newest old
    // command, but not when it is only spaces or the same as the one before.
    [[nodiscard]] std::string enter();

    // The text that the player types now.
    [[nodiscard]] const std::string& typed() const noexcept { return typed_; }
    // The number of bytes of the typed text before the caret.
    [[nodiscard]] std::size_t caret() const noexcept { return caret_; }

    // Moves the view to older rows, or to newer ones when `rows` is less than 0. It
    // stops at the oldest and at the newest row.
    void scroll(std::ptrdiff_t rows);
    // The same for full pages. One row of the page before stays in the view.
    void scroll_pages(std::ptrdiff_t pages);
    // Moves the view back to the newest row. Each key for the line does this first.
    void show_newest() noexcept;

    // The rows of the screen: the output, the progress, and then the prompt with the
    // typed text and the caret. A long line continues in the next row.
    [[nodiscard]] std::vector<Line> view() const;

  private:
    struct Output {
        Line line;
        std::size_t rows;
    };

    // Changes the typed text to this one, with the caret at its end.
    void replace_typed(std::string text);
    void print_names(std::span<const std::string> names);

    // The prompt and the typed text, with the caret.
    [[nodiscard]] Line input() const;
    [[nodiscard]] std::size_t rows_of(const Line& line) const;
    // The rows of the progress. An empty one has none.
    [[nodiscard]] std::size_t progress_rows() const;

    // The numbers of rows above the view: the most, the one that shows the newest row
    // and the caret, and the present one.
    [[nodiscard]] std::size_t most_above() const;
    [[nodiscard]] std::size_t newest_top() const;
    [[nodiscard]] std::size_t top() const;
    void set_top(std::size_t top);

    Size size_;
    Styles styles_;
    Line prompt_;
    Line progress_;
    std::string typed_;
    std::size_t caret_ = 0;
    std::deque<Output> output_;
    // The sum of the rows in `output_`.
    std::size_t output_rows_ = 0;
    // The number of rows above the view while the player reads older rows.
    std::optional<std::size_t> top_;

    // The old commands, with the newest one at the end.
    std::deque<std::string> commands_;
    // The number of the old command in the line, or the size of the list for a new line.
    std::size_t shown_command_ = 0;
    // The new line, while an old command is in its place.
    std::string new_line_;
    // The last key was Tab, and there was more than one name.
    bool names_are_next_ = false;
};

} // namespace no_route_home::command_line
