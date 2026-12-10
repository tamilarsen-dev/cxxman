#include "app/app.hpp"

#include "app/completions.hpp"
#include "app/config.hpp"
#include "app/options.hpp"
#include "render/card.hpp"
#include "render/compare.hpp"
#include "render/json.hpp"
#include "render/lists.hpp"
#include "render/page.hpp"
#include "update/update.hpp"
#include "render/parts.hpp"
#include "render/recipe.hpp"
#include "search/fuzzy.hpp"
#include "search/search.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>

#ifndef CXXMAN_VERSION
#define CXXMAN_VERSION "0.0.0-unknown"
#endif

namespace cxxman::app {

namespace {

constexpr std::size_t min_width = 60, max_width = 100, fallback_width = 80;

constexpr std::string_view usage_text =
    "usage: cxxman [options] <name>\n"
    "try 'cxxman sort' or 'cxxman --help'\n";

// Every v1 command (PLAN §3), grouped; at most 40 lines. Commands of later
// milestones are listed and say "not available yet" until they land.
constexpr std::string_view help_text =
    "cxxman - C++ standard library reference cards\n"
    "\n"
    "usage: cxxman [options] <name>     a card: sort, vector::erase, std::optional\n"
    "       cxxman                      the interactive finder (in a terminal)\n"
    "\n"
    "find:\n"
    "  -s, -k, --search <words>  search by task: cxxman -s remove duplicates\n"
    "  -r, --recipe <words...>   a recipe: cxxman -r split string\n"
    "  -c, --compare <a> <b>     which one to use: cxxman -c map unordered_map\n"
    "  -H, --header <header>     a header's names (also --sort): cxxman -H algorithm\n"
    "  --new <std>               names added in a standard: cxxman --new 17\n"
    "  --list [--kind K] [--header H] [--since S] [--sort [-]name|[-]since]\n"
    "  --coverage [--missing <header>]\n"
    "\n"
    "card:\n"
    "  -e, --examples            every example, code unwrapped\n"
    "  --sig                     signatures only\n"
    "  -b, -f, --brief           one line: name, header, summary\n"
    "  --page, --card            the man-style page; the card even with view = page\n"
    "  -S, --section <list>      page sections only: cxxman sort -S returns,throws\n"
    "  --include                 the #include line\n"
    "  --support                 compiler versions and feature-test macro\n"
    "  --url, -w, --web          print or open the cppreference page\n"
    "  --copy [N]                copy example N (default 1)\n"
    "  --json                    JSON for editors and scripts\n"
    "\n"
    "display:\n"
    "  --std 11..26 [--strict]   mark (or hide) what is newer than your standard\n"
    "  --color auto|always|never, --theme dark|light|mono\n"
    "  --width N                 60 to 100 columns\n"
    "  --view card|page          what cxxman <name> shows (config key: view)\n"
    "  --ascii, --no-hyperlinks, --pager auto|always|never\n"
    "\n"
    "other:\n"
    "  update [--check] [--pre]  update cxxman from GitHub Releases\n"
    "  --config [init|path]      show, create or locate the config file\n"
    "  --completions <shell>     bash, zsh, fish or powershell\n"
    "  --changelog, --version, --help\n"
    "\n"
    "CXXMAN_OPTS holds default options, e.g. CXXMAN_OPTS=\"--theme light\".\n";

std::string_view source_name(Source s) {
  switch (s) {
    case Source::Config: return "config";
    case Source::Env: return "env";
    case Source::Flag: return "flag";
    case Source::Default: break;
  }
  return "default";
}

std::size_t width_for(const Settings& s, const Context& ctx) {
  std::size_t w = 0;
  if (s.width > 0) {
    w = static_cast<std::size_t>(s.width);
  } else if (ctx.term.out_tty && ctx.term.columns > 0) {
    w = ctx.term.columns;
  } else if (const char* c = ctx.env("COLUMNS"); c && *c) {
    std::string_view v = c;
    std::from_chars(v.data(), v.data() + v.size(), w);
  }
  if (w == 0) w = fallback_width;
  return std::clamp(w, min_width, max_width);
}

bool color_on(const Settings& s, const Context& ctx) {
  switch (s.color) {
    case Mode::Always: return true;
    case Mode::Never: return false;
    case Mode::Auto: break;
  }
  auto set = [&](const char* name) {
    const char* v = ctx.env(name);
    return v && *v;
  };
  if (set("NO_COLOR")) return false;
  if (const char* force = ctx.env("CLICOLOR_FORCE"); force && *force && std::string_view(force) != "0")
    return true;
  if (!ctx.term.out_tty || !ctx.term.vt) return false;
  const char* term = ctx.env("TERM");
  return !(term && std::string_view(term) == "dumb");
}

std::string show_config(const Settings& s, const Context& ctx) {
  std::string out = "config: ";
  if (ctx.config_file.empty()) {
    out += "(no config directory)\n";
  } else {
    out += ctx.config_file.string();
    std::error_code ec;
    if (!std::filesystem::exists(ctx.config_file, ec)) out += " (not found; cxxman --config init creates it)";
    out += '\n';
  }
  for (auto key : setting_keys) {
    std::string line = "  " + std::string(key);
    line.resize(15, ' ');
    line += s.value_of(key);
    line.resize(std::max<std::size_t>(line.size() + 2, 26), ' ');
    line += source_name(s.source_of(key));
    out += line + '\n';
  }
  return out;
}

int init_config(const Context& ctx, Output& io) {
  if (ctx.config_file.empty()) {
    io.err += "cxxman: no config directory (set APPDATA or HOME)\n";
    return 2;
  }
  std::error_code ec;
  if (std::filesystem::exists(ctx.config_file, ec)) {
    io.err += "cxxman: " + ctx.config_file.string() + " already exists; edit it or remove it first\n";
    return 2;
  }
  std::filesystem::create_directories(ctx.config_file.parent_path(), ec);
  std::ofstream f(ctx.config_file, std::ios::binary);
  const auto text = default_config();
  f.write(text.data(), static_cast<std::streamsize>(text.size()));
  if (!f) {
    io.err += "cxxman: cannot write " + ctx.config_file.string() + "\n";
    return 3;
  }
  io.out += "wrote " + ctx.config_file.string() + "\n";
  return 0;
}

// Layout options and the styles for stdout and for stderr (never colored).
struct View {
  render::Options o;
  render::Style style, plain;
};

// OSC 8 links (PLAN §4.7), when color is on: `always` and `never` decide;
// `auto` wants a terminal on stdout that is known to show them.
bool links_on(const Settings& s, const Context& ctx) {
  switch (s.hyperlinks) {
    case Mode::Always: return true;
    case Mode::Never: return false;
    case Mode::Auto: break;
  }
  return ctx.term.out_tty && render::detect_hyperlinks(ctx.env);
}

View view_for(const Settings& s, const Context& ctx) {
  View v;
  v.o = {width_for(s, ctx), s.ascii.value_or(!ctx.term.utf8), s.std, s.strict};
  v.style.theme = v.plain.theme = s.theme;
  v.style.ascii = v.plain.ascii = v.o.ascii;
  if (color_on(s, ctx)) {
    v.style.depth = render::detect_depth(ctx.env);
    v.style.hyperlinks = links_on(s, ctx);
  }
  return v;
}

// `update` (PLAN §9). Exit 4 when the check or the update fails.
int run_update(const Invocation& inv, const Context& ctx, Output& io) {
  auto fail = [&](const std::string& why) {
    io.err += "cxxman: update failed: " + why + "\n";
    return 4;
  };
  if (!ctx.http) return fail("this build has no network access");
  const std::string_view key = update::platform_key();
  if (key.empty()) return fail("no releases are published for this platform");
  const update::Get get = [&](const std::string& url) { return ctx.http(url, !inv.quiet); };
  const update::Latest latest = update::latest(get, inv.pre);
  if (!latest.error.empty()) return fail(latest.error);
  const auto current = update::parse_version(CXXMAN_VERSION);
  if (current && !std::is_gt(update::compare(latest.version, *current))) {
    if (!inv.quiet) io.out += "up to date (cxxman " CXXMAN_VERSION ")\n";
    return 0;
  }
  io.out += "cxxman " + latest.version.str() + " is available (you have " CXXMAN_VERSION ")\n";
  if (inv.check) return 0;
  if (ctx.exe.empty()) return fail("cannot find the running cxxman executable");
  const update::Install kind = update::install_kind(ctx.exe);
  const std::string name = update::asset_for(kind, key);
  update::Download asset = update::verified_asset(get, latest.tag, name);
  if (!asset.error.empty()) return fail(asset.error + "; nothing was changed");
  io.install = InstallRequest{kind, std::move(asset.body), latest.version.str(), inv.quiet};
  return 0;
}

// Asks main() to open `url` (--web).
int open_page(const std::string& url, Output& io) {
  if (!allowed_url(url)) {
    io.err += "cxxman: internal error: refusing to open " + url + "\n";
    return 3;
  }
  io.open_url = url;
  return 0;
}

// -S: the sections the item has go to stdout, one line per missing one to
// stderr (and to the miss log); exit 1 when any is missing (PLAN §3.6).
int show_sections(const Invocation& inv, const render::Block& block, std::string_view name,
                  const std::vector<render::Section>& missing, const View& v, Output& io) {
  io.out += render::paint(block, v.style);
  for (auto s : missing) {
    io.err += "cxxman: " + std::string(name) + " has no " + std::string(render::to_string(s)) + " yet\n";
    io.misses.emplace_back(inv.name, render::to_string(s));
  }
  return missing.empty() ? 0 : 1;
}

// Whether `cxxman <name>` shows the page: --page, or view = page without --card.
bool wants_page(const Invocation& inv) {
  return inv.show == Show::Page || (inv.show == Show::Card && !inv.card && inv.settings.view == NameView::Page);
}

// The card or the page of a name, with the other one for `p` when it may be
// paged (PLAN M8.5).
void show_view(const render::Block& card, const render::Block& page, bool show_page, const View& v,
               Output& io) {
  const render::Block& shown = show_page ? page : card;
  io.out += render::paint(shown, v.style);
  io.anchors = render::anchors(shown);
  io.out_is_page = show_page;
  const render::Block& other = show_page ? card : page;
  io.other.emplace(render::paint(other, v.style), render::anchors(other));
}

// `cxxman <name>` with its modifier (PLAN §3.2) on a card.
int show_card(const Invocation& inv, const Catalog& cat, const Entry& e,
              std::span<const std::string_view> also, const View& v, Output& io) {
  auto none = [&](std::string_view what) {
    io.err += "cxxman: '" + std::string(e.id) + "' has no " + std::string(what) + "\n";
    return 1;
  };
  switch (inv.show) {
    case Show::Card:
    case Show::Page: {
      const bool page = wants_page(inv);
      if (io.page == Paging::Off) {
        io.out += render::paint(page ? render::page(cat, e, also, v.o) : render::card(cat, e, also, v.o), v.style);
        return 0;
      }
      show_view(render::card(cat, e, also, v.o), render::page(cat, e, also, v.o), page, v, io);
      return 0;
    }
    case Show::Section: {
      std::vector<render::Section> missing;
      const auto block = render::sections(cat, e, inv.sections, missing, v.o);
      return show_sections(inv, block, e.name, missing, v, io);
    }
    case Show::Examples:
      if (e.examples.empty()) return none("examples");
      io.out += render::paint(render::examples_only(e, v.o), v.style);
      return 0;
    case Show::Signatures:
      if (e.signatures.empty()) return none("signatures");
      io.out += render::paint(render::signatures_only(e, v.o), v.style);
      return 0;
    case Show::Brief: io.out += render::paint(render::brief(e, v.o), v.style); return 0;
    case Show::Include: io.out += "#include <" + std::string(e.header) + ">\n"; return 0;
    case Show::Url: io.out += render::reference_url(e.url) + "\n"; return 0;
    case Show::Web: return open_page(render::reference_url(e.url), io);
    case Show::Copy: {
      if (e.examples.empty()) return none("examples");
      const auto n = static_cast<std::size_t>(inv.copy);
      if (n > e.examples.size()) {
        io.err += "cxxman: '" + std::string(e.id) + "' has " + std::to_string(e.examples.size()) +
                  (e.examples.size() == 1 ? " example" : " examples") + "; --copy takes 1 to " +
                  std::to_string(e.examples.size()) + "\n";
        return 2;
      }
      const std::string_view code = e.examples[n - 1].code;
      const auto lines = static_cast<std::size_t>(std::ranges::count(code, '\n')) + 1;
      io.clipboard = std::string(code);
      io.copied = "example " + std::to_string(n) + " (" + std::to_string(lines) +
                  (lines == 1 ? " line)" : " lines)");
      return 0;
    }
  }
  return 3;
}

// A known name without a card: only its header and URL are known.
int show_index(const Invocation& inv, const Catalog& cat, const Resolution& r, const View& v,
               Output& io) {
  if (inv.show == Show::Card || inv.show == Show::Page) {
    const bool page = wants_page(inv);
    if (io.page == Paging::Off) {
      io.out += render::paint(page ? render::index_page(cat, r.rows, r.also, v.o)
                                   : render::index_only(cat, r.rows, r.also, v.o),
                              v.style);
      return 0;
    }
    show_view(render::index_only(cat, r.rows, r.also, v.o), render::index_page(cat, r.rows, r.also, v.o), page,
              v, io);
    return 0;
  }
  if (inv.show == Show::Section) {
    if (r.rows.size() > 1) {
      io.err += "cxxman: '" + inv.name + "' is in " + std::to_string(r.rows.size()) +
                " headers; cxxman " + inv.name + " lists them\n";
      return 2;
    }
    const IndexName& n = cat.index[static_cast<std::size_t>(r.rows.front())];
    std::vector<render::Section> missing;
    const auto block = render::index_sections(n, inv.sections, missing, v.o);
    return show_sections(inv, block, render::parts::display_name(n), missing, v, io);
  }
  if (inv.show == Show::Brief) {  // -b / -f (whatis): one line per header
    for (auto i : r.rows)
      io.out += render::paint(render::index_brief(cat.index[static_cast<std::size_t>(i)], v.o), v.style);
    return 0;
  }
  if (inv.show != Show::Include && inv.show != Show::Url && inv.show != Show::Web) {
    io.err += "cxxman: '" + inv.name + "' has no card yet; cxxman " + inv.name + " --url gives its page\n";
    return 1;
  }
  if (r.rows.size() > 1) {
    io.err += "cxxman: '" + inv.name + "' is in " + std::to_string(r.rows.size()) +
              " headers; cxxman " + inv.name + " lists them\n";
    return 2;
  }
  const IndexName& n = cat.index[static_cast<std::size_t>(r.rows.front())];
  if (inv.show == Show::Web) return open_page(render::reference_url(n.url), io);
  io.out += inv.show == Show::Include ? "#include <" + std::string(n.header) + ">\n"
                                      : render::reference_url(n.url) + "\n";
  return 0;
}

int show_name(const Invocation& inv, const Context& ctx, Output& io) {
  View v = view_for(inv.settings, ctx);
  v.o.support = inv.support;
  const Resolution r = resolve(ctx.catalog, inv.name);
  if (r.what == Resolution::What::Missing) io.misses.emplace_back(inv.name, "search");
  if (inv.json) {
    switch (r.what) {
      case Resolution::What::Card:
        io.out += render::json::card(ctx.catalog, ctx.catalog.entries[static_cast<std::size_t>(r.entry)], r.also);
        return 0;
      case Resolution::What::Index: io.out += render::json::index_only(ctx.catalog, r.rows, r.also); return 0;
      case Resolution::What::Ambiguous: io.out += render::json::ambiguous(inv.name, r.also); return 2;
      case Resolution::What::Missing: break;
    }
    io.out += render::json::missing(inv.name, r.suggestions);
    return 1;
  }
  switch (r.what) {
    case Resolution::What::Card:
      return show_card(inv, ctx.catalog, ctx.catalog.entries[static_cast<std::size_t>(r.entry)], r.also,
                       v, io);
    case Resolution::What::Index: return show_index(inv, ctx.catalog, r, v, io);
    case Resolution::What::Ambiguous:
      io.err += render::paint(render::ambiguous(inv.name, r.also, v.o), v.plain);
      return 2;
    case Resolution::What::Missing:
      break;
  }
  io.err += render::paint(render::not_found(inv.name, r.suggestions, v.o), v.plain);
  return 1;
}

int show_search(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  const auto hits = search::search(ctx.catalog, inv.name);
  if (hits.empty()) io.misses.emplace_back(inv.name, "search");
  if (inv.json) {
    io.out += render::json::search(ctx.catalog, inv.name, hits);
    return hits.empty() ? 1 : 0;
  }
  if (hits.empty()) {
    io.err += "cxxman: no results for '" + inv.name + "'\n";
    return 1;
  }
  io.out += render::paint(render::search_results(ctx.catalog, hits, v.o), v.style);
  return 0;
}

// `-r <words>` (PLAN §3.1): the recipe whose id the words spell ("split
// string" or "split-string", any case), else the best recipe in a task search.
std::int32_t find_recipe(const Catalog& cat, std::string_view words) {
  std::string id = fold(words);
  std::ranges::replace(id, ' ', '-');
  for (std::size_t i = 0; i < cat.recipes.size(); ++i)
    if (fold(cat.recipes[i].id) == id) return static_cast<std::int32_t>(i);
  for (const auto& h : search::search(cat, words, cat.recipes.size() + search::max_hits * 4))
    if (h.target == Target::Recipe) return h.index;
  return -1;
}

// "  recipes: split-string trim …" after a -r or -c miss.
std::string id_list(std::string_view what, std::span<const std::string_view> ids, const View& v) {
  std::vector<render::Line> items;
  for (auto id : ids) items.emplace_back().add(id);
  const std::string lead = "  " + std::string(what) + ": ";
  return render::paint(render::flow(render::Line().add(lead), items, v.o.width, lead.size()), v.plain);
}

int show_recipe(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  const std::int32_t i = find_recipe(ctx.catalog, inv.name);
  if (i < 0) {
    io.misses.emplace_back(inv.name, "recipe");
    std::vector<std::string_view> ids;
    for (const auto& r : ctx.catalog.recipes) ids.push_back(r.id);
    if (inv.json) {
      io.out += render::json::missing(inv.name, ids);
      return 1;
    }
    io.err += "cxxman: no recipe for '" + inv.name + "'\n";
    if (!ids.empty()) io.err += id_list("recipes", ids, v);
    return 1;
  }
  const Recipe& r = ctx.catalog.recipes[static_cast<std::size_t>(i)];
  if (inv.json) {
    io.out += render::json::recipe(r);
    return 0;
  }
  if (inv.show != Show::Copy) {
    io.out += render::paint(render::recipe(ctx.catalog, r, v.o), v.style);
    return 0;
  }
  const auto n = static_cast<std::size_t>(inv.copy);
  if (n > r.variants.size()) {
    io.err += "cxxman: '" + std::string(r.id) + "' has " + std::to_string(r.variants.size()) +
              (r.variants.size() == 1 ? " variant" : " variants") + "; --copy takes 1 to " +
              std::to_string(r.variants.size()) + "\n";
    return 2;
  }
  const std::string_view code = r.variants[n - 1].code;
  const auto lines = static_cast<std::size_t>(std::ranges::count(code, '\n')) + 1;
  io.clipboard = std::string(code);
  io.copied = "variant " + std::to_string(n) + " (" + std::to_string(lines) + (lines == 1 ? " line)" : " lines)");
  return 0;
}

// The subjects of a compare, or the names given to -c, as lookup keys: no
// std::, any case, sorted.
std::vector<std::string> subject_keys(const std::vector<std::string_view>& names) {
  std::vector<std::string> out;
  for (auto n : names) out.push_back(fold(normalize_name(n)));
  std::ranges::sort(out);
  return out;
}

// `-c <a> <b> [<c>]` or `-c <topic-id>` (PLAN §3.1): a compare id spelled by
// the words; else the compare with exactly those subjects, in any order;
// else the smallest compare that has them all; else the best compare in a
// task search.
std::int32_t find_compare(const Catalog& cat, std::string_view words) {
  std::string id = fold(words);
  std::ranges::replace(id, ' ', '-');
  for (std::size_t i = 0; i < cat.compares.size(); ++i)
    if (fold(cat.compares[i].id) == id) return static_cast<std::int32_t>(i);

  std::vector<std::string_view> names;
  for (std::size_t at = 0; at < words.size();) {
    const auto end = std::min(words.find(' ', at), words.size());
    if (end > at) names.push_back(words.substr(at, end - at));
    at = end + 1;
  }
  const auto given = subject_keys(names);
  std::int32_t subset = -1;
  for (std::size_t i = 0; i < cat.compares.size(); ++i) {
    const Compare& c = cat.compares[i];
    const auto subjects = subject_keys({c.subjects.begin(), c.subjects.end()});
    if (subjects == given) return static_cast<std::int32_t>(i);
    if (std::ranges::includes(subjects, given) &&
        (subset < 0 || c.subjects.size() < cat.compares[static_cast<std::size_t>(subset)].subjects.size()))
      subset = static_cast<std::int32_t>(i);
  }
  if (subset >= 0) return subset;
  for (const auto& h : search::search(cat, words, cat.compares.size() + search::max_hits * 4))
    if (h.target == Target::Compare) return h.index;
  return -1;
}

int show_compare(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  const std::int32_t i = find_compare(ctx.catalog, inv.name);
  if (i < 0) {
    io.misses.emplace_back(inv.name, "compare");
    std::vector<std::string_view> ids;
    for (const auto& c : ctx.catalog.compares) ids.push_back(c.id);
    if (inv.json) {
      io.out += render::json::missing(inv.name, ids);
      return 1;
    }
    io.err += "cxxman: no compare for '" + inv.name + "'\n";
    if (!ids.empty()) io.err += id_list("compares", ids, v);
    return 1;
  }
  const Compare& c = ctx.catalog.compares[static_cast<std::size_t>(i)];
  io.out += inv.json ? render::json::compare(c) : render::paint(render::compare(ctx.catalog, c, v.o), v.style);
  return 0;
}

std::vector<NameInfo> names_in(std::span<const NameInfo> all, std::string_view header) {
  std::vector<NameInfo> out;
  for (const auto& n : all)
    if (n.header == header) out.push_back(n);
  return out;
}

const Header* header_file(const Catalog& cat, std::string_view header) {
  auto it = std::ranges::lower_bound(cat.headers, header, {}, &Header::header);
  return it != cat.headers.end() && it->header == header ? &*it : nullptr;
}

// The known header closest to a mistyped one, or "".
std::string_view closest_header(std::string_view header, std::span<const NameInfo> all) {
  std::string_view best;
  int best_d = 3;
  for (const auto& n : all) {
    const int d = search::edit_distance(header, n.header, 2);
    if (d < best_d) {
      best_d = d;
      best = n.header;
    }
  }
  return best;
}

// "cxxman: no header <x>", with the closest known header as a hint.
int no_header(std::string_view header, std::span<const NameInfo> all, Output& io) {
  const std::string_view best = closest_header(header, all);
  io.err += "cxxman: no header <" + std::string(header) + ">";
  if (!best.empty()) io.err += " (did you mean <" + std::string(best) + ">?)";
  io.err += '\n';
  return 1;
}

int show_header(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  const auto all = known_names(ctx.catalog);
  const std::string header = normalize_header(inv.header);
  const auto names = names_in(all, header);
  const Header* h = header_file(ctx.catalog, header);
  if (inv.json) {
    if (names.empty() && !h) {
      const std::string_view best = closest_header(header, all);
      io.out += render::json::missing(header, best.empty() ? std::span<const std::string_view>{}
                                                           : std::span<const std::string_view>(&best, 1));
      return 1;
    }
    io.out += render::json::header(header, h, names);
    return 0;
  }
  if (names.empty() && !h) return no_header(header, all, io);
  if (inv.show == Show::Web) return open_page(render::header_url(header), io);
  io.out += render::paint(render::header_index(ctx.catalog, header, h, names, v.o, inv.sort), v.style);
  return 0;
}

int show_list(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  const std::string header = normalize_header(inv.header);
  std::vector<NameInfo> names;
  for (const auto& n : known_names(ctx.catalog)) {
    if (!header.empty() && n.header != header) continue;
    if (inv.kind && n.kind != *inv.kind) continue;
    if (inv.since != Std::Unknown && (n.since == Std::Unknown || n.since < inv.since)) continue;
    names.push_back(n);
  }
  if (names.empty()) {
    io.err += "cxxman: no names match\n";
    return 1;
  }
  if (inv.sort) sort_names(names, *inv.sort);
  io.out += render::paint(render::name_list(ctx.catalog, names, v.o), v.style);
  return 0;
}

int show_new(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  std::vector<NameInfo> names;
  for (const auto& n : known_names(ctx.catalog))
    if (n.since == inv.new_std) names.push_back(n);
  if (names.empty()) {
    io.err += "cxxman: no names known for " + std::string(to_string(inv.new_std)) + " yet\n";
    return 1;
  }
  io.out += render::paint(render::whats_new(ctx.catalog, names, inv.new_std, v.o), v.style);
  return 0;
}

int show_coverage(const Invocation& inv, const Context& ctx, Output& io) {
  const View v = view_for(inv.settings, ctx);
  const auto all = known_names(ctx.catalog);
  if (inv.missing.empty()) {
    io.out += render::paint(render::coverage(all, v.o), v.style);
    return 0;
  }
  const std::string header = normalize_header(inv.missing);
  const auto names = names_in(all, header);
  if (names.empty()) return no_header(header, all, io);
  io.out += render::paint(render::missing(header, names, v.o), v.style);
  return 0;
}

}  // namespace

std::string_view version() { return CXXMAN_VERSION; }

std::string miss_line(std::string_view date, std::string_view name, std::string_view section) {
  std::string n(name);
  std::ranges::replace(n, '\n', ' ');
  std::ranges::replace(n, '\r', ' ');
  return "- " + std::string(date) + " · " + n + " · ? · " + std::string(section) + "\n";
}

bool allowed_url(std::string_view url) {
  constexpr std::string_view prefix = "https://en.cppreference.com/";
  if (!url.starts_with(prefix) || url.size() == prefix.size()) return false;
  return std::ranges::all_of(url.substr(prefix.size()), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           std::string_view("/_.-%#~").find(c) != std::string_view::npos;
  });
}

int run(std::span<const std::string> args, const Context& ctx, Output& io) {
  ConfigFile config;
  const ConfigFile* config_ptr = nullptr;
  if (!ctx.config_file.empty()) {
    std::ifstream f(ctx.config_file, std::ios::binary);
    if (f) {
      const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
      config = parse_config(text, ctx.config_file.string());
      config_ptr = &config;
      for (const auto& p : config.problems) io.err += "cxxman: " + p + "\n";
    }
  }

  const Invocation inv = parse(args, ctx.env, config_ptr);
  for (const auto& w : inv.warnings) io.err += "cxxman: " + w + "\n";
  if (!inv.error.empty()) {
    io.err += "cxxman: " + inv.error + "\n";
    return 2;
  }

  // Text for people may be paged; JSON is for programs, --copy may add OSC 52.
  if (ctx.term.out_tty && !inv.json && inv.show != Show::Copy && inv.action != Action::Complete &&
      inv.settings.pager != Mode::Never)
    io.page = inv.settings.pager == Mode::Always ? Paging::Always : Paging::Auto;
  io.keep = inv.settings.pager_keep;
  io.miss_log = inv.settings.log_misses;

  switch (inv.action) {
    case Action::Version: io.out += "cxxman " CXXMAN_VERSION "\n"; return 0;
    case Action::Help: io.out += help_text; return 0;
    case Action::Changelog: {
      const std::string_view text = data::changelog();
      io.out += "cxxman " CXXMAN_VERSION "\n\n";
      io.out += text;
      if (!text.empty() && !text.ends_with('\n')) io.out += '\n';
      return 0;
    }
    case Action::ConfigPath:
      io.out += (ctx.config_file.empty() ? std::string("(no config directory)") : ctx.config_file.string()) + "\n";
      return 0;
    case Action::ConfigShow: io.out += show_config(inv.settings, ctx); return 0;
    case Action::ConfigInit: return init_config(ctx, io);
    case Action::Card: return show_name(inv, ctx, io);
    case Action::Search: return show_search(inv, ctx, io);
    case Action::Recipe: return show_recipe(inv, ctx, io);
    case Action::Compare: return show_compare(inv, ctx, io);
    case Action::Header: return show_header(inv, ctx, io);
    case Action::List: return show_list(inv, ctx, io);
    case Action::New: return show_new(inv, ctx, io);
    case Action::Coverage: return show_coverage(inv, ctx, io);
    case Action::Completions: io.out += completion_script(inv.shell); return 0;
    case Action::Complete: io.out += complete(ctx.catalog, inv.prefix); return 0;
    case Action::Update: return run_update(inv, ctx, io);
    case Action::Usage:
      // `cxxman` without a name (display options allowed) opens the finder when
      // stdin and stdout are terminals, unless the config says interactive = false.
      if (ctx.term.out_tty && ctx.term.in_tty && inv.settings.interactive) {
        const View v = view_for(inv.settings, ctx);
        io.finder = FinderRequest{v.style, v.o.ascii, inv.settings.std, inv.settings.strict,
                                   inv.settings.view == NameView::Page};
        io.page = Paging::Off;
        return 0;
      }
      break;
  }
  io.err += usage_text;
  return 2;
}

}  // namespace cxxman::app
