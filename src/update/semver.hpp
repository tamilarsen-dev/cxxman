// Semantic versions (semver.org 2.0.0) for `update` (PLAN §9).
#pragma once

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace cxxman::update {

struct Version {
  std::uint32_t major = 0, minor = 0, patch = 0;
  std::string pre{};  // pre-release identifiers ("rc.1"); empty for a release

  bool prerelease() const noexcept { return !pre.empty(); }
  std::string str() const;  // "1.2.0-rc.1"
};

// "1.2.0", "v1.2.0", "1.2.0-rc.1", "1.2.0+build" (build metadata is ignored).
// Leading zeros, missing parts and empty identifiers are rejected.
std::optional<Version> parse_version(std::string_view text);

// SemVer precedence: numeric parts, then a release above its pre-releases,
// then pre-release identifiers left to right.
std::strong_ordering compare(const Version& a, const Version& b);

}  // namespace cxxman::update
