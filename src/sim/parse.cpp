#include "sim/parse.hpp"

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::sim {

namespace {

// These signs do something in a Linux shell, but not in this one. In double
// quotes, they are text.
constexpr std::string_view unknown_signs = "*?[]{}()<>;&$`'\\!#";

} // namespace

std::expected<std::vector<Words>, ParseError> parse(std::string_view line) {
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
        return commands;
    }
    if (commands.size() > 1) {
        return std::unexpected(ParseError{.kind = ParseError::Kind::empty_command});
    }
    return {};
}

} // namespace no_route_home::sim
