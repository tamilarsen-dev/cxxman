// What the finder can show and how a query ranks it (PLAN §4.6), apart from
// any terminal: built once from the catalog, queried on every keystroke.
#pragma once

#include "model/lookup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

namespace cxxman::tui {

struct Item {
  enum class Kind : std::uint8_t { Card, Name, Recipe, Compare, Header };
  Kind kind = Kind::Card;
  std::int32_t index = -1;   // into entries, index (its first row), recipes or compares; -1 for Header
  std::string_view name{};   // what the list shows and what opens it
  std::string_view header{};  // Card, Name: its header; else empty
};

struct Match {
  std::uint32_t item = 0;
  int score = 0;
};

// What the finder lists (PLAN M8.5): Ctrl-T cycles them in this order.
enum class Scope : std::uint8_t { All, Names, Headers, Recipes, Compares };
inline constexpr std::array<std::string_view, 5> scope_names{"All", "Names", "Headers", "Recipes", "Compares"};

// The scope a query's prefix picks ('<' headers, '#' recipes, '=' compares),
// else `chosen`.
Scope scope_of(std::string_view query, Scope chosen);

// The query without spaces around it and without its scope prefix.
std::string_view bare_query(std::string_view query);

class FinderModel {
 public:
  explicit FinderModel(const Catalog& cat);

  // Ranked matches in `scope`, best first; a prefix in the query picks the
  // scope instead (scope_of). In All and Names, a query with a space inside
  // uses task search (§8.3); otherwise the fuzzy scorer (§8.2) over every
  // name and alias. An empty query lists cards, recipes, compares, then
  // names, each A to Z.
  std::vector<Match> find(std::string_view query, Scope scope = Scope::All) const;

  // The names of `header` (cards and card-less names), A to Z, or ranked by
  // `query` like find(): the finder's header drill-down.
  std::vector<Match> in_header(std::string_view header, std::string_view query) const;
  // How many items in_header(header, "") lists.
  std::size_t header_size(std::string_view header) const;

  // Reorders `ms` by name or standard (NameOrder); stable.
  void sort(std::vector<Match>& ms, NameOrder o) const;

  const Item& item(std::uint32_t i) const { return items_[i]; }
  // The standard an item arrived in: a card's or a name's; else unknown.
  Std since(std::uint32_t i) const;
  std::size_t size() const { return headers_from_; }  // every item but headers

 private:
  struct KeyRef {
    std::string_view key;
    std::uint32_t item;
  };
  // `wanted(item)`: whether an item may match. Defined and used in the .cpp.
  template <class Wanted>
  std::vector<Match> rank(std::string_view q, Wanted wanted) const;
  std::vector<Match> tasks(std::string_view q) const;

  const Catalog* cat_;
  std::vector<Item> items_;  // cards, recipes, compares, names, then headers
  std::size_t headers_from_ = 0;
  std::vector<KeyRef> keys_;   // every key of every item, header names last
  std::vector<KeyRef> names_;  // index names without a card, sorted, -> item
  std::vector<std::int32_t> entry_item_, recipe_item_, compare_item_;  // index -> item
  std::map<std::string_view, std::vector<std::uint32_t>> by_header_;  // header -> its name items
};

}  // namespace cxxman::tui
