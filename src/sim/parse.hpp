// The language of the shell: divides a line into commands and words.
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::sim {

using Words = std::vector<std::string>;

struct ParseError {
    enum class Kind : std::uint8_t { unknown_sign, open_quote, empty_command };
    Kind kind = Kind::unknown_sign;
    // The sign, for `unknown_sign`.
    char sign = '\0';
};

// The commands of a line with | between them. Each one has a word or more. A line
// with only spaces has no command.
[[nodiscard]] std::expected<std::vector<Words>, ParseError> parse(std::string_view line);

// The word at the end of a line that is not finished. It is empty after a space.
struct LastWord {
    // The words before it in the same command.
    Words before;
    bool after_pipe;
    // The number of bytes before it in the line.
    std::size_t start;
    // Without its double quotes.
    std::string text;
    // The second double quote is missing.
    bool in_quotes;
};

// Fails when the command has a sign that the shell does not have.
[[nodiscard]] std::expected<LastWord, ParseError> last_word(std::string_view line);

// Writes a word for a line: in double quotes when it has a space or a sign of the shell.
[[nodiscard]] std::string write_word(std::string_view word);

} // namespace no_route_home::sim
