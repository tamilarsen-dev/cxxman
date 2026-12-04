#include "render/page.hpp"

#include "render/parts.hpp"
#include "render/style.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace cxxman::render {

namespace {

using namespace parts;

constexpr std::size_t gap = 2;  // name column to text (PARAMETERS, HISTORY)

void heading(Block& out, std::string_view name, const Line& right, const Options& o) {
  blank(out);
  Line l;
  l.add(name, Role::Heading);
  if (!right.empty()) put_right(l, right, o.width);
  out.push_back(std::move(l));
}

void heading(Block& out, std::string_view name, const Options& o) { heading(out, name, Line{}, o); }

// A line of prose, indented and wrapped.
void prose(Block& out, std::string_view text, const Options& o, std::size_t hang = indent) {
  push(out, flow(spaces(indent), words(text), o.width, hang));
}

// Lines of a multi-line string, each wrapped on its own.
void prose_lines(Block& out, std::string_view text, const Options& o) {
  std::size_t start = 0;
  while (start <= text.size()) {
    auto end = text.find('\n', start);
    if (end == std::string_view::npos) end = text.size();
    prose(out, text.substr(start, end - start), o);
    start = end + 1;
  }
}

void items(Block& out, std::string_view name, std::span<const std::string_view> list,
           const Options& o, const Line& right = {}) {
  if (list.empty()) return;
  heading(out, name, right, o);
  for (auto s : list) prose(out, s, o, indent + 2);
}

// "name  text" rows with the text in one column; the text wraps under itself.
void columns(Block& out, const std::vector<std::pair<Line, std::string_view>>& rows,
             const Options& o) {
  std::size_t name_w = 0;
  for (const auto& [name, text] : rows) name_w = std::max(name_w, name.width());
  const std::size_t col = indent + name_w + gap;
  for (const auto& [name, text] : rows) {
    Line prefix = spaces(indent);
    prefix.append(name).pad_to(col);
    push(out, flow(prefix, words(text), o.width, col));
  }
}

// The declarations of a card: those of its id, then of its aliases, from the
// index rows of its header.
std::vector<Decl> decls_of(const Catalog& cat, const Entry& e) {
  std::vector<std::string_view> names{e.id};
  for (auto a : e.aliases) names.push_back(a.starts_with("std::") ? a.substr(5) : a);
  std::vector<Decl> out;
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (std::find(names.begin(), names.begin() + static_cast<std::ptrdiff_t>(i), names[i]) !=
        names.begin() + static_cast<std::ptrdiff_t>(i))
      continue;
    const auto row = std::ranges::find_if(cat.index, [&](const IndexName& n) {
      return n.name == names[i] && n.header == e.header && !n.decls.empty();
    });
    if (row != cat.index.end()) out.insert(out.end(), row->decls.begin(), row->decls.end());
  }
  return out;
}

// `l` without its first `n` columns, which are spaces.
Line drop_lead(const Line& l, std::size_t n) {
  Line out;
  for (const auto& s : l.spans()) {
    const std::size_t cut = std::min(n, s.text.size());
    n -= cut;
    out.add(std::string_view(s.text).substr(cut), s.role, s.url);
  }
  return out;
}

// One SYNOPSIS item: "(n) " and code lines, a badge line on the right.
void synopsis_item(Block& out, std::string_view label, std::size_t label_w,
                   std::string_view code, const Line& badges, const Options& o) {
  const std::size_t lead = indent + label_w;
  Block lines = code_lines(code, o, true, lead);
  Line first = spaces(indent);
  if (!label.empty()) first.add(label, Role::Badge);
  first.pad_to(lead).append(drop_lead(lines.front(), lead));
  lines.front() = std::move(first);
  if (!badges.empty() && !put_right(lines.front(), badges, o.width)) {
    Line extra;
    put_right(extra, badges, o.width, 0);
    lines.push_back(std::move(extra));
  }
  push(out, std::move(lines));
}

std::string label_of(std::size_t i, std::size_t count) {
  return count < 2 ? std::string{} : "(" + std::to_string(i + 1) + ")";
}

std::size_t label_width(std::size_t count) {
  return count < 2 ? 0 : label_of(count - 1, count).size() + 1;
}

// The SYNOPSIS body of a card: declarations when there are any, else the
// card's signatures. Numbers stay the same when --strict hides an item.
void synopsis(Block& out, const Catalog& cat, const Entry& e, Hidden& hidden, const Options& o) {
  push(out, code_lines("#include <" + std::string(e.header) + ">", o, false));
  if (const auto decls = decls_of(cat, e); !decls.empty()) {
    declarations(out, decls, e.badges, e.since, hidden, o);
    return;
  }
  const std::size_t w = label_width(e.signatures.size());
  for (std::size_t i = 0; i < e.signatures.size(); ++i) {
    const Signature& s = e.signatures[i];
    if (hidden.hides(s.since, o)) continue;
    Line badge;
    if (s.since != Std::Unknown) badge = std_badge(to_string(s.since), s.since, o);
    synopsis_item(out, label_of(i, e.signatures.size()), w, s.text, badge, o);
  }
}

void history(Block& out, std::span<const HistoryRow> rows, Hidden& hidden, const Options& o) {
  std::vector<std::pair<Line, std::string_view>> shown;
  for (const auto& h : rows)
    if (!hidden.hides(h.std, o)) shown.emplace_back(std_badge(to_string(h.std), h.std, o), h.text);
  if (shown.empty()) return;
  heading(out, "HISTORY", o);
  columns(out, shown, o);
}

void program(Block& out, const Program& p, Hidden& hidden, const Options& o) {
  if (p.code.empty() || hidden.hides(p.std, o)) return;
  Line right;
  if (p.std != Std::Unknown) right.append(std_badge(to_string(p.std), p.std, o)).add(sep(o), Role::Badge);
  right.add("runs in CI" + sep(o) + "3 compilers", Role::Badge);
  heading(out, "EXAMPLE PROGRAM", right, o);
  push(out, code_lines(p.code, o, true, indent));
  std::string_view output = p.output;
  if (output.ends_with('\n')) output.remove_suffix(1);
  Line label = spaces(indent);
  label.add("output:", Role::Note);
  if (output.find('\n') == std::string_view::npos) {
    out.push_back(label.add("  ").add(output));
    return;
  }
  out.push_back(std::move(label));
  std::size_t start = 0;
  while (start <= output.size()) {
    auto end = output.find('\n', start);
    if (end == std::string_view::npos) end = output.size();
    out.push_back(spaces(indent + 2).add(output.substr(start, end - start)));
    start = end + 1;
  }
}

// SEE ALSO with the --web hint at the right of its last line.
void see_also(Block& out, const Catalog& cat, const Entry& e, const Options& o) {
  Line hint;
  hint.add("cxxman " + std::string(e.id) + " --web", Role::Badge, reference_url(e.url));
  Block lines;
  if (!e.see_also.empty()) {
    heading(out, "SEE ALSO", o);
    lines = flow(spaces(indent), name_items(cat, e.see_also), o.width, indent);
  } else {
    blank(out);
  }
  if (lines.empty() || !put_right(lines.back(), hint, o.width, 3)) {
    Line l;
    put_right(l, hint, o.width, 0);
    lines.push_back(std::move(l));
  }
  push(out, std::move(lines));
}

}  // namespace

namespace parts {

void declarations(Block& out, std::span<const Decl> decls, std::span<const std::string_view> badges,
                  Std base, Hidden& hidden, const Options& o) {
  const std::size_t w = label_width(decls.size());
  for (std::size_t i = 0; i < decls.size(); ++i) {
    const Decl& d = decls[i];
    if (hidden.hides(d.since, o)) continue;
    // The standard when it is newer than the entry; attrs the card does not show.
    Line right;
    auto add = [&](Line item) {
      if (!right.empty()) right.add(sep(o), Role::Badge);
      right.append(item);
    };
    if (d.since != Std::Unknown && (base == Std::Unknown || d.since > base))
      add(std_badge(to_string(d.since), d.since, o));
    for (auto a : d.attrs)
      if (std::ranges::find(badges, a) == badges.end()) add(std_badge(a, std_of_badge(a), o));
    if (d.removed != Std::Unknown)
      add(Line().add("removed " + std::string(to_string(d.removed)), Role::Badge));
    synopsis_item(out, label_of(i, decls.size()), w, d.text, right, o);
  }
}

}  // namespace parts

Block page(const Catalog& cat, const Entry& e, std::span<const std::string_view> also,
           const Options& o) {
  Block out;
  Hidden hidden;
  entry_head(out, e, hidden, o, true);
  const Page& p = e.page;

  heading(out, "SYNOPSIS", o);
  synopsis(out, cat, e, hidden, o);
  if (!p.description.empty()) {
    heading(out, "DESCRIPTION", o);
    prose_lines(out, p.description, o);
  }
  if (!p.params.empty()) {
    heading(out, "PARAMETERS", o);
    std::vector<std::pair<Line, std::string_view>> rows;
    for (const auto& x : p.params) rows.emplace_back(Line().add(x.name, Role::Sig), x.text);
    columns(out, rows, o);
  }
  items(out, "RETURN VALUE", p.returns, o);
  items(out, "EXCEPTIONS", p.throws, o);
  items(out, "PRECONDITIONS", p.preconditions, o, Line().add("broken = undefined", Role::Badge));
  if (!p.invalidates.empty()) {
    heading(out, "INVALIDATION", o);
    prose_lines(out, p.invalidates, o);
  }
  if (!e.complexity.empty()) {
    heading(out, "COMPLEXITY", o);
    prose(out, e.complexity, o);
  }
  std::vector<Snippet> xs;
  for (const auto& x : e.examples)
    if (!hidden.hides(x.std, o)) xs.push_back(x);
  if (!xs.empty()) {
    heading(out, "EXAMPLES", o);
    examples(out, xs, o, true);
  }
  program(out, e.program, hidden, o);
  if (!e.gotchas.empty()) {
    heading(out, "GOTCHAS", o);
    gotchas(out, e.gotchas, o);
  }
  items(out, "NOTES", p.notes, o);
  if (auto support = support_items(e, o); !support.empty()) {
    heading(out, "SUPPORT", o);
    push(out, flow(spaces(indent), support, o.width, indent));
  }
  history(out, p.history, hidden, o);
  hidden_line(out, hidden, o);
  see_also(out, cat, e, o);
  also_line(out, also, o);
  return out;
}

Block index_page(const Catalog& cat, std::span<const std::int32_t> rows,
                 std::span<const std::string_view> also, const Options& o) {
  if (rows.size() != 1) return index_only(cat, rows, also, o);
  const IndexName& n = cat.index[static_cast<std::size_t>(rows.front())];
  Block out;
  Line title;
  title.add(display_name(n), Role::Title).add("  ");
  title.add("<" + std::string(n.header) + ">", Role::Header, header_url(n.header));
  Line badge;
  if (n.since != Std::Unknown) badge = std_badge(to_string(n.since), n.since, o);
  title_block(out, std::move(title), badge, o.width);

  Hidden hidden;
  heading(out, "SYNOPSIS", o);
  push(out, code_lines("#include <" + std::string(n.header) + ">", o, false));
  declarations(out, n.decls, {}, n.since, hidden, o);
  hidden_line(out, hidden, o);
  blank(out);
  push(out, flow(Line{}, words("No page yet. Full reference: " + reference_url(n.url)), o.width, 0));
  also_line(out, also, o);
  return out;
}

}  // namespace cxxman::render
