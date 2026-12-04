#include "update/semver.hpp"

#include <algorithm>
#include <charconv>
#include <vector>

namespace cxxman::update {

namespace {

bool digits(std::string_view s) {
  return !s.empty() && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; });
}

std::optional<std::uint32_t> number(std::string_view s) {
  if (!digits(s) || (s.size() > 1 && s.front() == '0')) return std::nullopt;
  std::uint32_t n = 0;
  auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), n);
  if (ec != std::errc{} || end != s.data() + s.size()) return std::nullopt;
  return n;
}

std::vector<std::string_view> split(std::string_view s, char sep) {
  std::vector<std::string_view> out;
  std::size_t start = 0;
  while (true) {
    const auto at = s.find(sep, start);
    out.push_back(s.substr(start, at == std::string_view::npos ? std::string_view::npos : at - start));
    if (at == std::string_view::npos) return out;
    start = at + 1;
  }
}

bool identifier(std::string_view id) {
  if (id.empty()) return false;
  if (digits(id)) return id.size() == 1 || id.front() != '0';
  return std::ranges::all_of(id, [](char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-';
  });
}

}  // namespace

std::string Version::str() const {
  std::string s = std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
  if (!pre.empty()) s += "-" + pre;
  return s;
}

std::optional<Version> parse_version(std::string_view text) {
  if (text.starts_with('v')) text.remove_prefix(1);
  if (const auto plus = text.find('+'); plus != std::string_view::npos) {
    for (auto id : split(text.substr(plus + 1), '.'))
      if (id.empty()) return std::nullopt;
    text = text.substr(0, plus);
  }
  Version v;
  if (const auto dash = text.find('-'); dash != std::string_view::npos) {
    const std::string_view pre = text.substr(dash + 1);
    for (auto id : split(pre, '.'))
      if (!identifier(id)) return std::nullopt;
    v.pre = std::string(pre);
    text = text.substr(0, dash);
  }
  const auto core = split(text, '.');
  if (core.size() != 3) return std::nullopt;
  const auto a = number(core[0]), b = number(core[1]), c = number(core[2]);
  if (!a || !b || !c) return std::nullopt;
  v.major = *a;
  v.minor = *b;
  v.patch = *c;
  return v;
}

std::strong_ordering compare(const Version& a, const Version& b) {
  if (auto c = a.major <=> b.major; c != 0) return c;
  if (auto c = a.minor <=> b.minor; c != 0) return c;
  if (auto c = a.patch <=> b.patch; c != 0) return c;
  if (a.pre.empty() || b.pre.empty()) return a.pre.empty() <=> b.pre.empty();  // release > pre
  const auto x = split(a.pre, '.'), y = split(b.pre, '.');
  for (std::size_t i = 0; i < x.size() && i < y.size(); ++i) {
    const bool nx = digits(x[i]), ny = digits(y[i]);
    if (nx && ny) {
      // Compare as numbers: longer is larger (no leading zeros), then text.
      if (auto c = x[i].size() <=> y[i].size(); c != 0) return c;
    } else if (nx != ny) {
      return nx ? std::strong_ordering::less : std::strong_ordering::greater;
    }
    if (auto c = x[i].compare(y[i]) <=> 0; c != 0) return c;
  }
  return x.size() <=> y.size();
}

}  // namespace cxxman::update
