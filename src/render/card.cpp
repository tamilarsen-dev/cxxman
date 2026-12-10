#include "render/card.hpp"

#include "render/parts.hpp"
#include "render/style.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace cxxman::render {

namespace {

using namespace parts;

constexpr std::size_t note_indent = 6;  // a signature note on its own line
constexpr std::size_t comment_gap = 3;  // code to aligned "// comment"
constexpr std::size_t max_index_rows = 8;

// The parts of a card that --std --strict leaves.
struct Parts {
  std::vector<Signature> signatures;
  std::vector<Group> members;
  std::vector<Snippet> examples;
  Hidden hidden;
};

Parts parts_of(const Entry& e, const Options& o) {
  Parts p;
  for (const auto& s : e.signatures)
    if (!p.hidden.hides(s.since, o)) p.signatures.push_back(s);
  for (const auto& g : e.members)
    if (!p.hidden.hides(g.since, o)) p.members.push_back(g);
  for (const auto& x : e.examples)
    if (!p.hidden.hides(x.std, o)) p.examples.push_back(x);
  return p;
}

// "std::vector<T>" for a class whose first signature is "vector<T>".
std::string title_text(const Entry& e) {
  if (e.kind == Kind::Class && !e.signatures.empty()) {
    const std::string_view s = e.signatures.front().text;
    if (s.size() > e.id.size() && s.starts_with(e.id) && s[e.id.size()] == '<')
      return std::string(e.name) + std::string(s.substr(e.id.size()));
  }
  return std::string(e.name);
}

void signatures(Block& out, std::span<const Signature> sigs, const Options& o) {
  std::size_t text_w = 0;
  std::vector<Line> notes;
  for (const auto& s : sigs) {
    text_w = std::max(text_w, display_width(s.text));
    Line n;
    if (s.since != Std::Unknown) n.append(std_badge(to_string(s.since), s.since, o));
    if (!s.note.empty()) {
      if (!n.empty()) n.add(sep(o), Role::Badge);
      n.add(s.note, Role::Note);
    }
    notes.push_back(std::move(n));
  }
  const std::size_t col = indent + text_w + comment_gap;
  const bool aligned = std::ranges::all_of(notes, [&](const Line& n) {
    return n.empty() || col + n.width() <= o.width;
  });
  for (std::size_t i = 0; i < sigs.size(); ++i) {
    Line l = spaces(indent);
    l.add(sigs[i].text, Role::Sig);
    const Line& n = notes[i];
    if (n.empty()) {
      out.push_back(std::move(l));
    } else if (aligned) {
      l.pad_to(col).append(n);
      out.push_back(std::move(l));
    } else {
      out.push_back(std::move(l));
      // Re-split the note so it wraps; the badge part stays one item.
      std::vector<Line> items;
      const auto& s = sigs[i];
      if (s.since != Std::Unknown) {
        Line badge = std_badge(to_string(s.since), s.since, o);
        if (!s.note.empty()) badge.add(" " + std::string(sym(Sym::Dot, o.ascii)), Role::Badge);
        items.push_back(std::move(badge));
      }
      for (auto& w : words(s.note, Role::Note)) items.push_back(std::move(w));
      push(out, flow(spaces(note_indent), items, o.width, note_indent));
    }
  }
}

void members(Block& out, const Catalog& cat, const Entry& e, std::span<const Group> groups,
             const Options& o) {
  std::size_t label_w = 0;
  for (const auto& g : groups) label_w = std::max(label_w, display_width(g.title));
  const std::size_t col = indent + label_w + 2;
  for (const auto& g : groups) {
    Line prefix = spaces(indent);
    prefix.add(g.title).pad_to(col);
    std::vector<Line> items;
    for (std::string_view name : g.names) {
      // A member with its own card is a link: "vector::erase".
      std::string url = card_url(cat, std::string(e.id) + "::" + std::string(name));
      if (url.empty() && name.starts_with("std::")) url = card_url(cat, name);
      items.emplace_back().add(name, url.empty() ? Role::Plain : Role::Link, url);
    }
    Block lines = flow(prefix, items, o.width, col, 2);
    if (g.since != Std::Unknown) {
      const Line badge = std_badge(to_string(g.since), g.since, o);
      if (!put_right(lines.back(), badge, o.width)) {
        Line extra;
        put_right(extra, badge, o.width, 0);
        lines.push_back(std::move(extra));
      }
    }
    push(out, std::move(lines));
  }
}


}  // namespace

namespace parts {

void entry_head(Block& out, const Entry& e, Hidden& hidden, const Options& o, bool summary) {
  Line title;
  title.add(title_text(e), Role::Title, reference_url(e.url)).add("  ");
  title.add("<" + std::string(e.header) + ">", Role::Header, header_url(e.header));
  Line badges;
  if (e.since != Std::Unknown) badges.append(std_badge(to_string(e.since), e.since, o));
  for (auto b : e.badges) {
    const Std s = std_of_badge(b);
    if (hidden.hides(s, o)) continue;
    if (!badges.empty()) badges.add(sep(o), Role::Badge);
    badges.append(std_badge(b, s, o));
  }
  title_block(out, std::move(title), badges, o.width);
  if (summary) push(out, flow(Line{}, words(e.summary), o.width, 0));
}

std::vector<Line> name_items(const Catalog& cat, std::span<const std::string_view> names) {
  std::vector<Line> items;
  for (auto name : names) {
    const std::string url = card_url(cat, name);
    items.emplace_back().add(name, url.empty() ? Role::Plain : Role::Link, url);
  }
  return items;
}

void examples(Block& out, std::span<const Snippet> xs, const Options& o, bool wrap) {
  struct Ex {
    Block code;
    Line comment;
  };
  std::vector<Ex> exs;
  for (const auto& x : xs) {
    Ex ex{code_lines(x.code, o, wrap), {}};
    if (!x.comment.empty()) ex.comment.add("// " + std::string(x.comment), Role::Note);
    if (x.std != Std::Unknown) {
      if (!ex.comment.empty()) ex.comment.add("  ");
      ex.comment.append(std_badge(to_string(x.std), x.std, o));
    }
    exs.push_back(std::move(ex));
  }
  // Comments sit in one column after the first code line, if they all fit.
  std::size_t first_w = 0;
  for (const auto& ex : exs)
    if (!ex.comment.empty()) first_w = std::max(first_w, ex.code.front().width());
  const std::size_t col = first_w + comment_gap;
  const bool aligned = std::ranges::all_of(exs, [&](const Ex& ex) {
    return ex.comment.empty() || col + ex.comment.width() <= o.width;
  });
  for (auto& ex : exs) {
    if (!ex.comment.empty()) {
      if (aligned) {
        ex.code.front().pad_to(col).append(ex.comment);
      } else {
        Line above = spaces(indent);
        above.append(ex.comment);
        out.push_back(std::move(above));
      }
    }
    push(out, std::move(ex.code));
  }
}

std::vector<Line> support_items(const Entry& e, const Options& o) {
  const Support& s = e.support;
  std::vector<Line> items;
  auto item = [&](std::string text) {
    if (!items.empty()) items.back().add(" " + std::string(sym(Sym::Dot, o.ascii)), Role::Badge);
    items.emplace_back().add(text, Role::Badge);
  };
  using P = std::pair<std::string_view, std::string_view>;
  for (auto [label, version] :
       {P{"gcc", s.gcc}, P{"clang", s.clang}, P{"apple clang", s.apple_clang}, P{"msvc", s.msvc}})
    if (!version.empty()) item(std::string(label) + " " + std::string(version));
  if (!s.ftm.empty()) item(std::string(s.ftm));
  return items;
}

std::string display_name(const IndexName& n) {
  const bool macro = n.kind == Kind::Macro ||
                     std::ranges::all_of(n.name, [](char c) {
                       return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
                     });
  return macro ? std::string(n.name) : "std::" + std::string(n.name);
}

void also_line(Block& out, std::span<const std::string_view> also, const Options& o) {
  if (also.empty()) return;
  Line prefix;
  prefix.add("also:", Role::Note);
  std::vector<Line> items;
  for (auto name : also) items.emplace_back().add(name, Role::Note);
  Line lead = prefix;
  lead.add(" ");
  push(out, flow(lead, items, o.width, 6, 2));
}

}  // namespace parts

Std std_of_badge(std::string_view badge) {
  const auto at = badge.rfind("C++");
  if (at == std::string_view::npos) return Std::Unknown;
  return enum_from<Std>(std_names, badge.substr(at, 5)).value_or(Std::Unknown);
}

std::string reference_url(std::string_view path) {
  return std::string(cppreference_base) + std::string(path);
}

std::string header_url(std::string_view header) { return reference_url("header/" + std::string(header)); }

std::string card_url(const Catalog& cat, std::string_view name) {
  const std::int32_t i = card_for(cat, name);
  return i < 0 ? std::string{} : reference_url(cat.entries[static_cast<std::size_t>(i)].url);
}

Block card(const Catalog& cat, const Entry& e, std::span<const std::string_view> also,
           const Options& o) {
  Block out;
  Parts p = parts_of(e, o);
  entry_head(out, e, p.hidden, o, true);

  // Each part marks the page section it stands for (see mark()).
  if (!p.signatures.empty()) {
    blank(out);
    const auto at = out.size();
    signatures(out, p.signatures, o);
    mark(out, at, Section::Synopsis);
  }
  if (!p.members.empty()) {
    blank(out);
    const auto at = out.size();
    members(out, cat, e, p.members, o);
    if (p.signatures.empty()) mark(out, at, Section::Synopsis);
  }
  if (!p.examples.empty()) {
    blank(out);
    const auto at = out.size();
    examples(out, p.examples, o, true);
    mark(out, at, Section::Examples);
  }
  if (!e.gotchas.empty()) {
    blank(out);
    const auto at = out.size();
    gotchas(out, e.gotchas, o);
    mark(out, at, Section::Gotchas);
  }
  hidden_line(out, p.hidden, o);

  blank(out);
  if (!e.complexity.empty()) out.emplace_back().add(e.complexity).starts(Section::Complexity);
  // "gcc 13 · clang 17 · msvc 19.29 · __cpp_lib_format" (PLAN §4.3): shown with
  // --support, or with --std C++20 or later when the card has support data.
  if (auto items = support_items(e, o); items.empty()) {
    if (o.support) out.emplace_back().add("no support data yet", Role::Badge);
  } else if (o.support || (o.std != Std::Unknown && o.std >= Std::Cpp20)) {
    push(out, flow(Line{}, items, o.width, 0));
  }
  Line hint;
  const std::string page = reference_url(e.url);
  hint.add("cxxman " + std::string(e.id), Role::Badge, page);
  if (e.kind == Kind::Class) hint.add("::<member>" + sep(o) + "--web", Role::Badge, page);
  else hint.add(" --web", Role::Badge, page);
  Block footer;
  if (!e.see_also.empty()) {
    Line prefix;
    prefix.add("see: ");
    footer = flow(prefix, name_items(cat, e.see_also), o.width, 5);
  }
  if (footer.empty() || !put_right(footer.back(), hint, o.width, 3)) {
    Line l;
    put_right(l, hint, o.width, 0);
    footer.push_back(std::move(l));
  }
  const auto at = out.size();
  push(out, std::move(footer));
  mark(out, at, Section::See);
  also_line(out, also, o);
  return out;
}

Block examples_only(const Entry& e, const Options& o) {
  Block out;
  Parts p = parts_of(e, o);
  entry_head(out, e, p.hidden, o, false);
  if (!p.examples.empty()) {
    blank(out);
    examples(out, p.examples, o, false);
  }
  hidden_line(out, p.hidden, o);
  return out;
}

Block signatures_only(const Entry& e, const Options& o) {
  Block out;
  Parts p = parts_of(e, o);
  entry_head(out, e, p.hidden, o, false);
  if (!p.signatures.empty()) {
    blank(out);
    signatures(out, p.signatures, o);
  }
  hidden_line(out, p.hidden, o);
  return out;
}

Block brief(const Entry& e, const Options& o) {
  Line l;
  l.add(e.name, Role::Title, reference_url(e.url)).add(" ");
  l.add("<" + std::string(e.header) + ">", Role::Header, header_url(e.header));
  l.add(" " + std::string(sym(Sym::Dash, o.ascii)) + " ");
  const std::size_t room = o.width > l.width() ? o.width - l.width() : 1;
  l.add(truncate(e.summary, room, sym(Sym::Ellipsis, o.ascii)));
  return {l};
}

Block index_brief(const IndexName& n, const Options& o) {
  Line l;
  l.add(display_name(n), Role::Title, reference_url(n.url)).add(" ");
  l.add("<" + std::string(n.header) + ">", Role::Header, header_url(n.header));
  if (!n.decls.empty()) {
    std::string decl;
    for (char c : n.decls.front().text) {
      if (c != '\n') decl += c;
      else if (!decl.empty() && decl.back() != ' ') decl += ' ';
    }
    l.add(" " + std::string(sym(Sym::Dash, o.ascii)) + " ");
    const std::size_t room = o.width > l.width() ? o.width - l.width() : 1;
    l.add(truncate(decl, room, sym(Sym::Ellipsis, o.ascii)), Role::Sig);
  }
  return {l};
}

Block index_only(const Catalog& cat, std::span<const std::int32_t> rows,
                 std::span<const std::string_view> also, const Options& o) {
  Block out;
  if (rows.empty()) return out;
  const IndexName& first = cat.index[static_cast<std::size_t>(rows.front())];
  Line title;
  title.add(display_name(first), Role::Title).add("  ");
  if (rows.size() == 1) {
    title.add("<" + std::string(first.header) + ">", Role::Header, header_url(first.header));
    Line badge;
    if (first.since != Std::Unknown) badge = std_badge(to_string(first.since), first.since, o);
    title_block(out, std::move(title), badge, o.width);
    if (!first.decls.empty()) {  // PLAN §3.4: declarations from data/synopsis/
      Hidden hidden;
      const auto at = out.size();
      declarations(out, first.decls, {}, first.since, hidden, o);
      mark(out, at, Section::Synopsis);
      hidden_line(out, hidden, o);
      blank(out);
    }
    out.emplace_back().add("No card yet. Full reference:");
    out.emplace_back().add(reference_url(first.url));
  } else {
    title.add("in " + std::to_string(rows.size()) + " places", Role::Badge);
    out.push_back(std::move(title));
    out.emplace_back().add("No card yet. Full reference:");
    const std::size_t shown = std::min(rows.size(), max_index_rows);
    std::size_t header_w = 0, url_w = 0;
    for (std::size_t i = 0; i < shown; ++i) {
      const IndexName& n = cat.index[static_cast<std::size_t>(rows[i])];
      header_w = std::max(header_w, n.header.size() + 2);
      url_w = std::max(url_w, display_width(reference_url(n.url)));
    }
    const std::size_t col = indent + header_w + 2;
    const bool columns = col + url_w <= o.width;
    for (std::size_t i = 0; i < shown; ++i) {
      const IndexName& n = cat.index[static_cast<std::size_t>(rows[i])];
      Line l = spaces(indent);
      l.add("<" + std::string(n.header) + ">", Role::Header, header_url(n.header));
      if (columns) {
        l.pad_to(col).add(reference_url(n.url));
        out.push_back(std::move(l));
      } else {
        out.push_back(std::move(l));
        out.push_back(spaces(indent + 2).add(reference_url(n.url)));
      }
    }
    if (rows.size() > shown)
      out.push_back(spaces(indent).add(std::string(sym(Sym::Ellipsis, o.ascii)) + " " +
                                           std::to_string(rows.size() - shown) + " more",
                                       Role::Badge));
  }
  also_line(out, also, o);
  return out;
}

Block not_found(std::string_view input, std::span<const std::string_view> suggestions,
                const Options& o) {
  Block out;
  out.emplace_back().add("cxxman: no entry for '" + std::string(input) + "'");
  if (!suggestions.empty()) {
    std::vector<Line> items;
    for (auto s : suggestions) items.emplace_back().add(s);
    Line prefix;
    prefix.add("  did you mean  ");
    push(out, flow(prefix, items, o.width, 16, 2));
  }
  return out;
}

Block ambiguous(std::string_view input, std::span<const std::string_view> candidates,
                const Options& o) {
  Block out;
  push(out, flow(Line{}, words("cxxman: '" + std::string(input) +
                               "' is a member of several classes; pick one:"),
                 o.width, 2));
  std::vector<Line> items;
  for (auto c : candidates) items.emplace_back().add(c);
  push(out, flow(spaces(indent), items, o.width, indent, 2));
  return out;
}

}  // namespace cxxman::render
