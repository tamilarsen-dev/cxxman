// Environment, well-known paths and the local date.
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace cxxman::sys {

// std::getenv without MSVC's deprecation warning.
const char* getenv(const char* name);

// %APPDATA%\cxxman\config.toml on Windows; $XDG_CONFIG_HOME/cxxman/config.toml
// (default ~/.config) elsewhere, macOS included (PLAN §7.5). Empty when the
// base directory is unknown.
std::filesystem::path config_file(const std::function<const char*(const char*)>& env);

// The running executable, or empty when the OS does not say.
std::filesystem::path self_path();

// Where v0.3 kept its SQLite page cache (PLAN §9): $CXXMAN_DB_PATH, else
// %LOCALAPPDATA%\cxxman\cxxman.sqlite3 on Windows and
// $XDG_DATA_HOME/cxxman/cxxman.sqlite3 (default ~/.local/share) elsewhere.
std::filesystem::path legacy_cache(const std::function<const char*(const char*)>& env);

// Today's local date as YYYY-MM-DD (for the miss log, PLAN M8.5).
std::string today();

}  // namespace cxxman::sys
