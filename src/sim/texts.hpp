// The words for the player, in one language.
#pragma once

#include <functional>
#include <initializer_list>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace no_route_home::sim {

// The name of a text. Write each one as Key{"group.name"} at the place that
// uses it: a test searches the code for this form, and finds each key that has
// no text and each text that has no use.
class Key {
  public:
    explicit constexpr Key(std::string_view name) noexcept : name_(name) {}
    [[nodiscard]] constexpr std::string_view name() const noexcept { return name_; }

  private:
    std::string_view name_;
};

// A text file has one text in each line, as "key = text". A line that starts
// with # is a comment. A name in braces, for example {file}, is a place for a
// value.
class Texts {
  public:
    using Report = std::function<void(std::string_view)>;

    struct Value {
        std::string_view place;
        std::string_view text;
    };

    // Reads the content of a text file. `report` gets each line that is wrong, and
    // later each key that has no text.
    Texts(std::string_view file, Report report);

    // The text with the values in their places. A key with no text gives the
    // name of the key.
    [[nodiscard]] std::string get(Key key, std::initializer_list<Value> values = {}) const;
    [[nodiscard]] std::string get(Key key, std::span<const Value> values) const;

  private:
    Report report_;
    std::map<std::string, std::string, std::less<>> texts_;
};

} // namespace no_route_home::sim
