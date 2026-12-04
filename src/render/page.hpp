// The man-style page (`--page`, PLAN §4.11): the same entry as the card, with
// man sections.
#pragma once

#include "model/lookup.hpp"
#include "render/card.hpp"
#include "render/layout.hpp"
#include "render/section.hpp"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace cxxman::render {

// The declarations of a card (PLAN §5.9): those of its id, then of its
// aliases, from the index rows of its header.
std::vector<Decl> declarations_of(const Catalog& cat, const Entry& e);

// The page of a card. `also` lists members of other classes with the same name.
Block page(const Catalog& cat, const Entry& e, std::span<const std::string_view> also,
           const Options& o);

// The page of a name without a card: its title, SYNOPSIS from the declarations
// (when there are any) and "No page yet. Full reference: <url>". A name in
// several headers gets the index-only card, which lists them.
Block index_page(const Catalog& cat, std::span<const std::int32_t> rows,
                 std::span<const std::string_view> also, const Options& o);

// -S: only the `want` sections of the page, in page order. One section gets a
// one-line title ("std::sort — returns"), several the card's title block.
// `missing` gets the asked-for sections the item does not have; the result
// is empty when it has none of them.
Block sections(const Catalog& cat, const Entry& e, std::span<const Section> want,
               std::vector<Section>& missing, const Options& o);
Block index_sections(const IndexName& n, std::span<const Section> want,
                     std::vector<Section>& missing, const Options& o);

}  // namespace cxxman::render
