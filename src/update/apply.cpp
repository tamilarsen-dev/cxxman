#include "update/apply.hpp"

#include "sys/paths.hpp"
#include "sys/process.hpp"

#include <fstream>
#include <random>
#include <system_error>
#include <vector>

namespace cxxman::update {

namespace fs = std::filesystem;

namespace {

// Paths go to sys::run as UTF-8 (path::string() is the ANSI code page on Windows).
std::string utf8(const fs::path& p) {
  const auto s = p.u8string();
  return std::string(reinterpret_cast<const char*>(s.data()), s.size());
}

bool write_file(const fs::path& p, std::string_view bytes) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  return static_cast<bool>(out);
}

// A new directory below the temp directory that only this user can read.
fs::path private_temp_dir(std::error_code& ec) {
  std::random_device rd;
  for (int attempt = 0; attempt < 8; ++attempt) {
    const fs::path dir = fs::temp_directory_path(ec) / ("cxxman-update-" + std::to_string(rd()));
    if (ec) return {};
    if (fs::create_directory(dir, ec)) {
      fs::permissions(dir, fs::perms::owner_all, fs::perm_options::replace, ec);
      return dir;
    }
  }
  if (!ec) ec = std::make_error_code(std::errc::file_exists);
  return {};
}

// Extracts `member` of `archive` into `dir` with the system tar.
std::string extract(const fs::path& archive, const fs::path& dir, const std::string& member) {
#ifdef _WIN32
  // Windows' own bsdtar reads .zip; a GNU tar earlier in PATH (Git) does not.
  const char* root = sys::getenv("SystemRoot");
  const std::string tar = std::string(root && *root ? root : "C:\\Windows") + "\\System32\\tar.exe";
  const std::vector<std::string> argv{tar, "-xf", utf8(archive), "-C", utf8(dir), member};
#else
  const std::vector<std::string> argv{"tar", "-xzf", utf8(archive), "-C", utf8(dir), member};
#endif
  const int code = sys::run(argv);
  if (code == -1) return "cannot run tar to unpack the update";
  if (code != 0) return "tar could not unpack " + member + " from the update (exit " + std::to_string(code) + ")";
  if (!fs::is_regular_file(dir / member)) return "the update has no " + member + " at its root";
  return {};
}

}  // namespace

Install install_kind(const fs::path& exe) {
#ifdef _WIN32
  std::error_code ec;
  return fs::exists(exe.parent_path() / "unins000.exe", ec) ? Install::Setup : Install::Portable;
#else
  (void)exe;
  return Install::Archive;
#endif
}

std::string asset_for(Install kind, std::string_view key) {
  const std::string base = "cxxman-" + std::string(key);
  switch (kind) {
    case Install::Setup: return base + "-setup.exe";
    case Install::Portable: return base + ".zip";
    case Install::Archive: break;
  }
  return base + ".tar.gz";
}

void remove_leftover(const fs::path& exe) {
  std::error_code ec;
  const fs::path old = exe.parent_path() / "cxxman.old.exe";
  if (fs::exists(old, ec)) fs::remove(old, ec);
}

std::string replace_portable(const fs::path& target, const fs::path& fresh) {
  std::error_code ec;
  const fs::path old = target.parent_path() / "cxxman.old.exe";
  fs::remove(old, ec);
  fs::rename(target, old, ec);
  if (ec) return "cannot move " + target.string() + " aside: " + ec.message();
  fs::copy_file(fresh, target, fs::copy_options::overwrite_existing, ec);
  if (ec) {
    std::error_code back;
    fs::rename(old, target, back);
    return "cannot write " + target.string() + ": " + ec.message();
  }
  return {};
}

std::string replace_posix(const fs::path& target, const fs::path& fresh) {
  std::error_code ec;
  const fs::path staged = target.parent_path() / ".cxxman.update";
  fs::copy_file(fresh, staged, fs::copy_options::overwrite_existing, ec);
  if (ec) {
    if (ec == std::errc::permission_denied)
      return "no permission to write in " + target.parent_path().string() +
             "; reinstall with install.sh into a directory you own, or run update with the "
             "permissions that installed cxxman";
    return "cannot write next to " + target.string() + ": " + ec.message();
  }
  const auto mode = fs::status(target, ec).permissions();
  if (!ec) fs::permissions(staged, mode, fs::perm_options::replace, ec);
  fs::rename(staged, target, ec);
  if (ec) {
    std::error_code ignore;
    fs::remove(staged, ignore);
    return "cannot replace " + target.string() + ": " + ec.message();
  }
  return {};
}

Applied apply(Install kind, std::string_view bytes, const fs::path& exe, std::string_view version,
              bool quiet) {
  std::error_code ec;
  if (kind == Install::Setup) {
    const fs::path setup =
        fs::temp_directory_path(ec) / ("cxxman-setup-" + std::string(version) + ".exe");
    if (ec || !write_file(setup, bytes)) return {.error = "cannot write the installer to the temp directory"};
    std::vector<std::string> argv{utf8(setup), "/CURRENTUSER", "/CLOSEAPPLICATIONS",
                                  "/NORESTARTAPPLICATIONS"};
    if (quiet) argv.emplace_back("/SILENT");
    if (!sys::start(argv)) return {.error = "cannot start the installer " + utf8(setup)};
    return {.message = quiet ? "the cxxman " + std::string(version) + " installer is running\n"
                             : "started the cxxman " + std::string(version) +
                                   " installer; follow its prompts to finish\n"};
  }

  const fs::path dir = private_temp_dir(ec);
  if (ec) return {.error = "cannot make a temporary directory: " + ec.message()};
  const bool zip = kind == Install::Portable;
  const fs::path archive = dir / (zip ? "update.zip" : "update.tar.gz");
  Applied out;
  const std::string member = zip ? "cxxman.exe" : "cxxman";
  if (!write_file(archive, bytes)) {
    out.error = "cannot write the download to " + archive.string();
  } else if (auto problem = extract(archive, dir, member); !problem.empty()) {
    out.error = problem;
  } else if (auto failed = zip ? replace_portable(exe, dir / member) : replace_posix(exe, dir / member);
             !failed.empty()) {
    out.error = failed;
  } else {
    out.message = "updated cxxman to " + std::string(version) + "\n";
  }
  fs::remove_all(dir, ec);
  return out;
}

}  // namespace cxxman::update
