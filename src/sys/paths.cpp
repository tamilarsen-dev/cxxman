#include "sys/paths.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <cstdint>
#endif

namespace cxxman::sys {

const char* getenv(const char* name) {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)  // the pointer is only read, right away
#endif
  return std::getenv(name);
#ifdef _MSC_VER
#pragma warning(pop)
#endif
}

std::filesystem::path config_file(const std::function<const char*(const char*)>& env) {
  auto get = [&](const char* name) -> std::filesystem::path {
    const char* v = env(name);
    return v && *v ? std::filesystem::path(v) : std::filesystem::path{};
  };
#ifdef _WIN32
  const auto base = get("APPDATA");
#else
  auto base = get("XDG_CONFIG_HOME");
  if (base.empty()) {
    const auto home = get("HOME");
    if (!home.empty()) base = home / ".config";
  }
#endif
  return base.empty() ? std::filesystem::path{} : base / "cxxman" / "config.toml";
}

std::filesystem::path self_path() {
#ifdef _WIN32
  std::wstring buf(MAX_PATH, L'\0');
  while (true) {
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0) return {};
    if (n < buf.size()) {
      buf.resize(n);
      return std::filesystem::path(buf);
    }
    buf.resize(buf.size() * 2);
  }
#elif defined(__APPLE__)
  std::uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string buf(size, '\0');
  if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};
  buf.resize(buf.find('\0') == std::string::npos ? buf.size() : buf.find('\0'));
  std::error_code ec;
  auto p = std::filesystem::canonical(buf, ec);
  return ec ? std::filesystem::path(buf) : p;
#else
  std::error_code ec;
  auto p = std::filesystem::read_symlink("/proc/self/exe", ec);
  return ec ? std::filesystem::path{} : p;
#endif
}

std::filesystem::path legacy_cache(const std::function<const char*(const char*)>& env) {
  auto get = [&](const char* name) -> std::filesystem::path {
    const char* v = env(name);
    return v && *v ? std::filesystem::path(v) : std::filesystem::path{};
  };
  if (auto p = get("CXXMAN_DB_PATH"); !p.empty()) return p;
#ifdef _WIN32
  auto base = get("LOCALAPPDATA");
  if (base.empty()) {
    const auto home = get("USERPROFILE");
    if (!home.empty()) base = home / "AppData" / "Local";
  }
#else
  auto base = get("XDG_DATA_HOME");
  if (base.empty()) {
    const auto home = get("HOME");
    if (!home.empty()) base = home / ".local" / "share";
  }
#endif
  return base.empty() ? std::filesystem::path{} : base / "cxxman" / "cxxman.sqlite3";
}

std::string today() {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#ifdef _WIN32
  if (localtime_s(&local, &now) != 0) return {};
#else
  if (!localtime_r(&now, &local)) return {};
#endif
  char buf[32];
  std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
  return buf;
}

}  // namespace cxxman::sys
