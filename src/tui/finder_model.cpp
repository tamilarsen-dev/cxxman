#include "tui/finder_model.hpp"

#include "search/fuzzy.hpp"
#include "search/search.hpp"

#include <algorithm>
#include <string>

namespace cxxman::tui {

namespace {

using K = Item::Kind;

// Cards first, then recipes and compares, then index names (as §8.3 ties).
int rank_of(K k) {
  switch (k) {
    case K::Card: return 0;
    case K::Recipe: case K::Compare: return 1;
    case K::Name: return 2;
    case K::Header: break;
  }
  return 3;
}

std::string_view trim(std::string_view s) {
  while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
  while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
  return s;
}

bool starts_with_std(std::string_view s) {
  if (s.size() < 5) return false;
  std::string head(s.substr(0, 5));
  for (char& c : head)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return head == "std::";
}

}  // namespace

Scope scope_of(std::string_view query, Scope chosen) {
  const std::string_view q = trim(query);
  if (q.starts_with('<')) return Scope::Headers;
  if (q.starts_with('#')) return Scope::Recipes;
  if (q.starts_with('=')) return Scope::Compares;
  return chosen;
}

std::string_view bare_query(std::string_view query) {
  std::string_view q = trim(query);
  if (q.starts_with('<') || q.starts_with('#') || q.starts_with('=')) q = trim(q.substr(1));
  return q;
}

FinderModel::FinderModel(const Catalog& cat) : cat_(&cat) {
  auto add = [&](K kind, std::int32_t index, std::string_view name, std::string_view header) {
    items_.push_back({kind, index, name, header});
    return static_cast<std::int32_t>(items_.size() - 1);
  };
  entry_item_.resize(cat.entries.size());
  for (std::size_t i = 0; i < cat.entries.size(); ++i)
    entry_item_[i] = add(K::Card, static_cast<std::int32_t>(i), cat.entries[i].id, cat.entries[i].header);
  recipe_item_.resize(cat.recipes.size());
  for (std::size_t i = 0; i < cat.recipes.size(); ++i)
    recipe_item_[i] = add(K::Recipe, static_cast<std::int32_t>(i), cat.recipes[i].id, {});
  compare_item_.resize(cat.compares.size());
  for (std::size_t i = 0; i < cat.compares.size(); ++i)
    compare_item_[i] = add(K::Compare, static_cast<std::int32_t>(i), cat.compares[i].id, {});
  // Index names without a card, once each (a card stands for the names it covers).
  for (std::size_t i = 0; i < cat.index.size(); ++i) {
    const IndexName& n = cat.index[i];
    if (n.entry >= 0) continue;
    auto it = std::ranges::lower_bound(names_, n.name, {}, &KeyRef::key);
    if (it != names_.end() && it->key == n.name) continue;
    const auto item = static_cast<std::uint32_t>(add(K::Name, static_cast<std::int32_t>(i), n.name, n.header));
    names_.insert(it, {n.name, item});
  }
  headers_from_ = items_.size();
  std::vector<std::string_view> headers;
  for (const auto& n : known_names(cat)) headers.push_back(n.header);
  for (const auto& h : cat.headers) headers.push_back(h.header);
  std::ranges::sort(headers);
  const auto dup = std::ranges::unique(headers);
  headers.erase(dup.begin(), dup.end());
  for (auto h : headers) add(K::Header, -1, h, {});

  for (const Key& k : cat.keys) {
    std::int32_t item = -1;
    const auto i = static_cast<std::size_t>(k.index);
    switch (k.target) {
      case Target::Entry: item = entry_item_[i]; break;
      case Target::Recipe: item = recipe_item_[i]; break;
      case Target::Compare: item = compare_item_[i]; break;
      case Target::Index: {
        if (cat.index[i].entry >= 0) break;
        auto it = std::ranges::lower_bound(names_, cat.index[i].name, {}, &KeyRef::key);
        if (it != names_.end() && it->key == cat.index[i].name) item = static_cast<std::int32_t>(it->item);
        break;
      }
    }
    if (item >= 0) keys_.push_back({k.key, static_cast<std::uint32_t>(item)});
  }
  for (std::size_t i = headers_from_; i < items_.size(); ++i)
    keys_.push_back({items_[i].name, static_cast<std::uint32_t>(i)});

  // The name items of each header: a card stands for its index rows.
  for (std::size_t i = 0; i < cat.index.size(); ++i) {
    const IndexName& n = cat.index[i];
    std::int32_t item = -1;
    if (n.entry >= 0) {
      item = entry_item_[static_cast<std::size_t>(n.entry)];
    } else if (auto it = std::ranges::lower_bound(names_, n.name, {}, &KeyRef::key);
               it != names_.end() && it->key == n.name) {
      item = static_cast<std::int32_t>(it->item);
    }
    if (item >= 0) by_header_[n.header].push_back(static_cast<std::uint32_t>(item));
  }
  for (std::size_t i = 0; i < cat.entries.size(); ++i)
    by_header_[cat.entries[i].header].push_back(static_cast<std::uint32_t>(entry_item_[i]));
  for (auto& [header, list] : by_header_) {
    std::ranges::sort(list, [&](std::uint32_t a, std::uint32_t b) {
      return goes_before(items_[a].name, Std::Unknown, items_[b].name, Std::Unknown, NameOrder::Name) ||
             (items_[a].name == items_[b].name && a < b);
    });
    const auto twice = std::ranges::unique(list);
    list.erase(twice.begin(), twice.end());
  }
}

Std FinderModel::since(std::uint32_t i) const {
  const Item& it = items_[i];
  const auto at = static_cast<std::size_t>(it.index);
  switch (it.kind) {
    case K::Card: return cat_->entries[at].since;
    case K::Name: return cat_->index[at].since;
    case K::Recipe: case K::Compare: case K::Header: break;
  }
  return Std::Unknown;
}

void FinderModel::sort(std::vector<Match>& ms, NameOrder o) const {
  std::ranges::stable_sort(ms, [&](const Match& a, const Match& b) {
    return goes_before(items_[a.item].name, since(a.item), items_[b.item].name, since(b.item), o);
  });
}

template <class Wanted>
std::vector<Match> FinderModel::rank(std::string_view q, Wanted wanted) const {
  std::vector<Match> out;
  if (q.empty()) {
    for (std::uint32_t i = 0; i < items_.size(); ++i)
      if (wanted(i)) out.push_back({i, 0});
    return out;
  }
  std::vector<int> best(items_.size(), 0);
  for (const auto& k : keys_) {
    if (!wanted(k.item)) continue;
    best[k.item] = std::max(best[k.item], search::fuzzy_score(q, k.key));
  }
  for (std::size_t i = 0; i < best.size(); ++i)
    if (best[i] > 0) out.push_back({static_cast<std::uint32_t>(i), best[i]});
  std::ranges::sort(out, [&](const Match& a, const Match& b) {
    if (a.score != b.score) return a.score > b.score;
    const Item &x = items_[a.item], &y = items_[b.item];
    if (rank_of(x.kind) != rank_of(y.kind)) return rank_of(x.kind) < rank_of(y.kind);
    if (x.name.size() != y.name.size()) return x.name.size() < y.name.size();
    return x.name < y.name;
  });
  return out;
}

std::vector<Match> FinderModel::tasks(std::string_view q) const {
  std::vector<Match> out;
  for (const auto& h : search::search(*cat_, q, 100)) {
    std::int32_t item = -1;
    const auto i = static_cast<std::size_t>(h.index);
    switch (h.target) {
      case Target::Entry: item = entry_item_[i]; break;
      case Target::Recipe: item = recipe_item_[i]; break;
      case Target::Compare: item = compare_item_[i]; break;
      case Target::Index: {
        auto it = std::ranges::lower_bound(names_, cat_->index[i].name, {}, &KeyRef::key);
        if (it != names_.end() && it->key == cat_->index[i].name) item = static_cast<std::int32_t>(it->item);
        break;
      }
    }
    if (item >= 0) out.push_back({static_cast<std::uint32_t>(item), h.score});
  }
  return out;
}

std::size_t FinderModel::header_size(std::string_view header) const {
  const auto it = by_header_.find(header);
  return it == by_header_.end() ? 0 : it->second.size();
}

std::vector<Match> FinderModel::in_header(std::string_view header, std::string_view query) const {
  const auto it = by_header_.find(header);
  if (it == by_header_.end()) return {};
  const std::vector<std::uint32_t>& list = it->second;
  const std::string_view q = trim(query);
  if (q.empty()) {
    std::vector<Match> out;
    for (auto i : list) out.push_back({i, 0});
    return out;
  }
  std::vector<char> in(items_.size(), 0);
  for (auto i : list) in[i] = 1;
  return rank(q, [&](std::uint32_t i) { return in[i] != 0; });
}

std::vector<Match> FinderModel::find(std::string_view query, Scope scope) const {
  scope = scope_of(query, scope);
  std::string_view q = bare_query(query);
  auto only = [&](K kind) { return [this, kind](std::uint32_t i) { return items_[i].kind == kind; }; };
  auto name = [this](std::uint32_t i) { return items_[i].kind == K::Card || items_[i].kind == K::Name; };
  switch (scope) {
    case Scope::Headers:
      if (q.ends_with('>')) q.remove_suffix(1);
      return rank(q, only(K::Header));
    case Scope::Recipes: return rank(q, only(K::Recipe));
    case Scope::Compares: return rank(q, only(K::Compare));
    case Scope::Names:
    case Scope::All: break;
  }
  if (q.find(' ') != std::string_view::npos) {
    auto out = tasks(q);
    if (scope == Scope::Names) std::erase_if(out, [&](const Match& m) { return !name(m.item); });
    return out;
  }
  if (starts_with_std(q)) q.remove_prefix(5);
  if (scope == Scope::Names) return rank(q, name);
  return rank(q, [this](std::uint32_t i) { return items_[i].kind != K::Header; });
}

}  // namespace cxxman::tui
