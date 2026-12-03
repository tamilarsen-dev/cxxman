// The recipe layout (PLAN §4.5): `cxxman -r split string`.
#pragma once

#include "model/lookup.hpp"
#include "render/card.hpp"
#include "render/layout.hpp"

namespace cxxman::render {

// Title, summary, each variant with its standard and code, the gotchas and
// the names it uses (links when they have a card). --std marks newer
// variants; --strict hides them.
Block recipe(const Catalog& cat, const Recipe& r, const Options& o);

}  // namespace cxxman::render
