// The man-style page (`--page`, PLAN §4.11): the same entry as the card, with
// man sections.
#pragma once

#include "model/lookup.hpp"
#include "render/card.hpp"
#include "render/layout.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace cxxman::render {

// The page of a card. `also` lists members of other classes with the same name.
Block page(const Catalog& cat, const Entry& e, std::span<const std::string_view> also,
           const Options& o);

// The page of a name without a card: its title, SYNOPSIS from the declarations
// (when there are any) and "No page yet. Full reference: <url>". A name in
// several headers gets the index-only card, which lists them.
Block index_page(const Catalog& cat, std::span<const std::int32_t> rows,
                 std::span<const std::string_view> also, const Options& o);

}  // namespace cxxman::render
