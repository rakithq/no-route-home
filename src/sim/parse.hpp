// The language of the shell: divides a line into commands and words.
#pragma once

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

} // namespace no_route_home::sim
