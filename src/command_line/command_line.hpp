// The text line that the player edits, and the output lines above it.
#pragma once

#include <cstddef>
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

// The size of a part of the screen in characters.
struct Size {
    std::size_t columns;
    std::size_t rows;
};

// It knows nothing about commands: it gives the typed line to the caller, and
// the caller gives it the output. All text is UTF-8, and one character takes one
// cell of the screen.
class CommandLine {
  public:
    // The text that the player types gets the style `typed_style`.
    explicit CommandLine(int typed_style) : typed_style_(typed_style) {}

    void set_prompt(Line prompt);

    // Adds an output line below the other ones.
    void print(Line line);

    // Removes all output lines.
    void clear() noexcept;

    // Adds text at the caret.
    void type(std::string_view text);

    // Deletes the character before the caret.
    void erase();

    // Gives the typed text, and starts a new empty line.
    [[nodiscard]] std::string enter();

    // The newest rows of a screen with this size: the output, and then the prompt
    // with the typed text. A long line continues in the next row. The caret is
    // directly after the last row, and always has a free cell there. The size
    // is not 0.
    [[nodiscard]] std::vector<Line> view(Size size) const;

  private:
    int typed_style_;
    Line prompt_;
    std::string typed_;
    std::vector<Line> output_;
};

} // namespace no_route_home::command_line
