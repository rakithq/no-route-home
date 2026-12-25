#include "sim/texts.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace no_route_home::sim {

namespace {

// Takes the spaces away at both ends. The \r is there when a line ends as on
// Windows.
std::string_view trim(std::string_view text) {
    constexpr std::string_view spaces = " \t\r";
    text.remove_prefix(std::min(text.find_first_not_of(spaces), text.size()));
    return text.substr(0, text.find_last_not_of(spaces) + 1);
}

} // namespace

Texts::Texts(std::string_view file, Report report) : report_(std::move(report)) {
    for (int number = 1; !file.empty(); ++number) {
        const std::size_t end = std::min(file.find('\n'), file.size());
        const std::string_view line = trim(file.substr(0, end));
        file.remove_prefix(std::min(end + 1, file.size()));
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        const std::size_t equals = line.find('=');
        const std::string_view key = trim(line.substr(0, equals));
        if (equals == std::string_view::npos || key.empty()) {
            report_(std::format("text file, line {}: this is not \"key = text\"", number));
        } else if (!texts_.emplace(key, trim(line.substr(equals + 1))).second) {
            report_(std::format("text file, line {}: the key {} comes twice", number, key));
        }
    }
}

std::string Texts::get(Key key, std::initializer_list<Value> values) const {
    return get(key, std::span(values.begin(), values.size()));
}

std::string Texts::get(Key key, std::span<const Value> values) const {
    const auto found = texts_.find(key.name());
    if (found == texts_.end()) {
        report_(std::format("the text file has no text for {}", key.name()));
        return std::string(key.name());
    }
    // This goes one time from left to right, so that a value with braces is not
    // a new place.
    std::string text;
    std::string_view rest = found->second;
    while (!rest.empty()) {
        const std::size_t open = std::min(rest.find('{'), rest.size());
        text += rest.substr(0, open);
        rest.remove_prefix(open);
        const std::size_t close = rest.find('}');
        if (close == std::string_view::npos) {
            text += rest;
            break;
        }
        const std::string_view place = rest.substr(1, close - 1);
        const auto value = std::ranges::find(values, place, &Value::place);
        text += value == values.end() ? rest.substr(0, close + 1) : value->text;
        rest.remove_prefix(close + 1);
    }
    return text;
}

} // namespace no_route_home::sim
