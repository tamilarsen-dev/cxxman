#include "net/http.hpp"

#include <algorithm>
#include <charconv>
#include <string_view>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#else
#include "sys/process.hpp"
#endif

namespace cxxman::net {

namespace {

bool iequals(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
           return lower(x) == lower(y);
         });
}

std::string_view trim(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
  return s;
}

}  // namespace

bool parse_head(std::string_view head, int& status, std::string& location, std::size_t& length) {
  status = 0;
  location.clear();
  length = 0;
  std::size_t pos = 0;
  bool first = true;
  while (pos < head.size()) {
    auto end = head.find('\n', pos);
    if (end == std::string_view::npos) end = head.size();
    const std::string_view line = trim(head.substr(pos, end - pos));
    pos = end + 1;
    if (first) {
      // "HTTP/1.1 302 Found" or "HTTP/2 302"
      if (!line.starts_with("HTTP/")) return false;
      const auto sp = line.find(' ');
      if (sp == std::string_view::npos) return false;
      const std::string_view code = line.substr(sp + 1, 3);
      auto [p, ec] = std::from_chars(code.data(), code.data() + code.size(), status);
      if (ec != std::errc{} || p != code.data() + code.size()) return false;
      first = false;
      continue;
    }
    const auto colon = line.find(':');
    if (colon == std::string_view::npos) continue;
    const std::string_view name = trim(line.substr(0, colon)), value = trim(line.substr(colon + 1));
    if (iequals(name, "location")) {
      location = std::string(value);
    } else if (iequals(name, "content-length")) {
      std::size_t n = 0;
      if (std::from_chars(value.data(), value.data() + value.size(), n).ec == std::errc{}) length = n;
    }
  }
  return !first;
}

#ifdef _WIN32

namespace {

std::wstring widen(std::string_view s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<std::size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
  return w;
}

std::string narrow(std::wstring_view w) {
  if (w.empty()) return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
  std::string s(static_cast<std::size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
  return s;
}

struct Handle {
  HINTERNET h = nullptr;
  ~Handle() {
    if (h) WinHttpCloseHandle(h);
  }
  explicit operator bool() const { return h != nullptr; }
};

Response failure(std::string_view what) {
  Response r;
  r.error = std::string(what) + " (WinHTTP error " + std::to_string(GetLastError()) + ")";
  return r;
}

}  // namespace

Response get(const std::string& url, const std::string& user_agent, const Progress& progress) {
  if (!url.starts_with("https://")) return {.error = "refusing a URL that is not https: " + url};
  const std::wstring wurl = widen(url);
  URL_COMPONENTS uc{};
  uc.dwStructSize = sizeof uc;
  uc.dwHostNameLength = static_cast<DWORD>(-1);
  uc.dwUrlPathLength = static_cast<DWORD>(-1);
  uc.dwExtraInfoLength = static_cast<DWORD>(-1);
  if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return failure("bad URL " + url);
  const std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
  std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
  if (uc.lpszExtraInfo) path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);

  Handle session{WinHttpOpen(widen(user_agent).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                             WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
  if (!session) return failure("cannot start WinHTTP");
  WinHttpSetTimeouts(session.h, 20000, 20000, 30000, 60000);
  Handle conn{WinHttpConnect(session.h, host.c_str(), uc.nPort, 0)};
  if (!conn) return failure("cannot connect to " + narrow(host));
  Handle req{WinHttpOpenRequest(conn.h, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
  if (!req) return failure("cannot open the request");
  DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy);
  if (!WinHttpSendRequest(req.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(req.h, nullptr))
    return failure("no response from " + narrow(host));

  Response r;
  DWORD status = 0, size = sizeof status;
  WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                      WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
  r.status = static_cast<int>(status);
  DWORD len = 0;
  if (!WinHttpQueryHeaders(req.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                           WINHTTP_NO_OUTPUT_BUFFER, &len, WINHTTP_NO_HEADER_INDEX) &&
      GetLastError() == ERROR_INSUFFICIENT_BUFFER && len > 0) {
    std::wstring loc(len / sizeof(wchar_t), L'\0');
    if (WinHttpQueryHeaders(req.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc.data(),
                            &len, WINHTTP_NO_HEADER_INDEX)) {
      loc.resize(len / sizeof(wchar_t));
      r.location = narrow(loc);
    }
  }
  DWORD total = 0;
  size = sizeof total;
  if (!WinHttpQueryHeaders(req.h, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &total, &size, WINHTTP_NO_HEADER_INDEX))
    total = 0;

  std::vector<char> buf;
  while (true) {
    DWORD avail = 0;
    if (!WinHttpQueryDataAvailable(req.h, &avail)) return failure("the download broke off");
    if (avail == 0) break;
    buf.resize(avail);
    DWORD got = 0;
    if (!WinHttpReadData(req.h, buf.data(), avail, &got)) return failure("the download broke off");
    if (got == 0) break;
    r.body.append(buf.data(), got);
    if (progress) progress(r.body.size(), total);
  }
  return r;
}

#else

namespace {

std::string curl_problem(int code) {
  switch (code) {
    case -1: return "curl is not installed; install it, or download the release by hand";
    case 6: return "cannot resolve the host (curl exit 6); are you online?";
    case 7: return "cannot connect (curl exit 7); are you online?";
    case 28: return "the connection timed out (curl exit 28)";
    case 35:
    case 60: return "the TLS connection failed (curl exit " + std::to_string(code) + ")";
    default: return "curl failed with exit code " + std::to_string(code);
  }
}

}  // namespace

Response get(const std::string& url, const std::string& user_agent, const Progress& progress) {
  if (!url.starts_with("https://")) return {.error = "refusing a URL that is not https: " + url};
  const std::vector<std::string> argv{
      "curl",          "--silent",   "--show-error", "--proto",      "=https",
      "--max-time",    "600",        "--connect-timeout", "20",      "--user-agent",
      user_agent,      "--dump-header", "-",         "--",           url};
  Response r;
  std::string data;
  std::size_t body_at = std::string::npos, total = 0;
  const int code = sys::capture(argv, [&](std::string_view chunk) {
    data.append(chunk);
    // Header blocks come first; a proxy may send its own before the server's.
    while (body_at == std::string::npos) {
      const auto end = data.find("\r\n\r\n");
      if (end == std::string::npos) return;
      std::string location;
      int status = 0;
      std::size_t length = 0;
      if (!parse_head(std::string_view(data).substr(0, end), status, location, length)) return;
      data.erase(0, end + 4);
      if (data.starts_with("HTTP/")) continue;  // another header block follows
      r.status = status;
      r.location = std::move(location);
      total = length;
      body_at = 0;
    }
    if (progress) progress(data.size(), total);
  });
  if (code != 0) return {.error = curl_problem(code)};
  if (body_at == std::string::npos) {
    // The whole response had no body; parse what is there.
    std::size_t length = 0;
    if (!parse_head(data, r.status, r.location, length)) return {.error = "curl gave no HTTP response"};
    return r;
  }
  r.body = std::move(data);
  return r;
}

#endif

}  // namespace cxxman::net
