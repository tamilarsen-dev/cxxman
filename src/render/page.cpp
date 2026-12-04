#include "render/page.hpp"

#include "render/parts.hpp"
#include "render/style.hpp"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace cxxman::render {

namespace {

using namespace parts;

constexpr std::size_t gap = 2;  // name column to text (PARAMETERS, HISTORY)

// One section of a page: its heading and body. An empty body means the item
// does not have the section (or --strict hid all of it; `hidden` says so).
struct Part {
  Section section = Section::Synopsis;
  std::string_view heading{};  // empty: no heading line (SEE ALSO with only the hint)
  Line right{};                // at the right of the heading
  Block body{};
  Hidden hidden{};
  bool real = true;  // false: shown on the page, but not a section -S can ask for
};

void merge(Hidden& to, const Hidden& from) {
  to.count += from.count;
  to.need = std::min(to.need, from.need);
}

void heading(Block& out, std::string_view name, const Line& right, const Options& o) {
  blank(out);
  Line l;
  l.add(name, Role::Heading);
  if (!right.empty()) put_right(l, right, o.width);
  out.push_back(std::move(l));
}

// A line of prose, indented and wrapped.
void prose(Block& out, std::string_view text, const Options& o, std::size_t hang = indent) {
  push(out, flow(spaces(indent), words(text), o.width, hang));
}

// Lines of a multi-line string, each wrapped on its own.
void prose_lines(Block& out, std::string_view text, const Options& o) {
  if (text.empty()) return;
  std::size_t start = 0;
  while (start <= text.size()) {
    auto end = text.find('\n', start);
    if (end == std::string_view::npos) end = text.size();
    prose(out, text.substr(start, end - start), o);
    start = end + 1;
  }
}

void items(Block& out, std::span<const std::string_view> list, const Options& o) {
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

Part synopsis(const Catalog& cat, const Entry& e, const Options& o) {
  Part p{.section = Section::Synopsis, .heading = "SYNOPSIS"};
  push(p.body, code_lines("#include <" + std::string(e.header) + ">", o, false));
  if (const auto decls = decls_of(cat, e); !decls.empty()) {
    declarations(p.body, decls, e.badges, e.since, p.hidden, o);
    return p;
  }
  // The card's signatures. Numbers stay the same when --strict hides one.
  const std::size_t w = label_width(e.signatures.size());
  for (std::size_t i = 0; i < e.signatures.size(); ++i) {
    const Signature& s = e.signatures[i];
    if (p.hidden.hides(s.since, o)) continue;
    Line badge;
    if (s.since != Std::Unknown) badge = std_badge(to_string(s.since), s.since, o);
    synopsis_item(p.body, label_of(i, e.signatures.size()), w, s.text, badge, o);
  }
  return p;
}

Part program(const Program& prog, const Options& o) {
  Part p{.section = Section::Program, .heading = "EXAMPLE PROGRAM"};
  if (prog.code.empty() || p.hidden.hides(prog.std, o)) return p;
  if (prog.std != Std::Unknown)
    p.right.append(std_badge(to_string(prog.std), prog.std, o)).add(sep(o), Role::Badge);
  p.right.add("runs in CI" + sep(o) + "3 compilers", Role::Badge);
  push(p.body, code_lines(prog.code, o, true, indent));
  std::string_view output = prog.output;
  if (output.ends_with('\n')) output.remove_suffix(1);
  Line label = spaces(indent);
  label.add("output:", Role::Note);
  if (output.find('\n') == std::string_view::npos) {
    p.body.push_back(label.add("  ").add(output));
    return p;
  }
  p.body.push_back(std::move(label));
  std::size_t start = 0;
  while (start <= output.size()) {
    auto end = output.find('\n', start);
    if (end == std::string_view::npos) end = output.size();
    p.body.push_back(spaces(indent + 2).add(output.substr(start, end - start)));
    start = end + 1;
  }
  return p;
}

// SEE ALSO with the --web hint at the right of its last line; without
// see-also names, only the hint (and no heading).
Part see_also(const Catalog& cat, const Entry& e, const Options& o) {
  Part p{.section = Section::See, .heading = "SEE ALSO"};
  Line hint;
  hint.add("cxxman " + std::string(e.id) + " --web", Role::Badge, reference_url(e.url));
  if (!e.see_also.empty()) {
    p.body = flow(spaces(indent), name_items(cat, e.see_also), o.width, indent);
  } else {
    p.heading = {};
    p.real = false;
  }
  if (p.body.empty() || !put_right(p.body.back(), hint, o.width, 3)) {
    Line l;
    put_right(l, hint, o.width, 0);
    p.body.push_back(std::move(l));
  }
  return p;
}

// Every section of a card's page, in page order.
std::vector<Part> card_parts(const Catalog& cat, const Entry& e, const Options& o) {
  const Page& pg = e.page;
  std::vector<Part> out;
  auto part = [&](Section s, std::string_view heading) -> Part& {
    return out.emplace_back(Part{.section = s, .heading = heading});
  };
  auto list = [&](Section s, std::string_view heading, std::span<const std::string_view> v) -> Part& {
    Part& p = part(s, heading);
    items(p.body, v, o);
    return p;
  };

  out.push_back(synopsis(cat, e, o));
  prose_lines(part(Section::Description, "DESCRIPTION").body, pg.description, o);
  {
    std::vector<std::pair<Line, std::string_view>> rows;
    for (const auto& x : pg.params) rows.emplace_back(Line().add(x.name, Role::Sig), x.text);
    columns(part(Section::Params, "PARAMETERS").body, rows, o);
  }
  list(Section::Returns, "RETURN VALUE", pg.returns);
  list(Section::Throws, "EXCEPTIONS", pg.throws);
  list(Section::Requires, "PRECONDITIONS", pg.preconditions).right.add("broken = undefined", Role::Badge);
  prose_lines(part(Section::Invalidates, "INVALIDATION").body, pg.invalidates, o);
  if (!e.complexity.empty()) prose(part(Section::Complexity, "COMPLEXITY").body, e.complexity, o);
  {
    Part& p = part(Section::Examples, "EXAMPLES");
    std::vector<Snippet> xs;
    for (const auto& x : e.examples)
      if (!p.hidden.hides(x.std, o)) xs.push_back(x);
    if (!xs.empty()) examples(p.body, xs, o, true);
  }
  out.push_back(program(e.program, o));
  gotchas(part(Section::Gotchas, "GOTCHAS").body, e.gotchas, o);
  list(Section::Notes, "NOTES", pg.notes);
  if (auto support = support_items(e, o); !support.empty())
    push(part(Section::Support, "SUPPORT").body, flow(spaces(indent), support, o.width, indent));
  {
    Part& p = part(Section::History, "HISTORY");
    std::vector<std::pair<Line, std::string_view>> rows;
    for (const auto& h : pg.history)
      if (!p.hidden.hides(h.std, o)) rows.emplace_back(std_badge(to_string(h.std), h.std, o), h.text);
    columns(p.body, rows, o);
  }
  out.push_back(see_also(cat, e, o));
  return out;
}

// A name without a card has only SYNOPSIS: the #include and its declarations.
std::vector<Part> index_parts(const IndexName& n, const Options& o) {
  Part p{.section = Section::Synopsis, .heading = "SYNOPSIS"};
  push(p.body, code_lines("#include <" + std::string(n.header) + ">", o, false));
  declarations(p.body, n.decls, {}, n.since, p.hidden, o);
  std::vector<Part> out;
  out.push_back(std::move(p));
  return out;
}

// Headings and bodies of the parts that have one; the --strict line goes
// before SEE ALSO (or at the end).
void sections_body(Block& out, std::vector<Part>& parts, Hidden& hidden, const Options& o) {
  bool hidden_shown = false;
  for (auto& p : parts) {
    merge(hidden, p.hidden);
    if (p.body.empty()) continue;
    if (p.section == Section::See) {
      hidden_line(out, hidden, o);
      hidden_shown = true;
    }
    if (p.heading.empty())
      blank(out);
    else
      heading(out, p.heading, p.right, o);
    push(out, std::move(p.body));
  }
  if (!hidden_shown) hidden_line(out, hidden, o);
}

// -S: the asked-for sections that are there, in page order. One section gets
// a one-line title ("std::sort — returns"); several get the page's head.
Block select(std::vector<Part> all, std::span<const Section> want, std::string_view name,
             const std::function<void(Block&, Hidden&)>& head, std::vector<Section>& missing,
             const Options& o) {
  std::vector<Part> chosen;
  for (auto& p : all) {
    if (std::ranges::find(want, p.section) == want.end()) continue;
    if (p.body.empty() || !p.real)
      missing.push_back(p.section);
    else
      chosen.push_back(std::move(p));
  }
  for (Section s : want)  // sections a page never has for this item
    if (std::ranges::none_of(all, [&](const Part& p) { return p.section == s; })) missing.push_back(s);
  std::ranges::sort(missing);
  missing.erase(std::unique(missing.begin(), missing.end()), missing.end());

  Block out;
  if (chosen.empty()) return out;
  Hidden hidden;
  if (want.size() == 1) {
    Part& p = chosen.front();
    out.push_back(Line()
                      .add(name, Role::Title)
                      .add(" " + std::string(sym(Sym::Dash, o.ascii)) + " ")
                      .add(to_string(p.section), Role::Heading));
    push(out, std::move(p.body));
    hidden_line(out, p.hidden, o);
    return out;
  }
  head(out, hidden);
  sections_body(out, chosen, hidden, o);
  return out;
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
  auto parts = card_parts(cat, e, o);
  sections_body(out, parts, hidden, o);
  also_line(out, also, o);
  return out;
}

namespace {

Line index_title(const IndexName& n, const Options& o, Line& badge) {
  Line title;
  title.add(display_name(n), Role::Title).add("  ");
  title.add("<" + std::string(n.header) + ">", Role::Header, header_url(n.header));
  if (n.since != Std::Unknown) badge = std_badge(to_string(n.since), n.since, o);
  return title;
}

}  // namespace

Block index_page(const Catalog& cat, std::span<const std::int32_t> rows,
                 std::span<const std::string_view> also, const Options& o) {
  if (rows.size() != 1) return index_only(cat, rows, also, o);
  const IndexName& n = cat.index[static_cast<std::size_t>(rows.front())];
  Block out;
  Line badge;
  Line title = index_title(n, o, badge);
  title_block(out, std::move(title), badge, o.width);
  Hidden hidden;
  auto parts = index_parts(n, o);
  sections_body(out, parts, hidden, o);
  blank(out);
  push(out, flow(Line{}, words("No page yet. Full reference: " + reference_url(n.url)), o.width, 0));
  also_line(out, also, o);
  return out;
}

Block sections(const Catalog& cat, const Entry& e, std::span<const Section> want,
               std::vector<Section>& missing, const Options& o) {
  return select(
      card_parts(cat, e, o), want, e.name,
      [&](Block& out, Hidden& hidden) { entry_head(out, e, hidden, o, true); }, missing, o);
}

Block index_sections(const IndexName& n, std::span<const Section> want,
                     std::vector<Section>& missing, const Options& o) {
  const std::string name = display_name(n);
  return select(
      index_parts(n, o), want, name,
      [&](Block& out, Hidden&) {
        Line badge;
        Line title = index_title(n, o, badge);
        title_block(out, std::move(title), badge, o.width);
      },
      missing, o);
}

}  // namespace cxxman::render
