// Pieces shared by the card, recipe and compare layouts.
#pragma once

#include "render/card.hpp"
#include "render/layout.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace cxxman::render::parts {

inline constexpr std::size_t indent = 2;     // signatures, examples, gotchas
inline constexpr std::size_t code_hang = 4;  // extra indent of a wrapped code line

// " · " (" * " in ASCII).
std::string sep(const Options& o);

// An empty line, unless `out` is empty or already ends with one.
void blank(Block& out);
void push(Block& out, Block lines);

// Whether `s` is newer than --std.
bool newer(Std s, const Options& o);

// `text` in badge, or "⚑ text" in newer when `s` is newer than --std.
Line std_badge(std::string_view text, Std s, const Options& o);

// What --strict hides: how many items, and the oldest standard they need.
struct Hidden {
  std::size_t count = 0;
  Std need = Std::Unknown;

  // Counts and returns true when --strict hides an item of standard `s`.
  bool hides(Std s, const Options& o);
};

// "3 items need C++20+ (hidden by --std 17 --strict)", after a blank line.
void hidden_line(Block& out, const Hidden& h, const Options& o);

// Title on the left, badges right-aligned; on a second line if they do not fit.
void title_block(Block& out, Line title, const Line& badges, std::size_t width);

// Code lines, highlighted, starting at column `lead`; with `wrap`, lines
// wider than o.width wrap at a space with code_hang more indent.
Block code_lines(std::string_view code, const Options& o, bool wrap, std::size_t lead = indent);

// One "✗ / ! / ⚡ text" item per gotcha, wrapped under its text.
void gotchas(Block& out, std::span<const Gotcha> gs, const Options& o);

}  // namespace cxxman::render::parts
