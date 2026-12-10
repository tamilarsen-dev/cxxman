// The interactive finder (PLAN §4.6): a query line, the ranked list and a
// preview. The state and the frames it draws are apart from any terminal, so
// the tests drive it with keys and read its rows.
#pragma once

#include "model/lookup.hpp"
#include "render/card.hpp"
#include "render/style.hpp"
#include "term/keys.hpp"
#include "term/tty.hpp"
#include "tui/finder_model.hpp"
#include "tui/pager.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxxman::tui {

struct FinderSettings {
  render::Style style;       // colors of the rows
  bool ascii = false;        // no Unicode symbols or box drawing
  Std std = Std::Unknown;    // --std for the preview
  bool strict = false;       // --strict for the preview
  bool page = false;         // view = page: the preview starts as the page
};

class Finder {
 public:
  // What a key asks for beyond moving and typing; the caller carries it out.
  enum class Action : std::uint8_t { None, Quit, Open, Print, Copy, Web };
  // The list order (Ctrl-R cycles it, PLAN M8.5).
  enum class Order : std::uint8_t { Relevance, Name, NameDesc, Newest };

  // `cat` and `model` must outlive the finder.
  Finder(const Catalog& cat, const FinderModel& model, FinderSettings s);

  // Handles one key on a screen of size `s`.
  Action handle(const term::Key& k, term::Size s);

  // One painted string per screen row, top first.
  std::vector<std::string> frame(term::Size s);

  // The column (from 1) of the cursor on the query line.
  std::size_t cursor_column() const;

  const std::string& query() const { return query_; }
  std::size_t match_count() const { return matches_.size(); }
  // The selected item, or null when nothing matches.
  const Item* selected() const;
  // Whether the preview shows only the examples (Ctrl-E).
  bool examples() const { return examples_; }
  // Whether the preview shows the page instead of the card (Ctrl-G).
  bool page() const { return page_; }
  Std standard() const { return settings_.std; }
  // What is listed: the query's prefix scope, else the Ctrl-T one; Headers
  // while a header's names are listed.
  Scope scope() const;
  // The order in use: the Ctrl-R one, else relevance with a query and A to Z
  // without one.
  Order order() const;
  // The header whose names are listed (Enter on a header), or "".
  std::string_view drill() const { return drill_; }

  // The selected item in full, painted, for the pager and Ctrl-O: what
  // `cxxman <name>` prints (its examples after Ctrl-E). "" when nothing is
  // selected.
  std::string text(std::size_t width) const;
  // The selected item for the pager (Enter): what text() gives and, for a
  // card or a name (not its examples), the other of card and page for `p`.
  struct Views {
    Doc shown;
    std::optional<Doc> other;
    bool page = false;  // `shown` is the page
  };
  Views views(std::size_t width) const;
  // Example 1 of the selected card or variant 1 of the selected recipe
  // (Ctrl-Y), with "example 1 (3 lines)" for the message; empty when there is
  // none.
  std::pair<std::string, std::string> example() const;
  // The cppreference page of the selection (Ctrl-W); "" when it has none.
  std::string url() const;
  // A message shown once in place of the key help.
  void notice(std::string message) { notice_ = std::move(message); }

 private:
  enum class Mode : std::uint8_t { Side, Stacked, List };
  struct Layout {
    Mode mode = Mode::List;
    std::size_t list_rows = 0, list_w = 0, preview_rows = 0, preview_w = 0;
  };
  Layout layout(term::Size s) const;
  void requery();
  void move(std::ptrdiff_t by, std::size_t rows);
  void enter_header(std::string_view header);
  void leave_header();
  render::Line prompt(std::size_t cols) const;
  render::Line scope_bar(std::size_t cols) const;
  render::Line help(std::size_t cols) const;
  std::vector<render::Line> list(std::size_t rows, std::size_t width) const;
  const std::vector<render::Line>& preview(std::size_t width);
  render::Block block(const Item& it, std::size_t width, bool page) const;
  std::string paint(const render::Line& line) const;

  const Catalog* cat_;
  const FinderModel* model_;
  FinderSettings settings_;
  std::vector<NameInfo> known_;                       // for header previews
  std::map<std::string_view, std::size_t> per_header_;  // names per header
  std::array<std::size_t, scope_names.size()> scope_total_{};  // items per scope

  std::string query_;
  Scope scope_ = Scope::All;     // Ctrl-T
  std::optional<Order> order_;   // Ctrl-R; unset: order() picks
  std::string_view drill_;       // the header whose names are listed
  std::size_t drill_total_ = 0;  // its names
  std::string saved_query_;      // the query to go back to from the header
  std::vector<Match> matches_;
  std::size_t sel_ = 0, top_ = 0;
  std::optional<bool> preview_on_;  // unset: on when the screen is 60+ wide
  bool examples_ = false;
  bool page_ = false;
  std::string notice_;

  // The preview of one item at one width, kept until either changes.
  struct Cached {
    std::uint32_t item = 0;
    std::size_t width = 0;
    Std std = Std::Unknown;
    bool examples = false;
    bool page = false;
    bool valid = false;
  } cached_;
  std::vector<render::Line> preview_lines_;
};

// What the finder asks of the system, so tests can stand in for it.
struct Effects {
  enum class Copied : std::uint8_t { No, Clipboard, Terminal };
  std::function<Copied(const std::string&)> copy;  // text -> where it went
  std::function<bool(const std::string&)> open;    // URL -> opened
};

// The whole interactive session (PLAN §4.6): Enter pages the selection and
// returns to the finder on q; Ctrl-Y and Ctrl-W go through `fx` and report in
// the help line; Esc, Ctrl-C or the input going away end it with "", and
// Ctrl-O ends it with the text to print after the terminal is restored.
std::string session(term::Tty& tty, Finder& f, const Effects& fx);

// Shows the finder on `tty` until a key asks for an action (Open, Print,
// Copy, Web, Quit) or the input goes away (Quit). The query and selection
// stay in `f`, so calling it again returns to the same place.
Finder::Action run(term::Tty& tty, Finder& f);

}  // namespace cxxman::tui
