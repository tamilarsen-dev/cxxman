// The built-in pager (PLAN §4.8): long output one screen at a time. The state
// machine is apart from the terminal, so the tests drive it with keys.
#pragma once

#include "render/layout.hpp"
#include "term/keys.hpp"
#include "term/tty.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxxman::tui {

// A text to page: painted lines (escape codes allowed), each ended by '\n',
// and the lines where page sections start.
struct Doc {
  std::string text;
  render::Anchors anchors{};
};

class Pager {
 public:
  // `other`: for a name, the other of its card and page (`shown_is_page`
  // says which `shown` is); `p` switches between them and keeps the place at
  // the nearest section (PLAN M8.5).
  explicit Pager(Doc shown, std::optional<Doc> other = {}, bool shown_is_page = false);
  explicit Pager(std::string_view text) : Pager(Doc{std::string(text)}) {}
  // lines_ points into docs_.
  Pager(const Pager&) = delete;
  Pager& operator=(const Pager&) = delete;

  // Handles one key on a screen of `rows` rows; false when the pager closes.
  bool handle(const term::Key& k, std::size_t rows);

  // Everything to write for one screen: the text rows and the status line.
  std::string frame(term::Size s) const;

  // The status line as plain text, for `cols` columns.
  std::string status(term::Size s) const;

  // The text rows of the current screen, as painted, each ended by '\n'
  // (what stays in the scrollback after a direct command, PLAN M8.5).
  std::string screen(std::size_t rows) const;

  std::size_t top() const { return top_; }
  std::size_t line_count() const { return lines_.size(); }
  // Whether the page (not the card) is shown; false with one text.
  bool showing_page() const { return two_ && cur_ == 1; }

 private:
  void load(std::size_t doc);
  void toggle(std::size_t rows);
  std::size_t body(std::size_t rows) const { return rows > 1 ? rows - 1 : 1; }
  std::size_t max_top(std::size_t rows) const;
  void scroll(std::ptrdiff_t by, std::size_t rows);
  bool search(std::size_t from, bool forward, std::size_t rows);
  std::string row(std::size_t line) const;

  std::array<Doc, 2> docs_;  // [0] the only text or the card, [1] the page
  bool two_ = false;
  std::size_t cur_ = 0;
  std::array<std::optional<std::size_t>, 2> left_{};  // each text's top when `p` left it
  std::size_t arrived_ = static_cast<std::size_t>(-1);  // the top `p` arrived at
  std::vector<std::string_view> lines_;  // of docs_[cur_], as painted
  std::vector<std::string> plain_;       // without escape codes
  std::vector<std::string> folded_;      // plain_, ASCII-lowercased, for search
  std::size_t top_ = 0;
  std::size_t match_ = static_cast<std::size_t>(-1);  // the line of the last search hit
  bool typing_ = false;  // reading a search after '/'
  std::string input_;    // what is typed after '/'
  std::string query_;    // the active search, lowercased
  std::string message_;  // shown once in the status line
};

// Shows `p` on `tty` until the user quits (q, Esc, Ctrl-C) or the input goes
// away. `tty` is already full-screen; the caller restores it. Returns the
// rows the pager last had.
std::size_t page(term::Tty& tty, Pager& p);

}  // namespace cxxman::tui
