// Release discovery, download and verification for `update` (PLAN §9).
// The network is a function passed in, so all of this is testable offline.
#pragma once

#include "net/http.hpp"
#include "update/semver.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace cxxman::update {

inline constexpr std::string_view repo_url = "https://github.com/tamilarsen-dev/cxxman";

// One GET that does not follow redirects (net::get with the user agent bound).
using Get = std::function<net::Response(const std::string& url)>;

// Only this repository on github.com and GitHub's asset hosts.
bool allowed_url(std::string_view url);

// The release asset key of this build: "windows-x64", "windows-x86",
// "linux-x64", "macos-x64" or "macos-arm64"; "" where there are no releases.
std::string_view platform_key();

// The asset names of PLAN §11.3 for `key`.
std::string setup_name(std::string_view key);    // cxxman-windows-x64-setup.exe
std::string archive_name(std::string_view key);  // .zip on Windows, else .tar.gz
std::string asset_url(std::string_view tag, std::string_view name);

struct Latest {
  std::string tag{};  // "v1.2.0"
  Version version{};
  std::string error{};  // non-empty: no answer
};

// The newest release. Stable only: GET /releases/latest without following
// the redirect and read the tag from Location. With `pre`, pre-releases
// count too: the tags in /releases.atom (no API, no JSON; PLAN §14).
Latest latest(const Get& get, bool pre);

struct Download {
  std::string body{};
  std::string error{};
};

// GET `url`, following at most 5 redirects, each of them allowed_url().
Download download(const Get& get, std::string url);

// The digest in a `.sha256` file: its first token, 64 hex digits (lowercased).
std::optional<std::string> digest_of(std::string_view sha256_file);

// `name` and `name.sha256` from release `tag`, checked against each other.
// The error names what failed; nothing is written anywhere.
Download verified_asset(const Get& get, std::string_view tag, std::string_view name);

}  // namespace cxxman::update
