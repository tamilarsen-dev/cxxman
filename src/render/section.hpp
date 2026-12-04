// Page sections (PLAN §3.6), in page order: the names -S takes.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace cxxman::render {

enum class Section : std::uint8_t {
  Synopsis, Description, Params, Returns, Throws, Requires, Invalidates, Complexity,
  Examples, Program, Gotchas, Notes, Support, History, See,
};

inline constexpr std::array<std::string_view, 15> section_names{
    "synopsis", "description", "params",   "returns", "throws",  "requires", "invalidates",
    "complexity", "examples",  "program",  "gotchas", "notes",   "support",  "history",
    "see"};

constexpr std::string_view to_string(Section s) noexcept {
  return section_names[static_cast<std::size_t>(s)];
}

constexpr std::optional<Section> section_from(std::string_view name) noexcept {
  for (std::size_t i = 0; i < section_names.size(); ++i)
    if (section_names[i] == name) return static_cast<Section>(i);
  return std::nullopt;
}

}  // namespace cxxman::render
