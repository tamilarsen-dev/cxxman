// Options, CXXMAN_OPTS / CXXMAN_STD, the config file, and how they combine
// (PLAN §3.3, §7.5).
#include "app/app.hpp"
#include "app/config.hpp"
#include "app/options.hpp"
#include "render/layout.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

using namespace cxxman;
using namespace cxxman::app;

namespace {

struct Env {
  std::map<std::string, std::string> vars;
  render::Getenv get() const {
    return [this](const char* n) -> const char* {
      auto it = vars.find(n);
      return it == vars.end() ? nullptr : it->second.c_str();
    };
  }
};

Invocation parse_with(std::vector<std::string> args, const Env& env = {},
                      std::string_view config_text = {}) {
  ConfigFile cfg = parse_config(config_text, "config.toml");
  return parse(args, env.get(), config_text.empty() ? nullptr : &cfg);
}

}  // namespace

TEST_CASE("config parser") {
  auto c = parse_config(
      "# comment\n"
      "theme = \"light\"  # trailing comment\n"
      "width=90\n"
      "ascii = true\n"
      "color = always\n"
      "bad line\n"
      "Theme = x\n"
      "pager = \"never\n",
      "c.toml");
  REQUIRE(c.entries.size() == 4);
  CHECK(c.entries[0].key == "theme");
  CHECK(c.entries[0].value == "light");
  CHECK(c.entries[1].value == "90");
  CHECK(c.entries[3].value == "always");
  REQUIRE(c.problems.size() == 3);
  CHECK(c.problems[0] == "c.toml:6: expected key = value");
  CHECK(c.problems[1] == "c.toml:7: bad key 'Theme'");
  CHECK(c.problems[2] == "c.toml:8: bad string value for 'pager'");
  CHECK(parse_config(default_config(), "d").problems.empty());
  CHECK(parse_config(default_config(), "d").entries.empty());
}

TEST_CASE("precedence: flag > CXXMAN_OPTS > config > default") {
  const std::string cfg = "theme = \"light\"\nwidth = 70\nstd = 14\nascii = true\n";
  Env env{{{"CXXMAN_OPTS", "--width 80 --theme mono"}, {"CXXMAN_STD", "17"}}};
  auto inv = parse_with({"sort", "--width=90"}, env, cfg);
  REQUIRE(inv.error.empty());
  CHECK(inv.action == Action::Card);
  CHECK(inv.name == "sort");
  CHECK(inv.settings.width == 90);
  CHECK(inv.settings.source_of("width") == Source::Flag);
  CHECK(inv.settings.theme == render::Theme::Mono);
  CHECK(inv.settings.source_of("theme") == Source::Env);
  CHECK(inv.settings.std == Std::Cpp17);
  CHECK(inv.settings.source_of("std") == Source::Env);
  CHECK(inv.settings.ascii == true);
  CHECK(inv.settings.source_of("ascii") == Source::Config);
  CHECK(inv.settings.source_of("color") == Source::Default);

  // CXXMAN_OPTS beats CXXMAN_STD.
  env.vars["CXXMAN_OPTS"] = "--std C++20";
  CHECK(parse_with({"x"}, env).settings.std == Std::Cpp20);
}

TEST_CASE("bad config values warn and keep the default") {
  auto inv = parse_with({"sort"}, {}, "theme = \"neon\"\nfrobs = 1\n");
  CHECK(inv.error.empty());
  CHECK(inv.settings.theme == render::Theme::Dark);
  REQUIRE(inv.warnings.size() == 2);
  CHECK(inv.warnings[0] == "config.toml:1: theme must be dark, light or mono, not 'neon'; using the default");
  CHECK(inv.warnings[1] == "config.toml:2: unknown key 'frobs'");
}

TEST_CASE("usage errors") {
  CHECK(parse_with({"--sgi"}).error == "unknown option '--sgi' (did you mean --sig?)");
  CHECK(parse_with({"--colour", "never"}).error == "unknown option '--colour' (did you mean --color?)");
  CHECK(parse_with({"--compare"}).error == "--compare needs two names or a compare id");
  CHECK(parse_with({"-c", "map", "unordered_map", "--json"}).json);
  CHECK(parse_with({"-r", "split", "--json", "--copy"}).error == "'--json' and '--copy' do not go together");
  CHECK(parse_with({"-c", "map", "set", "--copy"}).error == "--copy does not apply to a compare");
  CHECK(parse_with({"-c", "map", "set"}).name == "map set");
  CHECK(parse_with({"--recipe"}).error == "--recipe needs a recipe id or words");
  CHECK(parse_with({"-r", "split", "-s", "x"}).error == "'-r' and '-s' do not go together");
  CHECK(parse_with({"-r", "split", "-e"}).error == "-e does not apply to a recipe");
  CHECK(parse_with({"-r", "split", "string", "--copy", "2"}).copy == 2);
  CHECK(parse_with({"-r", "split", "string"}).name == "split string");
  CHECK(parse_with({"--width"}).error == "--width needs a value");
  CHECK(parse_with({"--width", "wide"}).error == "--width: width must be a number of columns, not 'wide'");
  CHECK(parse_with({"--ascii=yes"}).error == "--ascii takes no value");
  CHECK(parse_with({"update"}).action == Action::Update);
  CHECK(parse_with({"check-updates"}).check);
  CHECK(parse_with({"self-update", "--quiet"}).quiet);
  CHECK(parse_with({"update", "--pre", "--check"}).pre);
  CHECK(parse_with({"update", "sort"}).error == "unexpected 'sort'");
  CHECK(parse_with({"sort", "--pre"}).error == "--pre goes with update: cxxman update --check");
  CHECK(parse_with({"sort", "update"}).action == Action::Card);  // only the first word is a command
  CHECK(parse_with({"x"}, Env{{{"CXXMAN_OPTS", "sort"}}}).error == "CXXMAN_OPTS: 'sort' is not an option");
  CHECK(parse_with({"x"}, Env{{{"CXXMAN_STD", "18"}}}).error ==
        "CXXMAN_STD: std must be 11, 14, 17, 20, 23 or 26, not '18'");
}

TEST_CASE("actions and names") {
  CHECK(parse_with({}).action == Action::Usage);
  CHECK(parse_with({"--version", "sort"}).action == Action::Version);
  CHECK(parse_with({"--config"}).action == Action::ConfigShow);
  CHECK(parse_with({"--config", "init"}).action == Action::ConfigInit);
  CHECK(parse_with({"--config", "path"}).action == Action::ConfigPath);
  CHECK(parse_with({"operator", "new"}).name == "operator new");
  CHECK(parse_with({"--", "--weird"}).name == "--weird");
}

TEST_CASE("discovery actions (PLAN 3.1)") {
  auto s = parse_with({"-s", "remove", "duplicates"});
  CHECK(s.action == Action::Search);
  CHECK(s.name == "remove duplicates");
  CHECK(parse_with({"remove", "--search", "duplicates"}).name == "remove duplicates");

  auto h = parse_with({"-H", "<algorithm>"});
  CHECK(h.action == Action::Header);
  CHECK(h.header == "<algorithm>");
  CHECK(parse_with({"--header=vector"}).action == Action::Header);

  auto l = parse_with({"--list", "--header", "vector", "--kind", "class", "--since", "17"});
  CHECK(l.action == Action::List);
  CHECK(l.header == "vector");
  CHECK(l.kind == Kind::Class);
  CHECK(l.since == Std::Cpp17);

  auto n = parse_with({"--new", "C++23"});
  CHECK(n.action == Action::New);
  CHECK(n.new_std == Std::Cpp23);

  CHECK(parse_with({"--coverage"}).action == Action::Coverage);
  auto m = parse_with({"--missing", "vector"});
  CHECK(m.action == Action::Coverage);
  CHECK(m.missing == "vector");
  CHECK(parse_with({"--coverage", "--missing", "vector"}).missing == "vector");
}

TEST_CASE("discovery usage errors") {
  CHECK(parse_with({"-s"}).error == "--search needs words to search for");
  CHECK(parse_with({"-H"}).error == "-H needs a value");
  CHECK(parse_with({"--header="}).error == "--header needs a value");
  CHECK(parse_with({"--new", "18"}).error == "--new must be 11, 14, 17, 20, 23 or 26, not '18'");
  CHECK(parse_with({"--list", "--kind", "thing"}).error.starts_with("--kind must be one of function, "));
  CHECK(parse_with({"--kind", "class"}).error == "--kind only filters --list");
  CHECK(parse_with({"--since", "17", "sort"}).error == "--since only filters --list");
  CHECK(parse_with({"--list", "--sort", "-since"}).sort == NameOrder::SinceDesc);
  CHECK(parse_with({"-H", "vector", "--sort", "name"}).sort == NameOrder::Name);
  CHECK(parse_with({"--list", "--sort", "size"}).error == "--sort takes name, -name, since or -since, not 'size'");
  CHECK(parse_with({"sort", "--sort", "name"}).error == "--sort orders --list and -H");
  CHECK(parse_with({"-H", "vector", "--json", "--sort", "name"}).error == "'--json' and '--sort' do not go together");
  CHECK(parse_with({"-H", "vector", "sort"}).error == "--header shows a header, or filters --list");
  CHECK(parse_with({"-s", "sort", "-H", "vector"}).error == "--header shows a header, or filters --list");
  CHECK(parse_with({"--list", "sort"}).error == "unexpected 'sort'");
  CHECK(parse_with({"--list", "-s", "x"}).error == "'--list' and '-s' do not go together");
  CHECK(parse_with({"--list=yes"}).error == "--list takes no value");
  CHECK(parse_with({"x"}, Env{{{"CXXMAN_OPTS", "--list"}}}).error ==
        "CXXMAN_OPTS: '--list' is not an option you can set here");
}

TEST_CASE("run: color, width and the config file") {
  auto run_with = [](std::vector<std::string> args, Env env, Terminal term,
                     std::filesystem::path config = {}) {
    Context ctx{env.get(), term, Catalog::builtin(), config};
    Output io;
    const int code = run(args, ctx, io);
    return std::tuple(code, io.out, io.err);
  };
  const Terminal tty{true, 120, true, true};
  const Terminal pipe{false, 0, true, true};

  auto [c1, out1, e1] = run_with({"sort"}, {}, pipe);
  CHECK(c1 == 0);
  CHECK(out1.find('\x1b') == std::string::npos);  // piped: no escapes

  auto [c2, out2, e2] = run_with({"sort"}, {}, tty);
  CHECK(out2.find('\x1b') != std::string::npos);
  auto [c2b, out2b, e2b] = run_with({"sort", "--color", "never"}, {}, tty);
  // A 120-column terminal gets the 100-column maximum.
  CHECK(render::display_width(out2b.substr(0, out2b.find('\n'))) == 100);

  auto [c3, out3, e3] = run_with({"sort"}, Env{{{"NO_COLOR", "1"}}}, tty);
  CHECK(out3.find('\x1b') == std::string::npos);
  auto [c4, out4, e4] = run_with({"sort"}, Env{{{"CLICOLOR_FORCE", "1"}}}, pipe);
  CHECK(out4.find('\x1b') != std::string::npos);
  auto [c5, out5, e5] = run_with({"sort", "--color", "always"}, Env{{{"NO_COLOR", "1"}}}, pipe);
  CHECK(out5.find('\x1b') != std::string::npos);

  // OSC 8 links: color on, and a known terminal on stdout, unless set.
  const std::string osc = "\x1b]8;;";
  const Env wt{{{"WT_SESSION", "1"}}};
  auto has_links = [&](std::vector<std::string> args, const Env& env, Terminal term) {
    return std::get<1>(run_with(std::move(args), env, term)).find(osc) != std::string::npos;
  };
  CHECK(has_links({"sort"}, wt, tty));
  CHECK_FALSE(has_links({"sort"}, {}, tty));                              // unknown terminal
  CHECK_FALSE(has_links({"sort", "--no-hyperlinks"}, wt, tty));
  CHECK_FALSE(has_links({"sort", "--color", "always"}, wt, pipe));        // not a terminal
  CHECK_FALSE(has_links({"sort", "--color", "never"}, wt, tty));          // no color, no links
  CHECK(has_links({"sort"}, Env{{{"TERM_PROGRAM", "vscode"}}}, tty));

  // ASCII when the console cannot show UTF-8.
  auto [c6, out6, e6] = run_with({"sort", "--color", "never"}, {}, Terminal{true, 80, true, false});
  CHECK(out6.find("C++98 | constexpr") != std::string::npos);

  // --config init writes the file once.
  const auto dir = std::filesystem::temp_directory_path() / "cxxman-test-config";
  std::filesystem::remove_all(dir);
  const auto file = dir / "config.toml";
  auto [c7, out7, e7] = run_with({"--config", "init"}, {}, pipe, file);
  CHECK(c7 == 0);
  CHECK(std::filesystem::exists(file));
  auto [c8, out8, e8] = run_with({"--config", "init"}, {}, pipe, file);
  CHECK(c8 == 2);
  CHECK(e8.find("already exists") != std::string::npos);
  {
    std::ofstream(file, std::ios::trunc) << "width = 60\ntheme = neon\n";
  }
  auto [c9, out9, e9] = run_with({"--config"}, {}, pipe, file);
  CHECK(c9 == 0);
  const auto at = out9.find("  width ");
  REQUIRE(at != std::string::npos);
  const auto line = out9.substr(at, out9.find('\n', at) - at);
  CHECK(line.find(" 60 ") != std::string::npos);
  CHECK(line.ends_with("config"));
  CHECK(e9.find("theme must be dark, light or mono") != std::string::npos);
  // Config hyperlinks = always: links wherever color is on, even in a pipe.
  {
    std::ofstream(file, std::ios::trunc) << "hyperlinks = always\n";
  }
  CHECK(std::get<1>(run_with({"sort", "--color", "always"}, {}, pipe, file)).find(osc) != std::string::npos);
  CHECK(std::get<1>(run_with({"sort"}, {}, pipe, file)).find(osc) == std::string::npos);  // no color
  CHECK(std::get<1>(run_with({"sort", "--color", "always", "--no-hyperlinks"}, {}, pipe, file)).find(osc) ==
        std::string::npos);
  std::filesystem::remove_all(dir);
}

TEST_CASE("card modifiers (PLAN 3.2)") {
  auto e = parse_with({"sort", "-e"});
  CHECK(e.action == Action::Card);
  CHECK(e.show == Show::Examples);
  CHECK(parse_with({"--sig", "sort"}).show == Show::Signatures);
  CHECK(parse_with({"sort", "-b"}).show == Show::Brief);
  CHECK(parse_with({"sort", "--include"}).show == Show::Include);
  CHECK(parse_with({"sort", "--url"}).show == Show::Url);
  CHECK(parse_with({"sort", "-e", "--examples"}).show == Show::Examples);  // repeating is fine
  auto s = parse_with({"sort", "--support", "--std", "17", "--strict"});
  CHECK(s.show == Show::Card);
  CHECK(s.support);
  CHECK(s.settings.std == Std::Cpp17);
  CHECK(s.settings.strict);
  CHECK(parse_with({"--changelog"}).action == Action::Changelog);

  CHECK(parse_with({"sort", "-e", "--sig"}).error == "'-e' and '--sig' do not go together");
  CHECK(parse_with({"--sig"}).error == "--sig needs a name");
  CHECK(parse_with({"--support"}).error == "--support needs a name");
  CHECK(parse_with({"-s", "x", "-b"}).error == "-b only applies to a card");
  CHECK(parse_with({"--list", "--url"}).error == "--url only applies to a card");
  CHECK(parse_with({"x"}, Env{{{"CXXMAN_OPTS", "--sig"}}}).error ==
        "CXXMAN_OPTS: '--sig' is not an option you can set here");
}

TEST_CASE("--page, --card and view (PLAN 3.6)") {
  CHECK(parse_with({"sort", "--page"}).show == Show::Page);
  CHECK(parse_with({"sort", "--page", "--std", "17", "--strict", "--support"}).error.empty());
  CHECK(parse_with({"sort", "--page", "--json"}).error.empty());  // JSON ignores --page
  CHECK(parse_with({"sort", "--json", "--page"}).json);
  CHECK(parse_with({"sort", "--page", "-e"}).error == "'--page' and '-e' do not go together");
  CHECK(parse_with({"sort", "--sig", "--page"}).error == "'--sig' and '--page' do not go together");
  CHECK(parse_with({"sort", "--page", "--copy"}).error == "'--page' and '--copy' do not go together");
  CHECK(parse_with({"sort", "--page", "--card"}).error == "'--page' and '--card' do not go together");
  CHECK(parse_with({"sort", "--card", "--page"}).error == "'--card' and '--page' do not go together");
  CHECK(parse_with({"-r", "split", "--page"}).error == "--page does not apply to a recipe");
  CHECK(parse_with({"--page"}).error == "--page needs a name");

  auto card = parse_with({"sort", "--card", "-e"});
  CHECK(card.card);
  CHECK(card.show == Show::Examples);
  CHECK(parse_with({"sort"}).settings.view == NameView::Card);
  auto v = parse_with({"sort", "--view", "page"});
  CHECK(v.settings.view == NameView::Page);
  CHECK(v.settings.value_of("view") == "page");
  CHECK(parse_with({"sort"}, Env{{{"CXXMAN_OPTS", "--view page"}}}).settings.view == NameView::Page);
  CHECK(parse_with({"sort", "--view", "man"}).error == "--view: view must be card or page, not 'man'");
}

TEST_CASE("pager_keep is a config key: screen (default) or none") {
  CHECK(parse_with({"sort"}).settings.pager_keep);
  auto none = parse_with({"sort"}, {}, "pager_keep = \"none\"\n");
  CHECK_FALSE(none.settings.pager_keep);
  CHECK(none.settings.value_of("pager_keep") == "none");
  CHECK(none.settings.source_of("pager_keep") == Source::Config);
  auto bad = parse_with({"sort"}, {}, "pager_keep = \"all\"\n");
  CHECK(bad.settings.pager_keep);
  REQUIRE(bad.warnings.size() == 1);
  CHECK(bad.warnings[0] == "config.toml:1: pager_keep must be screen or none, not 'all'; using the default");
}

TEST_CASE("-S/--section (PLAN 3.6)") {
  using render::Section;
  auto s = parse_with({"sort", "-S", "throws, returns,returns"});
  CHECK(s.show == Show::Section);
  CHECK(s.sections == std::vector<Section>{Section::Returns, Section::Throws});  // page order, once
  CHECK(parse_with({"sort", "--section=see"}).sections == std::vector<Section>{Section::See});
  CHECK(parse_with({"sort", "--page", "-S", "see"}).show == Show::Section);  // --page adds nothing
  CHECK(parse_with({"sort", "-S", "see", "--page"}).show == Show::Section);
  CHECK(parse_with({"sort", "-S", "see", "--json"}).error.empty());
  CHECK(parse_with({"sort", "-S", "retruns"}).error == "unknown section 'retruns' (did you mean returns?)");
  CHECK(parse_with({"sort", "-S", "zzzzzz"}).error.starts_with("unknown section 'zzzzzz' (sections: synopsis"));
  CHECK(parse_with({"sort", "-S", ","}).error == "-S needs section names, e.g. -S returns,throws");
  CHECK(parse_with({"sort", "-S"}).error == "-S needs a value");
  CHECK(parse_with({"sort", "-S", "see", "-e"}).error == "'-S' and '-e' do not go together");
  CHECK(parse_with({"sort", "--card", "-S", "see"}).error == "'--card' and '-S' do not go together");
  CHECK(parse_with({"sort", "-S", "see", "--card"}).error == "'-S' and '--card' do not go together");
  CHECK(parse_with({"-c", "map", "set", "-S", "see"}).error == "-S does not apply to a compare");
}

TEST_CASE("man aliases -k, -f, -w and the man-section hint (PLAN 3.6)") {
  auto k = parse_with({"-k", "remove", "duplicates"});
  CHECK(k.action == Action::Search);
  CHECK(k.name == "remove duplicates");
  CHECK(parse_with({"sort", "-f"}).show == Show::Brief);
  CHECK(parse_with({"sort", "-w"}).show == Show::Url);
  CHECK(parse_with({"sort", "-f", "-b"}).error.empty());
  CHECK(parse_with({"sort", "-w", "-e"}).error == "'-w' and '-e' do not go together");
  CHECK(parse_with({"-k", "x", "-H", "vector"}).error == "--header shows a header, or filters --list");
  CHECK(parse_with({"3", "sort"}).error == "C++ names need no man section; try 'cxxman sort'");
  CHECK(parse_with({"3"}).error.empty());  // a lone number is a name to look up
  CHECK(parse_with({"10", "sort"}).action == Action::Card);
}

TEST_CASE("--json goes with a name, -s or -H, and no other card modifier") {
  CHECK(parse_with({"sort", "--json"}).json);
  CHECK(parse_with({"-s", "x", "--json"}).json);
  CHECK(parse_with({"--json", "-H", "vector"}).json);
  CHECK(parse_with({"sort", "--json", "--support"}).error.empty());
  CHECK(parse_with({"--json"}).error == "--json works with a name, -s, -r, -c or -H");
  CHECK(parse_with({"--list", "--json"}).error == "--json works with a name, -s, -r, -c or -H");
  CHECK(parse_with({"sort", "-e", "--json"}).error == "'-e' and '--json' do not go together");
  CHECK(parse_with({"sort", "--json", "--url"}).error == "'--json' and '--url' do not go together");
}

TEST_CASE("run: --help fits 40 lines of 80 columns; --changelog prints this version's section") {
  const Env env;
  Context ctx{env.get(), Terminal{false, 0, true, true}, Catalog::builtin(), {}};
  Output help;
  REQUIRE(run(std::vector<std::string>{"--help"}, ctx, help) == 0);
  std::size_t lines = 0, widest = 0;
  for (std::size_t at = 0; at < help.out.size();) {
    const auto end = help.out.find('\n', at);
    widest = std::max(widest, render::display_width(std::string_view(help.out).substr(at, end - at)));
    ++lines;
    at = end + 1;
  }
  CHECK(lines <= 40);
  CHECK(widest <= 80);

  Output log;
  REQUIRE(run(std::vector<std::string>{"--changelog"}, ctx, log) == 0);
  CHECK(log.out.starts_with("cxxman "));
  CHECK(log.out.find(data::changelog()) != std::string::npos);
}

TEST_CASE("--copy [N] and --web (PLAN 3.2)") {
  auto c = parse_with({"sort", "--copy"});
  CHECK(c.show == Show::Copy);
  CHECK(c.copy == 1);
  CHECK(parse_with({"sort", "--copy", "3"}).copy == 3);
  CHECK(parse_with({"--copy", "2", "sort"}).name == "sort");
  CHECK(parse_with({"sort", "--copy=2"}).copy == 2);
  CHECK(parse_with({"--copy", "sort"}).name == "sort");  // not a number: a name
  CHECK(parse_with({"sort", "--copy=0"}).error == "--copy takes an example number, not '0'");
  CHECK(parse_with({"sort", "--copy=x"}).error == "--copy takes an example number, not 'x'");
  CHECK(parse_with({"sort", "--copy", "--web"}).error == "'--copy' and '--web' do not go together");

  CHECK(parse_with({"sort", "--web"}).show == Show::Web);
  auto h = parse_with({"-H", "algorithm", "--web"});
  CHECK(h.action == Action::Header);
  CHECK(h.error.empty());
  CHECK(parse_with({"-H", "algorithm", "--url"}).error == "--url only applies to a card");
  CHECK(parse_with({"-s", "x", "--web"}).error == "--web only applies to a card");
}

TEST_CASE("allowed_url: only cppreference pages with plain path characters") {
  CHECK(allowed_url("https://en.cppreference.com/cpp/algorithm/sort"));
  CHECK(allowed_url("https://en.cppreference.com/cpp/header/algorithm"));
  CHECK(allowed_url("https://en.cppreference.com/cpp/utility/compare/compare_three_way_result%3Cbool%3E"));
  CHECK_FALSE(allowed_url("https://en.cppreference.com/"));
  CHECK_FALSE(allowed_url("http://en.cppreference.com/cpp/algorithm/sort"));
  CHECK_FALSE(allowed_url("https://en.cppreference.com.evil.example/x"));
  CHECK_FALSE(allowed_url("https://evil.example/https://en.cppreference.com/"));
  CHECK_FALSE(allowed_url("file:///etc/passwd"));
  CHECK_FALSE(allowed_url("https://en.cppreference.com/cpp/a b"));
  CHECK_FALSE(allowed_url("https://en.cppreference.com/cpp/a\"&calc"));
  CHECK_FALSE(allowed_url("https://en.cppreference.com/cpp/a\nb"));
  CHECK_FALSE(allowed_url("https://en.cppreference.com/cpp/a|b"));
  // Every URL the data can produce passes.
  for (const auto& n : Catalog::builtin().index)
    REQUIRE(allowed_url(std::string(cppreference_base) + std::string(n.url)));
}

TEST_CASE("--completions and the hidden --complete") {
  auto inv = parse_with({"--completions", "fish"});
  CHECK(inv.action == Action::Completions);
  CHECK(inv.shell == "fish");
  CHECK(parse_with({"--completions", "tcsh"}).error ==
        "--completions takes bash, zsh, fish or powershell, not 'tcsh'");
  CHECK(parse_with({"--completions"}).error == "--completions needs a value");
  CHECK(parse_with({"--completions", "bash", "sort"}).error == "unexpected 'sort'");
  // The prefix may be empty, missing or look like an option.
  inv = parse_with({"--complete", ""});
  CHECK(inv.action == Action::Complete);
  CHECK(inv.prefix.empty());
  CHECK(parse_with({"--complete"}).action == Action::Complete);
  CHECK(parse_with({"--complete", "--col"}).prefix == "--col");
  CHECK(parse_with({"--complete=vec"}).prefix == "vec");
  // Hidden: never a hint, never a candidate.
  CHECK(parse_with({"--completion"}).error == "unknown option '--completion' (did you mean --completions?)");
  const auto names = option_names();
  CHECK(std::ranges::find(names, "--complete") == names.end());
  CHECK(std::ranges::find(names, "-r") != names.end());
  CHECK(std::ranges::find(names, "-c") != names.end());
  CHECK(std::ranges::find(names, "-H") != names.end());
  CHECK(std::ranges::is_sorted(names));
}
