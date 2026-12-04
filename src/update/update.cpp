#include "update/update.hpp"

#include "update/sha256.hpp"

#include <algorithm>

namespace cxxman::update {

namespace {

constexpr std::string_view asset_hosts[] = {
    "https://objects.githubusercontent.com/",
    "https://release-assets.githubusercontent.com/",
};

bool tag_char(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' ||
         c == '-' || c == '+';
}

}  // namespace

bool allowed_url(std::string_view url) {
  if (url.starts_with(std::string(repo_url) + "/")) return true;
  return std::ranges::any_of(asset_hosts, [&](std::string_view h) { return url.starts_with(h); });
}

std::string_view platform_key() {
#if defined(_WIN32) && (defined(_WIN64) || defined(_M_X64))
  return "windows-x64";
#elif defined(_WIN32) && (defined(_M_IX86) || defined(__i386__))
  return "windows-x86";
#elif defined(__linux__) && defined(__x86_64__)
  return "linux-x64";
#elif defined(__APPLE__) && defined(__aarch64__)
  return "macos-arm64";
#elif defined(__APPLE__) && defined(__x86_64__)
  return "macos-x64";
#else
  return "";
#endif
}

std::string setup_name(std::string_view key) { return "cxxman-" + std::string(key) + "-setup.exe"; }

std::string archive_name(std::string_view key) {
  return "cxxman-" + std::string(key) + (key.starts_with("windows-") ? ".zip" : ".tar.gz");
}

std::string asset_url(std::string_view tag, std::string_view name) {
  return std::string(repo_url) + "/releases/download/" + std::string(tag) + "/" + std::string(name);
}

Latest latest(const Get& get, bool pre) {
  Latest out;
  const std::string tag_prefix = std::string(repo_url) + "/releases/tag/";
  if (!pre) {
    const net::Response r = get(std::string(repo_url) + "/releases/latest");
    if (!r.error.empty()) return {.error = r.error};
    if (r.status == 404) return {.error = "no release published yet"};
    if (r.status < 300 || r.status > 399 || !r.location.starts_with(tag_prefix))
      return {.error = "unexpected answer from GitHub (HTTP " + std::to_string(r.status) + ")"};
    out.tag = r.location.substr(tag_prefix.size());
  } else {
    const net::Response r = get(std::string(repo_url) + "/releases.atom");
    if (!r.error.empty()) return {.error = r.error};
    if (r.status != 200) return {.error = "unexpected answer from GitHub (HTTP " + std::to_string(r.status) + ")"};
    // Every release appears as <link ... href=".../releases/tag/<tag>"/>.
    std::optional<Version> best;
    for (std::size_t at = r.body.find(tag_prefix); at != std::string::npos;
         at = r.body.find(tag_prefix, at + 1)) {
      std::size_t end = at + tag_prefix.size();
      while (end < r.body.size() && tag_char(r.body[end])) ++end;
      const std::string tag = r.body.substr(at + tag_prefix.size(), end - at - tag_prefix.size());
      if (auto v = parse_version(tag); v && (!best || std::is_gt(compare(*v, *best)))) {
        best = v;
        out.tag = tag;
      }
    }
    if (!best) return {.error = "no release published yet"};
  }
  const auto v = parse_version(out.tag);
  if (!v || out.tag.empty() || !std::ranges::all_of(out.tag, tag_char))
    return {.error = "GitHub's latest release has an unexpected tag '" + out.tag + "'"};
  out.version = *v;
  return out;
}

Download download(const Get& get, std::string url) {
  for (int hop = 0; hop <= 5; ++hop) {
    if (!allowed_url(url)) return {.error = "refusing to download from " + url};
    net::Response r = get(url);
    if (!r.error.empty()) return {.error = r.error};
    if (r.status >= 300 && r.status <= 399) {
      if (r.location.empty()) return {.error = "a redirect without a target from " + url};
      url = r.location;
      continue;
    }
    if (r.status != 200) return {.error = "HTTP " + std::to_string(r.status) + " for " + url};
    return {.body = std::move(r.body)};
  }
  return {.error = "too many redirects for " + url};
}

std::optional<std::string> digest_of(std::string_view file) {
  const auto first = file.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos) return std::nullopt;
  const auto end = file.find_first_of(" \t\r\n", first);
  std::string token(file.substr(first, end == std::string_view::npos ? std::string_view::npos : end - first));
  if (token.size() != 64) return std::nullopt;
  for (char& c : token) {
    if (c >= 'A' && c <= 'F') c = static_cast<char>(c - 'A' + 'a');
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return std::nullopt;
  }
  return token;
}

Download verified_asset(const Get& get, std::string_view tag, std::string_view name) {
  Download sum = download(get, asset_url(tag, std::string(name) + ".sha256"));
  if (!sum.error.empty()) return {.error = "cannot download " + std::string(name) + ".sha256: " + sum.error};
  const auto expected = digest_of(sum.body);
  if (!expected) return {.error = std::string(name) + ".sha256 holds no SHA-256 digest"};
  Download asset = download(get, asset_url(tag, name));
  if (!asset.error.empty()) return {.error = "cannot download " + std::string(name) + ": " + asset.error};
  if (sha256_hex(asset.body) != *expected)
    return {.error = "checksum mismatch for " + std::string(name) + ": the download is not the release"};
  return asset;
}

}  // namespace cxxman::update
