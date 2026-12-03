// A tiny catalog with two classes that share a member name, for the
// ambiguity cases the real content cannot show yet (PLAN §12.1, M2), and a
// card with support data.
#pragma once

#include "model/lookup.hpp"

#include <algorithm>
#include <string_view>
#include <tuple>
#include <vector>

namespace fixture {

using namespace cxxman;

inline const Signature string_sig[] = {{"basic_string<CharT>", "", Std::Unknown}};
inline const Signature vector_sig[] = {{"vector<T>", "", Std::Unknown}};
inline const Signature size_sig[] = {{"size() -> size_type", "", Std::Unknown}};

// Sorted by id, like the generated table.
inline const Entry entries[] = {
    {.id = "string", .name = "std::string", .header = "string", .summary = "A string.",
     .url = "string/basic_string", .kind = Kind::Class, .since = Std::Cpp98, .signatures = string_sig},
    {.id = "string::size", .name = "std::string::size", .header = "string",
     .summary = "Number of characters.", .url = "string/basic_string/size", .parent = "string",
     .kind = Kind::Member, .since = Std::Cpp98, .signatures = size_sig},
    {.id = "vector", .name = "std::vector", .header = "vector", .summary = "A vector.",
     .url = "container/vector", .kind = Kind::Class, .since = Std::Cpp98,
     // Made-up support data: the seed cards have none yet (PLAN §4.3).
     .support = {.gcc = "13", .clang = "17", .msvc = "19.29", .ftm = "__cpp_lib_fixture"},
     .signatures = vector_sig},
    {.id = "vector::size", .name = "std::vector::size", .header = "vector",
     .summary = "Number of elements.", .url = "container/vector/size", .parent = "vector",
     .kind = Kind::Member, .since = Std::Cpp98, .signatures = size_sig},
};

inline const IndexName index[] = {
    {"string", "string", "string/basic_string", Kind::Class, Std::Cpp98, 0},
    {"vector", "vector", "container/vector", Kind::Class, Std::Cpp98, 2},
};

// Made-up compares: three subjects whose cells wrap, and one whose long word
// cannot fit a column at 80 (the stacked form, PLAN §4.5).
inline const std::string_view three_subjects[] = {"string", "vector", "list"};
inline const std::string_view row1[] = {"contiguous characters", "contiguous elements", "nodes linked both ways"};
inline const std::string_view row2[] = {"O(1) at the end, amortized", "O(1) at the end, amortized", "O(1) anywhere with an iterator"};
inline const std::string_view row3[] = {"all on reallocation", "all on reallocation", "only the erased ones"};
inline const Row three_rows[] = {{"Layout", row1}, {"Insert", row2}, {"Invalidation", row3}};
inline const std::string_view three_verdicts[] = {
    "Use string for text, vector for everything else, list almost never: its nodes cost a pointer pair "
    "each."};
inline const std::string_view two_subjects[] = {"string", "vector"};
inline const std::string_view long_row[] = {"std::basic_string<char,std::char_traits<char>>",
                                            "std::vector<char,std::allocator<char>>::iterator"};
inline const std::string_view short_row[] = {"characters", "elements"};
inline const Row long_rows[] = {{"Type", long_row}, {"Holds", short_row}, {"Layout", short_row}};
inline const std::string_view long_verdicts[] = {"Prefer the short names."};

inline const Compare compares[] = {
    {.id = "string-vs-vector", .title = "string vs vector (long words)", .subjects = two_subjects,
     .verdicts = long_verdicts, .rows = long_rows},
    {.id = "string-vs-vector-vs-list", .title = "string vs vector vs list", .subjects = three_subjects,
     .verdicts = three_verdicts, .rows = three_rows},
};

// All names are lowercase, so each key is its own folded form.
inline Catalog catalog() {
  static const std::vector<Key> keys = [] {
    std::vector<Key> k;
    for (std::int32_t i = 0; i < 4; ++i) k.push_back({entries[i].id, entries[i].id, Target::Entry, i});
    for (std::int32_t i = 0; i < 2; ++i) k.push_back({index[i].name, index[i].name, Target::Index, i});
    std::ranges::sort(k, [](const Key& a, const Key& b) {
      return std::tie(a.folded, a.key, a.target, a.index) < std::tie(b.folded, b.key, b.target, b.index);
    });
    return k;
  }();
  return {entries, index, keys, {}, compares};
}

}  // namespace fixture
