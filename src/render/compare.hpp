// The compare layout (PLAN §4.5): `cxxman -c map unordered_map`.
#pragma once

#include "model/lookup.hpp"
#include "render/card.hpp"
#include "render/layout.hpp"

#include <cstddef>

namespace cxxman::render {

// Below this width a compare is a stacked list instead of a table; it is
// also stacked when a column could not hold its longest word.
inline constexpr std::size_t min_table_width = 70;

// The title, a box table (one column per subject, cells wrap) or the stacked
// list, and the verdicts.
Block compare(const Catalog& cat, const Compare& c, const Options& o);

}  // namespace cxxman::render
