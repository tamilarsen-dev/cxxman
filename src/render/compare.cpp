#include "render/compare.hpp"

#include "render/parts.hpp"
#include "render/style.hpp"

#include <algorithm>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxxman::render {

namespace {

using namespace parts;

struct Box {
  std::string_view h, v, tl, tm, tr, ml, mm, mr, bl, bm, br;
};
constexpr Box unicode_box{"─", "│", "┌", "┬", "┐", "├", "┼", "┤", "└", "┴", "┘"};
constexpr Box ascii_box{"-", "|", "+", "+", "+", "+", "+", "+", "+", "+", "+"};

using Cell = std::vector<Line>;

std::string repeat(std::string_view s, std::size_t n) {
  std::string out;
  for (std::size_t i = 0; i < n; ++i) out += s;
  return out;
}

std::size_t longest_word(std::string_view text) {
  std::size_t best = 0;
  for (const auto& w : words(text)) best = std::max(best, w.width());
  return best;
}

// Widths of the value columns: their natural widths when they fit in `room`;
// otherwise the widest columns shrink to one shared cap, and what is left of
// the room goes to them from the left.
std::vector<std::size_t> fit_columns(const std::vector<std::size_t>& natural, std::size_t room) {
  auto total = [](const std::vector<std::size_t>& v) { return std::accumulate(v.begin(), v.end(), std::size_t{0}); };
  if (total(natural) <= room) return natural;
  std::vector<std::size_t> cols(natural.size());
  std::size_t cap = std::ranges::max(natural);
  for (; cap > 1; --cap) {
    for (std::size_t j = 0; j < natural.size(); ++j) cols[j] = std::min(natural[j], cap);
    if (total(cols) <= room) break;
  }
  std::size_t left = room > total(cols) ? room - total(cols) : 0;
  for (std::size_t j = 0; j < cols.size() && left > 0; ++j)
    if (cols[j] < natural[j]) {
      ++cols[j];
      --left;
    }
  return cols;
}

Cell cell(std::string_view text, std::size_t width, Role role, std::string_view url = {}) {
  Cell out;
  for (const auto& w : wrap(text, width)) out.emplace_back().add(w, role, url);
  return out;
}

// "┌────┬────┐" and its kin, one segment per column.
Line rule(const Box& b, std::string_view left, std::string_view mid, std::string_view right,
          const std::vector<std::size_t>& cols) {
  std::string s(left);
  for (std::size_t i = 0; i < cols.size(); ++i) s += repeat(b.h, cols[i] + 2) + std::string(i + 1 < cols.size() ? mid : right);
  return Line().add(s, Role::Badge);
}

// One table row, as many lines as its tallest cell.
void table_row(Block& out, const Box& b, const std::vector<Cell>& cells, const std::vector<std::size_t>& cols) {
  std::size_t height = 1;
  for (const auto& c : cells) height = std::max(height, c.size());
  for (std::size_t r = 0; r < height; ++r) {
    Line l;
    l.add(b.v, Role::Badge);
    std::size_t at = 1;
    for (std::size_t i = 0; i < cells.size(); ++i) {
      l.add(" ");
      if (r < cells[i].size()) l.append(cells[i][r]);
      at += cols[i] + 2;
      l.pad_to(at).add(b.v, Role::Badge);
      ++at;
    }
    out.push_back(std::move(l));
  }
}

// The box table, or nothing when it does not fit.
std::optional<Block> table(const Catalog& cat, const Compare& c, const Options& o) {
  if (o.width < min_table_width) return std::nullopt;
  const std::size_t n = c.subjects.size();
  std::size_t label_w = 0;
  for (const auto& r : c.rows) label_w = std::max(label_w, display_width(r.label));
  std::vector<std::size_t> natural(n), word(n);
  for (std::size_t j = 0; j < n; ++j) {
    natural[j] = display_width(c.subjects[j]);
    word[j] = longest_word(c.subjects[j]);
    for (const auto& r : c.rows) {
      if (j >= r.values.size()) continue;
      natural[j] = std::max(natural[j], display_width(r.values[j]));
      word[j] = std::max(word[j], longest_word(r.values[j]));
    }
  }
  // │ label │ a │ b │: one border, then a space each side and a border per column.
  const std::size_t used = 1 + (label_w + 3) + 3 * n;
  if (used >= o.width) return std::nullopt;
  const auto cols = fit_columns(natural, o.width - used);
  for (std::size_t j = 0; j < n; ++j)
    if (cols[j] < word[j]) return std::nullopt;

  std::vector<std::size_t> all{label_w};
  all.insert(all.end(), cols.begin(), cols.end());
  const Box& b = o.ascii ? ascii_box : unicode_box;
  Block out;
  out.push_back(rule(b, b.tl, b.tm, b.tr, all));
  std::vector<Cell> head{Cell{}};
  for (std::size_t j = 0; j < n; ++j) head.push_back(cell(c.subjects[j], cols[j], Role::Title, card_url(cat, c.subjects[j])));
  table_row(out, b, head, all);
  out.push_back(rule(b, b.ml, b.mm, b.mr, all));
  for (const auto& r : c.rows) {
    std::vector<Cell> cells{cell(r.label, label_w, Role::Plain)};
    for (std::size_t j = 0; j < n; ++j) cells.push_back(j < r.values.size() ? cell(r.values[j], cols[j], Role::Plain) : Cell{});
    table_row(out, b, cells, all);
  }
  out.push_back(rule(b, b.bl, b.bm, b.br, all));
  return out;
}

// "Order: map — sorted by key; unordered_map — unspecified", one row each.
Block stacked(const Compare& c, const Options& o) {
  Block out;
  for (const auto& r : c.rows) {
    Line prefix;
    prefix.add(std::string(r.label) + ":", Role::Title).add(" ");
    std::vector<Line> items;
    for (std::size_t j = 0; j < c.subjects.size() && j < r.values.size(); ++j) {
      items.emplace_back().add(c.subjects[j]);
      items.emplace_back().add(sym(Sym::Dash, o.ascii), Role::Badge);
      for (auto& w : words(r.values[j])) items.push_back(std::move(w));
      if (j + 1 < c.subjects.size() && j + 1 < r.values.size()) items.back().add(";");
    }
    push(out, flow(prefix, items, o.width, indent));
  }
  return out;
}

}  // namespace

Block compare(const Catalog& cat, const Compare& c, const Options& o) {
  Block out;
  out.emplace_back().add(c.title, Role::Title);
  if (auto t = table(cat, c, o)) {
    push(out, std::move(*t));
  } else {
    blank(out);
    push(out, stacked(c, o));
    blank(out);
  }
  const std::string arrow(sym(Sym::Arrow, o.ascii));
  for (auto v : c.verdicts) {
    Line prefix;
    prefix.add(arrow, Role::Header).add(" ");
    push(out, flow(prefix, words(v), o.width, display_width(arrow) + 1));
  }
  return out;
}

}  // namespace cxxman::render
