#include "render/parts.hpp"

#include "render/highlight.hpp"
#include "render/style.hpp"

#include <algorithm>
#include <utility>

namespace cxxman::render::parts {

std::string sep(const Options& o) { return " " + std::string(sym(Sym::Dot, o.ascii)) + " "; }

void blank(Block& out) {
  if (!out.empty() && !out.back().empty()) out.emplace_back();
}

void push(Block& out, Block lines) {
  for (auto& l : lines) out.push_back(std::move(l));
}

bool newer(Std s, const Options& o) { return o.std != Std::Unknown && s != Std::Unknown && s > o.std; }

Line std_badge(std::string_view text, Std s, const Options& o) {
  Line l;
  if (newer(s, o))
    l.add(std::string(sym(Sym::Newer, o.ascii)) + " " + std::string(text), Role::Newer);
  else
    l.add(text, Role::Badge);
  return l;
}

bool Hidden::hides(Std s, const Options& o) {
  if (!o.strict || !newer(s, o)) return false;
  ++count;
  need = std::min(need, s);  // Unknown sorts last
  return true;
}

void hidden_line(Block& out, const Hidden& h, const Options& o) {
  if (h.count == 0) return;
  const std::string text = std::to_string(h.count) + (h.count == 1 ? " item needs " : " items need ") +
                           std::string(to_string(h.need)) + "+ (hidden by --std " +
                           std::string(to_string(o.std).substr(3)) + " --strict)";
  blank(out);
  push(out, flow(Line{}, words(text, Role::Badge), o.width, 0));
}

void title_block(Block& out, Line title, const Line& badges, std::size_t width) {
  if (badges.empty() || put_right(title, badges, width)) {
    out.push_back(std::move(title));
    return;
  }
  out.push_back(std::move(title));
  Line second;
  put_right(second, badges, width, 0);
  out.push_back(std::move(second));
}

Block code_lines(std::string_view code, const Options& o, bool wrap, std::size_t lead) {
  const auto roles = highlight(code);
  Block out;
  std::size_t start = 0;
  while (start <= code.size()) {
    auto end = code.find('\n', start);
    if (end == std::string_view::npos) end = code.size();
    std::size_t from = start;
    std::size_t col = lead;
    while (true) {
      std::string_view rest = code.substr(from, end - from);
      std::size_t take = rest.size();
      if (wrap && col + display_width(rest) > o.width) {
        const auto avail = o.width > col ? o.width - col : 1;
        const auto space = rest.substr(0, avail + 1).rfind(' ');
        take = space != std::string_view::npos && space > 0 ? space : std::min(avail, rest.size());
      }
      Line l = spaces(col);
      for (std::size_t i = from; i < from + take;) {
        std::size_t j = i;
        while (j < from + take && roles[j] == roles[i]) ++j;
        l.add(code.substr(i, j - i), roles[i]);
        i = j;
      }
      out.push_back(std::move(l));
      from += take;
      while (from < end && code[from] == ' ') ++from;
      if (from >= end) break;
      col = lead + code_hang;
    }
    start = end + 1;
  }
  return out;
}

void gotchas(Block& out, std::span<const Gotcha> gs, const Options& o) {
  for (const auto& g : gs) {
    Line prefix = spaces(indent);
    switch (g.level) {
      case Level::Ub: prefix.add(sym(Sym::Ub, o.ascii), Role::Ub); break;
      case Level::Warn: prefix.add(sym(Sym::Warn, o.ascii), Role::Warn); break;
      case Level::Perf: prefix.add(sym(Sym::Perf, o.ascii), Role::Perf); break;
    }
    prefix.add(" ");
    push(out, flow(prefix, words(g.text), o.width, indent + 2));
  }
}

}  // namespace cxxman::render::parts
