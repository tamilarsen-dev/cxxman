// Golden output of `cxxman <args>` (PLAN §10). Each case runs app::run with a
// piped terminal and compares stdout, stderr and the exit code with
// tests/golden/<case>.txt. CXXMAN_UPDATE_GOLDEN=1 rewrites the files; read
// every diff before committing it.
#include "app/app.hpp"
#include "fixture_catalog.hpp"
#include "sys/paths.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace cxxman;

namespace {

struct Case {
  std::string file;
  std::vector<std::string> args{};
  std::vector<int> widths{};  // one golden per width; none: args carry it
  std::map<std::string, std::string> env{};
  bool fixture = false;
  bool tty = false;  // stdout is a terminal (120 columns)
};

std::string read(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::string s{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  std::erase(s, '\r');
  return s;
}

// Escape codes as "\e" so the files stay readable in a diff.
std::string visible(std::string s) {
  std::string out;
  for (char c : s) {
    if (c == '\x1b')
      out += "\\e";
    else
      out += c;
  }
  return out;
}

std::string run_case(const Case& c, const std::vector<std::string>& args) {
  app::Context ctx;
  ctx.env = [&c](const char* n) -> const char* {
    auto it = c.env.find(n);
    return it == c.env.end() ? nullptr : it->second.c_str();
  };
  ctx.term = {c.tty, c.tty ? 120u : 0u, true, true};
  ctx.catalog = c.fixture ? fixture::catalog() : Catalog::builtin();
  app::Output io;
  const int code = app::run(args, ctx, io);
  std::string text = "$ cxxman";
  for (const auto& a : args) text += " " + a;
  text += "\nexit " + std::to_string(code) + "\n" + visible(io.out);
  if (!io.err.empty()) text += "--- stderr\n" + visible(io.err);
  // What main() would do afterwards (--web, --copy).
  if (!io.open_url.empty()) text += "--- open " + io.open_url + "\n";
  if (!io.clipboard.empty()) text += "--- clipboard: " + io.copied + "\n" + io.clipboard + "\n";
  return text;
}

void check(const std::string& name, const std::string& actual) {
  const auto path = std::filesystem::path(CXXMAN_GOLDEN_DIR) / (name + ".txt");
  const char* update = sys::getenv("CXXMAN_UPDATE_GOLDEN");
  if (update && std::string_view(update) == "1") {
    std::ofstream(path, std::ios::binary | std::ios::trunc) << actual;
    return;
  }
  const std::string expected = read(path);
  INFO("golden: ", path.string(), " (CXXMAN_UPDATE_GOLDEN=1 rewrites it)");
  if (expected.empty()) FAIL("missing golden file");
  if (expected == actual) return;
  // Show the first line that differs.
  std::size_t line = 1, i = 0;
  while (i < expected.size() && i < actual.size() && expected[i] == actual[i])
    if (expected[i++] == '\n') ++line;
  const auto line_of = [&](const std::string& s) {
    auto start = s.rfind('\n', i == 0 ? 0 : i - 1);
    start = start == std::string::npos ? 0 : start + 1;
    return s.substr(start, s.find('\n', start) - start);
  };
  FAIL_CHECK("line " << line << "\n  expected: " << line_of(expected) << "\n  actual:   "
                     << line_of(actual));
}

const std::vector<Case> cases = {
    // Every seed card at the three widths (PLAN §4.10).
    {"card-sort", {"sort"}, {60, 80, 100}},
    {"card-unique", {"unique"}, {60, 80, 100}},
    {"card-vector", {"vector"}, {60, 80, 100}},
    {"card-vector-erase", {"vector::erase"}, {60, 80, 100}},
    {"card-optional", {"optional"}, {60, 80, 100}},
    // One card with the escape codes locked down, and one in ASCII.
    {"card-sort-dark", {"sort", "--color", "always", "--theme", "dark", "--width", "80"}, {},
     {{"COLORTERM", "truecolor"}}},
    {"card-sort-ascii", {"sort", "--ascii", "--width", "80"}, {}},
    // Known names without a card.
    {"index-istringstream", {"istringstream"}, {80}},
    {"index-erase", {"erase"}, {60, 80}},
    {"index-from_stream", {"chrono::from_stream"}, {100}},
    // A bare member of one class; a miss; an ambiguity (fixture).
    {"member-push_back", {"push_back"}, {80}},
    {"miss-srot", {"srot"}, {80}},
    {"miss-nothing", {"zzzz"}, {80}},
    {"ambiguous-size", {"size"}, {80}, {}, true},
    // Task search: the acceptance queries (PLAN §8.3), ASCII markers, a miss.
    {"search-remove-duplicates", {"-s", "remove", "duplicates"}, {60, 80, 100}},
    {"search-dynamic-array", {"-s", "dynamic", "array"}, {60, 80, 100}},
    {"search-erase-element", {"-s", "erase", "element"}, {60, 80, 100}},
    {"search-maybe-value", {"-s", "maybe", "value"}, {60, 80, 100}},
    {"search-split-string", {"-s", "split", "string"}, {60, 80, 100}},
    {"search-hash-map", {"-s", "hash", "map"}, {60, 80, 100}},
    {"search-hash-map-ascii", {"-s", "hash", "map", "--ascii", "--width", "80"}, {}},
    {"search-nothing", {"-s", "zzzz"}, {80}},
    // Header index, with and without a header file; a typo.
    {"header-algorithm", {"-H", "algorithm"}, {60, 80, 100}},
    {"header-vector", {"-H", "<vector>"}, {80}},
    {"header-typo", {"-H", "algoritm"}, {80}},
    // --std marking and --strict hiding (PLAN §4.3); --std 17 on sort is required (PLAN §10).
    {"card-sort-std17", {"sort", "--std", "17"}, {60, 80, 100}},
    {"card-sort-std17-strict", {"sort", "--std", "17", "--strict"}, {60, 80}},
    {"card-sort-std17-ascii", {"sort", "--std", "17", "--ascii", "--width", "80"}, {}},
    {"card-optional-std14", {"optional", "--std", "14"}, {80}},
    // Card modifiers (PLAN §3.2).
    {"examples-unique", {"unique", "-e"}, {60, 80}},
    {"examples-optional-strict", {"optional", "-e", "--std", "17", "--strict"}, {80}},
    {"sig-sort", {"sort", "--sig"}, {60, 80}},
    {"brief-sort", {"sort", "-b"}, {60, 80}},
    {"brief-vector-ascii", {"vector", "--brief", "--ascii", "--width", "60"}, {}},
    {"include-sort", {"sort", "--include"}, {80}},
    {"url-vector-erase", {"vector::erase", "--url"}, {80}},
    {"include-istringstream", {"istringstream", "--include"}, {80}},
    {"url-istringstream", {"istringstream", "--url"}, {80}},
    {"url-erase", {"erase", "--url"}, {80}},
    {"examples-istringstream", {"istringstream", "-e"}, {80}},
    {"support-sort", {"sort", "--support"}, {80}},
    {"support-fixture", {"vector", "--support"}, {60, 80}, {}, true},
    {"support-fixture-std20", {"vector", "--std", "20"}, {80}, {}, true},
    {"support-fixture-std17", {"vector", "--std", "17"}, {80}, {}, true},
    {"help", {"--help"}, {}},
    // --web and --copy: what run() asks main() to do.
    {"web-sort", {"sort", "--web"}, {80}},
    {"web-istringstream", {"istringstream", "--web"}, {80}},
    {"web-erase", {"erase", "--web"}, {80}},
    {"web-header-algorithm", {"-H", "algorithm", "--web"}, {80}},
    {"copy-sort", {"sort", "--copy"}, {80}},
    {"copy-unique-2", {"unique", "--copy", "2"}, {80}},
    {"copy-sort-9", {"sort", "--copy=9"}, {80}},
    {"copy-istringstream", {"istringstream", "--copy"}, {80}},
    // OSC 8 links in a terminal known to show them (PLAN §4.7).
    {"card-sort-links", {"sort", "--color", "always", "--width", "80"}, {},
     {{"COLORTERM", "truecolor"}, {"WT_SESSION", "1"}}, false, true},
    {"header-vector-links", {"-H", "vector", "--color", "always", "--width", "80"}, {},
     {{"WT_SESSION", "1"}}, false, true},
    // --json (docs/JSON.md): every name result, search, -H.
    {"json-sort", {"sort", "--json"}, {}},
    {"json-vector", {"vector", "--json"}, {}},
    {"json-istringstream", {"istringstream", "--json"}, {}},
    {"json-erase", {"erase", "--json"}, {}},
    {"json-ambiguous-size", {"size", "--json"}, {}, {}, true},
    {"json-support-fixture", {"vector", "--json"}, {}, {}, true},
    {"json-page-fixture", {"vector::size", "--json"}, {}, {}, true},
    {"json-miss-srot", {"srot", "--json"}, {}},
    {"json-search-remove-duplicates", {"-s", "remove", "duplicates", "--json"}, {}},
    {"json-search-split-string", {"--json", "-s", "split", "string"}, {}},
    {"json-search-nothing", {"-s", "zzzz", "--json"}, {}},
    {"json-header-vector", {"-H", "vector", "--json"}, {}},
    {"json-header-typo", {"-H", "algoritm", "--json"}, {}},
    {"json-recipe-split-string", {"-r", "split", "string", "--json", "--std", "17"}, {}},
    {"json-recipe-miss", {"-r", "zzzz", "--json"}, {}},
    {"json-compare-map", {"--json", "-c", "map", "unordered_map"}, {}},
    {"json-compare-miss", {"-c", "zzzz", "--json"}, {}},
    // Recipes (PLAN §4.5): by id or words, --std marking and hiding, a miss,
    // --copy of a variant, a modifier that does not apply.
    {"recipe-split-string", {"-r", "split", "string"}, {60, 80, 100}},
    {"recipe-split-string-std17", {"-r", "Split-String", "--std", "17"}, {80}},
    {"recipe-split-string-strict", {"-r", "tokenize", "--std", "17", "--strict"}, {80}},
    {"recipe-split-string-ascii", {"-r", "split-string", "--ascii", "--std", "17", "--width", "80"}, {}},
    {"recipe-miss", {"-r", "zzzz"}, {80}},
    {"copy-recipe-2", {"-r", "split", "string", "--copy", "2"}, {80}},
    {"copy-recipe-3", {"-r", "split", "string", "--copy", "3"}, {80}},
    {"recipe-sig", {"-r", "split", "string", "--sig"}, {80}},
    // Compares (PLAN §4.5): the table at 70+ columns, stacked below; subjects
    // in any order, with std::, or found by search; cells that wrap and words
    // too long for a column (fixtures); a miss; a modifier that does not apply.
    {"compare-map", {"-c", "map", "unordered_map"}, {60, 70, 80, 100}},
    {"compare-map-reversed", {"-c", "std::unordered_map", "Map"}, {80}},
    {"compare-map-search", {"-c", "hash", "map"}, {80}},
    {"compare-map-ascii", {"-c", "map-vs-unordered_map", "--ascii", "--width", "80"}, {}},
    {"compare-three", {"-c", "list", "vector", "string"}, {60, 70, 80, 100}, {}, true},
    {"compare-long-words", {"-c", "vector", "string"}, {100}, {}, true},
    {"compare-miss", {"-c", "zzzz", "yyyy"}, {80}},
    {"compare-examples", {"-c", "map", "unordered_map", "-e"}, {80}},
    // Pages (PLAN §4.11): seed cards (no [page] yet), every section (fixture),
    // --std marking and hiding, an index name, view = page, --card.
    {"page-sort", {"sort", "--page"}, {60, 80, 100}},
    {"page-vector", {"vector", "--page"}, {80}},
    {"page-vector-erase", {"vector::erase", "--page"}, {60, 80}},
    {"page-sort-ascii", {"sort", "--page", "--ascii", "--width", "80"}, {}},
    {"page-sort-dark", {"sort", "--page", "--color", "always", "--width", "80"}, {},
     {{"COLORTERM", "truecolor"}}},
    {"page-fixture", {"vector::size", "--page"}, {60, 80, 100}, {}, true},
    {"page-fixture-std17", {"vector::size", "--page", "--std", "17"}, {80}, {}, true},
    {"page-fixture-std17-strict", {"vector::size", "--page", "--std", "17", "--strict"}, {80}, {}, true},
    {"page-malloc", {"malloc", "--page"}, {60, 80}},
    {"page-erase", {"erase", "--page"}, {80}},
    {"view-page-sort", {"sort", "--view", "page", "--width", "80"}, {}},
    {"view-page-env-card", {"sort", "--card", "--width", "80"}, {}, {{"CXXMAN_OPTS", "--view page"}}},
    {"view-page-env-index", {"malloc", "--width", "80"}, {}, {{"CXXMAN_OPTS", "--view page"}}},
    {"page-recipe", {"-r", "split", "string", "--page"}, {80}},
    // -S (PLAN §3.6): one section, several, a missing one, an unknown one,
    // --strict, an index name, a name in several headers.
    {"section-sort-synopsis", {"sort", "-S", "synopsis"}, {60, 80}},
    {"section-sort-returns", {"sort", "-S", "returns"}, {80}},
    {"section-sort-mixed", {"sort", "-S", "gotchas,returns,examples"}, {80}},
    {"section-sort-typo", {"sort", "-S", "retruns"}, {80}},
    {"section-fixture-returns", {"vector::size", "-S", "returns"}, {80}, {}, true},
    {"section-fixture-many", {"vector::size", "-S", "history,throws,program,see"}, {80}, {}, true},
    {"section-fixture-strict", {"vector::size", "-S", "history,synopsis", "--std", "17", "--strict"}, {80}, {}, true},
    {"section-fixture-one-strict", {"vector::size", "-S", "history", "--std", "17", "--strict"}, {80}, {}, true},
    {"section-malloc", {"malloc", "-S", "synopsis,returns"}, {80}},
    {"section-erase", {"erase", "-S", "synopsis"}, {80}},
    {"page-json-sort", {"sort", "--page", "--json"}, {}},
    // man aliases (PLAN §3.6): apropos, whatis on a card and on index names,
    // -w, and the man-section hint.
    {"apropos-remove-duplicates", {"-k", "remove", "duplicates"}, {80}},
    {"whatis-sort", {"sort", "-f"}, {80}},
    {"whatis-malloc", {"malloc", "-f"}, {80}},
    {"whatis-erase", {"erase", "-f"}, {80}},
    {"where-sort", {"sort", "-w"}, {80}},
    {"man-section-sort", {"3", "sort"}, {80}},
    // --new, --list, --coverage.
    {"new-17", {"--new", "17"}, {60, 80, 100}},
    {"list-vector", {"--list", "--header", "vector"}, {80}},
    {"list-vector-sort-since", {"--list", "--header", "vector", "--sort", "-since"}, {80}},
    {"list-vector-sort-name", {"--list", "--header", "vector", "--sort=-name"}, {80}},
    {"header-algorithm-sort-since", {"-H", "algorithm", "--sort", "since"}, {80}},
    {"coverage", {"--coverage"}, {80}},
    {"coverage-missing-vector", {"--coverage", "--missing", "vector"}, {80}},
    // Shell completion: the scripts, and what they ask --complete for.
    {"completions-bash", {"--completions", "bash"}, {}},
    {"completions-zsh", {"--completions", "zsh"}, {}},
    {"completions-fish", {"--completions", "fish"}, {}},
    {"completions-powershell", {"--completions", "powershell"}, {}},
    {"complete-vector", {"--complete", "vector::"}, {}},
    {"complete-std-sor", {"--complete", "std::SOR"}, {}},
    {"complete-options", {"--complete", "--c"}, {}},
};

}  // namespace

TEST_CASE("golden output") {
  for (const auto& c : cases) {
    if (c.widths.empty()) {
      check(c.file, run_case(c, c.args));
      continue;
    }
    for (int w : c.widths) {
      auto args = c.args;
      args.insert(args.end(), {"--width", std::to_string(w), "--color", "never"});
      check(c.file + "." + std::to_string(w), run_case(c, args));
    }
  }
}

// When main() may page stdout (PLAN §4.8): text on a terminal, never JSON,
// never through a pipe, and as --pager says.
TEST_CASE("run asks for the pager only for text on a terminal") {
  auto paging = [](std::vector<std::string> args, bool tty) {
    app::Context ctx;
    ctx.env = [](const char*) -> const char* { return nullptr; };
    ctx.term = {tty, tty ? 120u : 0u, true, true};
    ctx.catalog = Catalog::builtin();
    app::Output io;
    app::run(args, ctx, io);
    return io.page;
  };
  CHECK(paging({"sort", "-e"}, true) == app::Paging::Auto);
  CHECK(paging({"-H", "algorithm"}, true) == app::Paging::Auto);
  CHECK(paging({"sort", "--pager", "always"}, true) == app::Paging::Always);
  CHECK(paging({"sort", "--pager", "never"}, true) == app::Paging::Off);
  CHECK(paging({"sort", "--json"}, true) == app::Paging::Off);
  CHECK(paging({"sort", "--copy"}, true) == app::Paging::Off);
  CHECK(paging({"sort", "-e"}, false) == app::Paging::Off);
  CHECK(paging({"sort", "--pager", "always"}, false) == app::Paging::Off);
}

// A name that may be paged carries the other view for `p`, and where the
// sections start in both (PLAN M8.5).
TEST_CASE("run gives the pager the card and the page of a name") {
  auto run = [](std::vector<std::string> args, bool tty) {
    app::Context ctx;
    ctx.env = [](const char*) -> const char* { return nullptr; };
    ctx.term = {tty, tty ? 120u : 0u, true, true};
    ctx.catalog = Catalog::builtin();
    app::Output io;
    app::run(args, ctx, io);
    return io;
  };
  using S = render::Section;
  auto sections = [](const render::Anchors& a) {
    std::vector<S> out;
    for (const auto& [s, line] : a) out.push_back(s);
    return out;
  };
  const auto card = run({"sort"}, true);
  REQUIRE(card.other.has_value());
  CHECK_FALSE(card.out_is_page);
  CHECK(sections(card.anchors) == std::vector<S>{S::Synopsis, S::Examples, S::Gotchas, S::Complexity, S::See});
  CHECK(card.other->first.find("SYNOPSIS") != std::string::npos);
  CHECK(sections(card.other->second).front() == S::Synopsis);
  // Each anchor is the line its section starts on.
  const std::string& text = card.other->first;
  const auto before = std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(text.find("SYNOPSIS")), '\n');
  CHECK(static_cast<std::size_t>(before) == card.other->second.front().second);
  const auto page = run({"sort", "--page"}, true);
  REQUIRE(page.other.has_value());
  CHECK(page.out_is_page);
  CHECK(page.out == card.other->first);
  CHECK(page.other->first == card.out);
  CHECK(run({"malloc"}, true).other.has_value());           // a name without a card
  CHECK_FALSE(run({"sort"}, false).other.has_value());       // not paged: no second view
  CHECK_FALSE(run({"sort", "-e"}, true).other.has_value());  // only card and page switch
  CHECK_FALSE(run({"-H", "algorithm"}, true).other.has_value());
  CHECK(run({"sort"}, true).keep);
}

// The miss log (PLAN M8.5): what ended in a miss, in the docs/LOOKUPS.md
// format; main() appends the lines to the log_misses file.
TEST_CASE("miss log: the line, the misses, the config key") {
  CHECK(app::miss_line("2026-12-10", "vector::reserv", "search") == "- 2026-12-10 · vector::reserv · ? · search\n");
  CHECK(app::miss_line("2026-12-10", "a\nb", "recipe") == "- 2026-12-10 · a b · ? · recipe\n");

  using Miss = std::pair<std::string, std::string>;
  auto misses = [](std::vector<std::string> args, const std::filesystem::path& config = {}) {
    app::Context ctx;
    ctx.env = [](const char*) -> const char* { return nullptr; };
    ctx.catalog = Catalog::builtin();
    ctx.config_file = config;
    app::Output io;
    app::run(args, ctx, io);
    return std::pair{io.misses, io.miss_log};
  };
  CHECK(misses({"srot"}).first == std::vector<Miss>{{"srot", "search"}});  // did you mean
  CHECK(misses({"zzqqzz", "--json"}).first == std::vector<Miss>{{"zzqqzz", "search"}});
  CHECK(misses({"-s", "zzqq", "xxyy"}).first == std::vector<Miss>{{"zzqq xxyy", "search"}});
  CHECK(misses({"-r", "zzqq"}).first == std::vector<Miss>{{"zzqq", "recipe"}});
  CHECK(misses({"-c", "zzqq", "xxyy"}).first == std::vector<Miss>{{"zzqq xxyy", "compare"}});
  CHECK(misses({"vector", "-S", "throws,invalidates"}).first ==
        std::vector<Miss>{{"vector", "throws"}, {"vector", "invalidates"}});
  // Found, a name without a card, and an ambiguous name are not misses.
  CHECK(misses({"sort"}).first.empty());
  CHECK(misses({"malloc"}).first.empty());
  CHECK(misses({"size"}).first.empty());
  CHECK(misses({"srot"}).second.empty());  // off by default

  const auto dir = std::filesystem::temp_directory_path() / "cxxman-miss-log-test";
  std::filesystem::create_directories(dir);
  const auto config = dir / "config.toml";
  std::ofstream(config, std::ios::binary | std::ios::trunc) << "log_misses = \"/tmp/misses.md\"\n";
  CHECK(misses({"srot"}, config).second == "/tmp/misses.md");
  std::filesystem::remove_all(dir);
}

// A bare `cxxman` asks main() for the finder only with both ends a terminal
// (PLAN §4.6); otherwise it prints the usage.
TEST_CASE("run asks for the finder only in a terminal") {
  auto ask = [](bool out_tty, bool in_tty, std::vector<std::string> args) {
    app::Context ctx;
    ctx.env = [](const char*) -> const char* { return nullptr; };
    ctx.term = {out_tty, out_tty ? 120u : 0u, true, true, in_tty};
    ctx.catalog = Catalog::builtin();
    app::Output io;
    const int code = app::run(args, ctx, io);
    return std::pair{code, io.finder.has_value()};
  };
  CHECK(ask(true, true, {}) == std::pair{0, true});
  CHECK(ask(true, false, {}) == std::pair{2, false});
  CHECK(ask(false, true, {}) == std::pair{2, false});
  CHECK(ask(true, true, {"--std", "17"}) == std::pair{0, true});   // options alone: still the finder
  CHECK(ask(true, true, {"sort"}) == std::pair{0, false});
}
