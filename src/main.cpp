// Entry point: wires the real environment and terminal into app::run.
#include "app/app.hpp"
#include "net/http.hpp"
#include "sys/browser.hpp"
#include "sys/clipboard.hpp"
#include "sys/paths.hpp"
#include "update/apply.hpp"
#include "term/terminal.hpp"
#include "term/tty.hpp"
#include "tui/finder.hpp"
#include "tui/finder_model.hpp"
#include "tui/pager.hpp"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace cxxman;

// Shows `io.out` in the built-in pager when run() allowed it and it does not
// fit on the screen (PLAN §4.8). Once shown, io.out becomes the last screen
// with pager_keep (printed after the terminal is restored), else empty.
void page(app::Output& io, const term::Info& t) {
  if (io.page == app::Paging::Off || io.out.empty()) return;
  const auto lines = static_cast<std::size_t>(std::ranges::count(io.out, '\n'));
  if (io.page == app::Paging::Auto && (t.rows == 0 || lines < t.rows)) return;
  std::string kept;
  {
    auto tty = term::open_fullscreen();  // restores the terminal when it goes
    if (!tty) return;
    std::optional<tui::Doc> other;
    if (io.other) other = tui::Doc{std::move(io.other->first), std::move(io.other->second)};
    tui::Pager p(tui::Doc{std::move(io.out), std::move(io.anchors)}, std::move(other), io.out_is_page);
    io.out.clear();  // moved into the pager
    const std::size_t rows = tui::page(*tty, p);
    if (io.keep) kept = p.screen(rows);
  }
  io.out = std::move(kept);
}

// The interactive finder (PLAN §4.6); false when there is no terminal to
// draw on. Ctrl-O leaves its text in io.out to print.
bool finder(const app::FinderRequest& r, const Catalog& cat, app::Output& io) {
  auto tty = term::open_fullscreen();  // restores the terminal when it goes
  if (!tty) return false;
  const tui::FinderModel model(cat);
  tui::Finder f(cat, model, {r.style, r.ascii, r.std, r.strict, r.page});
  tui::Effects fx;
  fx.copy = [&](const std::string& text) {
    if (sys::copy(text)) return tui::Effects::Copied::Clipboard;
    tty->write(sys::osc52(text));
    return tui::Effects::Copied::Terminal;
  };
  fx.open = [](const std::string& url) { return app::allowed_url(url) && sys::open_url(url); };
  io.out = tui::session(*tty, f, fx);
  return true;
}

// PLAN §9: once, if v0.3's SQLite page cache is still there, say where it
// is; never delete it. A marker in the config directory records the note.
void legacy_cache_note(const app::Context& ctx) {
  namespace fs = std::filesystem;
  if (ctx.config_file.empty()) return;
  std::error_code ec;
  const fs::path marker = ctx.config_file.parent_path() / "v0.3-cache-note";
  if (fs::exists(marker, ec)) return;
  const fs::path cache = sys::legacy_cache(ctx.env);
  if (cache.empty() || !fs::exists(cache, ec)) return;
  const auto shown = cache.u8string();
  std::fprintf(stderr, "cxxman: v0.3 left its page cache at %s; v1 does not use it, so you can delete it\n",
               reinterpret_cast<const char*>(shown.c_str()));
  fs::create_directories(marker.parent_path(), ec);
  std::ofstream(marker) << "shown\n";
}

// Config log_misses (PLAN M8.5): one line per miss, appended to the file,
// which cxxman never reads. A file it cannot write gets one warning.
void log_misses(app::Output& io) {
  if (io.miss_log.empty() || io.misses.empty()) return;
  const std::filesystem::path path(std::u8string(io.miss_log.begin(), io.miss_log.end()));
  std::ofstream f(path, std::ios::binary | std::ios::app);
  const std::string date = sys::today();
  for (const auto& [name, section] : io.misses) f << app::miss_line(date, name, section);
  if (!f) io.err += "cxxman: cannot write the miss log " + io.miss_log + "\n";
}

}  // namespace

int main(int argc, char** argv) {
  term::Console console;  // restored on every exit path below

  app::Context ctx;
  ctx.env = [](const char* name) { return sys::getenv(name); };
  const auto& t = console.info();
  ctx.term = {t.out_tty, t.columns, t.vt, t.utf8, t.in_tty};
  ctx.catalog = Catalog::builtin();
  ctx.config_file = sys::config_file(ctx.env);
  ctx.exe = sys::self_path();
  if (!ctx.exe.empty()) update::remove_leftover(ctx.exe);  // a portable update's cxxman.old.exe
  legacy_cache_note(ctx);
  // PLAN §9: one progress line on stderr, only on a terminal, for real downloads.
  ctx.http = [err_tty = t.err_tty, utf8 = t.utf8](const std::string& url, bool progress) {
    bool shown = false;
    net::Progress line;
    if (progress && err_tty)
      line = [&](std::size_t done, std::size_t total) {
        if (total < 64 * 1024) return;
        std::fprintf(stderr, "\rdownloading %.1f MB%s %3d%%", static_cast<double>(total) / 1e6,
                     utf8 ? "\xE2\x80\xA6" : "...", static_cast<int>(done * 100 / total));
        shown = true;
      };
    net::Response r = net::get(url, "cxxman/" + std::string(app::version()), line);
    if (shown) std::fprintf(stderr, "\r%40s\r", "");
    return r;
  };

  const std::vector<std::string> args(argv + 1, argv + argc);
  app::Output io;
  int code = 0;
  try {
    code = app::run(args, ctx, io);
  } catch (const std::exception& e) {
    io.err += std::string("cxxman: internal error: ") + e.what() + "\n";
    code = 3;
  }
  log_misses(io);
  // What run() asked for but does not do itself (PLAN §4.9, --web).
  if (io.install) {
    const auto& r = *io.install;
    const update::Applied done = update::apply(r.kind, r.bytes, ctx.exe, r.version, r.quiet);
    if (done.error.empty()) {
      io.out += done.message;
    } else {
      io.err += "cxxman: update failed: " + done.error + "\n";
      code = 4;
    }
  }
  if (!io.open_url.empty() && !sys::open_url(io.open_url)) {
    io.err += "cxxman: could not open a browser; the page is " + io.open_url + "\n";
    code = 1;
  }
  if (!io.clipboard.empty()) {
    if (sys::copy(io.clipboard)) {
      io.err += "copied " + io.copied + "\n";
    } else if (t.out_tty) {
      // No clipboard tool: ask the terminal (works over SSH in most).
      io.out += sys::osc52(io.clipboard);
      io.err += "sent " + io.copied + " to the terminal's clipboard (OSC 52)\n";
    } else {
      io.err += "cxxman: no clipboard tool found (wl-copy, xclip or xsel)\n";
      code = 1;
    }
  }
  try {
    if (io.finder && !finder(*io.finder, ctx.catalog, io)) {
      io.err += "cxxman: cannot open the terminal for the finder; try 'cxxman --help'\n";
      code = 2;
    }
    page(io, t);
  } catch (const std::exception& e) {  // the terminal is restored by now
    io.err += std::string("cxxman: internal error: ") + e.what() + "\n";
    code = 3;
  }
  // A reader that went away (cxxman sort | head -1) is not an error.
  // After the pager, io.out holds the kept screen (or nothing).
  if (!term::write_out(io.out)) return 0;
  term::write_err(io.err);
  return code;
}
