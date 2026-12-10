// What `cxxman` does with its arguments, without touching the real terminal:
// main() supplies the environment and writes the output, tests capture it.
#pragma once

#include "net/http.hpp"
#include "update/apply.hpp"
#include "model/lookup.hpp"
#include "render/layout.hpp"
#include "render/style.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cxxman::app {

struct Terminal {
  bool out_tty = false;
  std::size_t columns = 0;  // 0: unknown
  bool vt = true;           // escape codes are understood
  bool utf8 = true;         // the console shows UTF-8
  bool in_tty = false;      // stdin is a terminal (the finder needs keys)
};

struct Context {
  render::Getenv env;
  Terminal term;
  Catalog catalog;
  std::filesystem::path config_file;  // empty: none
  // One HTTPS GET for `update` (net::get), with a progress line on stderr
  // when `progress` is set; tests pass a fake. Unset: no network.
  std::function<net::Response(const std::string& url, bool progress)> http{};
  std::filesystem::path exe{};  // the running executable (`update` replaces it)
};

// `update`: a verified release that main() puts in place (PLAN §9).
struct InstallRequest {
  update::Install kind = update::Install::Archive;
  std::string bytes;    // the verified asset
  std::string version;  // "1.2.0"
  bool quiet = false;
};

// "0.9.0-dev": the version this binary reports.
std::string_view version();

// One line of the miss log in the docs/LOOKUPS.md format:
// "- 2026-12-10 · vector::reserv · ? · search\n".
std::string miss_line(std::string_view date, std::string_view name, std::string_view section);

// When main() shows `out` in the built-in pager (PLAN §4.8): Auto when it is
// taller than the terminal.
enum class Paging : std::uint8_t { Off, Auto, Always };

// How main() should draw the finder (PLAN §4.6).
struct FinderRequest {
  render::Style style;
  bool ascii = false;
  Std std = Std::Unknown;
  bool strict = false;
  bool page = false;  // view = page
};

// What run() printed, and what main() should do for it afterwards; run()
// itself never opens a browser, touches the clipboard or pages, so tests can
// see what it asked for.
struct Output {
  std::string out, err;
  std::string open_url;   // --web: a page that passed allowed_url()
  std::string clipboard;  // --copy: text for the clipboard
  std::string copied;     // --copy: "example 1 (3 lines)", for the message
  Paging page = Paging::Off;  // stdout is a terminal and --pager allows it
  // When paged: where page sections start in `out`, and for a name, the
  // other view (the page when `out` is the card, else the card) for `p`.
  render::Anchors anchors;
  std::optional<std::pair<std::string, render::Anchors>> other;
  bool out_is_page = false;
  bool keep = true;  // pager_keep = "screen": print the last screen on quit
  // Lookups that ended in a miss or a did-you-mean: (what was typed, the
  // section that should answer it). main() appends them to `miss_log`
  // (config log_misses) when it is set.
  std::vector<std::pair<std::string, std::string>> misses;
  std::string miss_log;
  std::optional<FinderRequest> finder;    // a bare `cxxman` in a terminal
  std::optional<InstallRequest> install;  // `update` found and verified a release
};

// Exit codes (PLAN §3.5): 0 ok, 1 not found, 2 ambiguous or usage, 3 internal.
int run(std::span<const std::string> args, const Context& ctx, Output& io);

// --web opens only cppreference pages, and only URLs made of the characters
// its paths use.
bool allowed_url(std::string_view url);

}  // namespace cxxman::app
