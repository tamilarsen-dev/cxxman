// Putting a verified release in place (PLAN §9).
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace cxxman::update {

// How this copy of cxxman was installed.
enum class Install : std::uint8_t {
  Setup,     // Windows, with unins000.exe next to the exe: run the new setup
  Portable,  // Windows, anywhere else: swap the exe from the .zip
  Archive,   // Linux/macOS: swap the binary from the .tar.gz
};

Install install_kind(const std::filesystem::path& exe);

// The release asset for this install: the setup, the .zip or the .tar.gz.
std::string asset_for(Install kind, std::string_view platform_key);

// Deletes the cxxman.old.exe a portable update left next to `exe`, if any;
// failures are ignored (it may still be running).
void remove_leftover(const std::filesystem::path& exe);

// Windows portable: `target` becomes cxxman.old.exe and `fresh` is copied to
// `target` (a running exe can be renamed, not overwritten). Returns an error
// or "" on success; on failure the old exe is put back.
std::string replace_portable(const std::filesystem::path& target, const std::filesystem::path& fresh);

// Linux/macOS: `fresh` is copied next to `target`, given `target`'s mode
// bits, and renamed over it in one step. Returns an error or "".
std::string replace_posix(const std::filesystem::path& target, const std::filesystem::path& fresh);

struct Applied {
  std::string message{};  // for stdout
  std::string error{};    // non-empty: nothing changed
};

// Puts the verified asset `bytes` in place for `exe`. Setup: writes it to
// the temp directory and starts it (cxxman should exit right after).
Applied apply(Install kind, std::string_view bytes, const std::filesystem::path& exe,
              std::string_view version, bool quiet);

}  // namespace cxxman::update
