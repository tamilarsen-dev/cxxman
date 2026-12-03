#include "render/recipe.hpp"

#include "render/parts.hpp"

#include <string>
#include <utility>
#include <vector>

namespace cxxman::render {

namespace {

using namespace parts;

constexpr std::size_t code_indent = 4;  // variant code sits under its title

}  // namespace

Block recipe(const Catalog& cat, const Recipe& r, const Options& o) {
  Block out;
  title_block(out, Line().add(r.title, Role::Title), Line().add("recipe", Role::Badge), o.width);
  push(out, flow(Line{}, words(r.summary), o.width, 0));

  Hidden hidden;
  for (const auto& v : r.variants) {
    if (hidden.hides(v.std, o)) continue;
    blank(out);
    Line badge;
    if (v.std != Std::Unknown) badge = std_badge(to_string(v.std), v.std, o);
    title_block(out, spaces(indent).add(v.title, Role::Title), badge, o.width);
    push(out, code_lines(v.code, o, true, code_indent));
  }
  if (!r.gotchas.empty()) {
    blank(out);
    gotchas(out, r.gotchas, o);
  }
  hidden_line(out, hidden, o);

  if (!r.uses.empty()) {
    blank(out);
    std::vector<Line> items;
    for (auto name : r.uses) {
      const std::string url = card_url(cat, name);
      items.emplace_back().add(name, url.empty() ? Role::Plain : Role::Link, url);
    }
    Line prefix;
    prefix.add("uses: ", Role::Note);
    push(out, flow(prefix, items, o.width, 6));
  }
  return out;
}

}  // namespace cxxman::render
