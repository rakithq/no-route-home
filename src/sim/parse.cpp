#include "sim/parse.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace no_route_home::sim {

namespace {

// These signs do something in a Linux shell, but not in this one. In double
// quotes, they are text.
constexpr std::string_view unknown_signs = "*?[]{}()<>;$`'\\!#";

// The words of a line that has no | outside double quotes.
std::expected<Words, ParseError> words_of(std::string_view command) {
    std::expected<ParsedLine, ParseError> parsed = parse(command);
    if (!parsed) {
        return std::unexpected(parsed.error());
    }
    // There are no words after &.
    if (parsed->background) {
        return std::unexpected(ParseError{.kind = ParseError::Kind::not_at_end});
    }
    return parsed->commands.empty() ? Words{} : std::move(parsed->commands.front());
}

} // namespace

std::expected<ParsedLine, ParseError> parse(std::string_view line) {
    std::vector<Words> commands{{}};
    // The next text belongs to the last word, for example after a quote.
    bool in_word = false;
    const auto add = [&](std::string_view text) {
        if (!in_word) {
            commands.back().emplace_back();
            in_word = true;
        }
        commands.back().back() += text;
    };
    bool background = false;
    while (!line.empty()) {
        const char first = line.front();
        if (unknown_signs.contains(first)) {
            return std::unexpected(
                ParseError{.kind = ParseError::Kind::unknown_sign, .sign = first});
        }
        std::size_t used = 1;
        if (first == ' ') {
            in_word = false;
        } else if (first == '|') {
            if (commands.back().empty()) {
                return std::unexpected(ParseError{.kind = ParseError::Kind::empty_command});
            }
            commands.emplace_back();
            in_word = false;
        } else if (first == '&') {
            if (line.find_first_not_of(' ', 1) != std::string_view::npos) {
                return std::unexpected(ParseError{.kind = ParseError::Kind::not_at_end});
            }
            background = true;
        } else if (first == '"') {
            const std::size_t end = line.find('"', 1);
            if (end == std::string_view::npos) {
                return std::unexpected(ParseError{.kind = ParseError::Kind::open_quote});
            }
            add(line.substr(1, end - 1));
            used = end + 1;
        } else {
            add(line.substr(0, 1));
        }
        line.remove_prefix(used);
    }
    if (!commands.back().empty()) {
        return ParsedLine{.commands = std::move(commands), .background = background};
    }
    if (commands.size() > 1 || background) {
        return std::unexpected(ParseError{.kind = ParseError::Kind::empty_command});
    }
    return {};
}

std::expected<LastWord, ParseError> last_word(std::string_view line) {
    std::size_t command = 0;
    std::size_t start = 0;
    bool in_quotes = false;
    for (std::size_t place = 0; place < line.size(); ++place) {
        const char sign = line[place];
        if (sign == '"') {
            in_quotes = !in_quotes;
        } else if (!in_quotes && (sign == ' ' || sign == '|')) {
            start = place + 1;
            command = sign == '|' ? start : command;
        }
    }
    std::expected<Words, ParseError> before = words_of(line.substr(command, start - command));
    if (!before) {
        return std::unexpected(before.error());
    }
    const std::expected<Words, ParseError> word =
        words_of(std::string(line.substr(start)) + (in_quotes ? "\"" : ""));
    if (!word) {
        return std::unexpected(word.error());
    }
    return LastWord{
        .before = std::move(*before),
        .after_pipe = command > 0,
        .start = start,
        .text = word->empty() ? "" : word->front(),
        .in_quotes = in_quotes,
    };
}

std::string write_word(std::string_view word) {
    const bool plain = word.find_first_of(unknown_signs) == std::string_view::npos &&
                       word.find_first_of(" |&") == std::string_view::npos;
    return plain ? std::string(word) : "\"" + std::string(word) + "\"";
}

std::optional<std::uint32_t> read_number(std::string_view word) {
    std::uint32_t number = 0;
    const char* const end = std::to_address(word.end());
    const auto [rest, error] = std::from_chars(std::to_address(word.begin()), end, number);
    if (error != std::errc{} || rest != end) {
        return std::nullopt;
    }
    return number;
}

} // namespace no_route_home::sim
