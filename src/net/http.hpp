// One HTTPS GET, for `update` only (PLAN §9): WinHTTP on Windows, curl
// elsewhere. Redirects are returned, never followed, so the caller checks
// every hop against its allowlist.
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace cxxman::net {

struct Response {
  int status = 0;         // 0: no HTTP response; `error` says why
  std::string location{};  // the Location header of a redirect
  std::string body{};
  std::string error{};
};

// Called while the body arrives; `total` is 0 when the length is unknown.
using Progress = std::function<void(std::size_t done, std::size_t total)>;

// GETs an https:// URL. Anything else is refused with an error.
Response get(const std::string& url, const std::string& user_agent, const Progress& progress = {});

// Splits a raw "HTTP/x 302 ...\r\nLocation: ...\r\n\r\n" header block (curl's
// --dump-header); returns false when it is not one. Exposed for tests.
bool parse_head(std::string_view head, int& status, std::string& location, std::size_t& length);

}  // namespace cxxman::net
