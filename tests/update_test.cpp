// SHA-256 against the NIST vectors (PLAN §10) and SemVer precedence.
#include "app/app.hpp"
#include "net/http.hpp"
#include "update/apply.hpp"
#include "update/semver.hpp"
#include "update/sha256.hpp"
#include "update/update.hpp"

#include <doctest/doctest.h>

#include <compare>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace cxxman::update;

TEST_CASE("sha256: NIST FIPS 180-4 example vectors") {
  CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  CHECK(sha256_hex("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
                   "ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu") ==
        "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");
  CHECK(sha256_hex(std::string(1'000'000, 'a')) ==
        "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("sha256: data added in pieces hashes like one piece") {
  const std::string text(1000, 'x');
  for (std::size_t cut : {0u, 1u, 55u, 56u, 63u, 64u, 65u, 999u}) {
    Sha256 s;
    s.add(std::string_view(text).substr(0, cut));
    s.add(std::string_view(text).substr(cut));
    const auto d = s.finish();
    std::string hex;
    for (auto b : d) {
      constexpr char h[] = "0123456789abcdef";
      hex += h[b >> 4];
      hex += h[b & 0xF];
    }
    CHECK(hex == sha256_hex(text));
  }
  // Lengths around the padding boundary all give distinct, stable digests.
  CHECK(sha256_hex(std::string(55, 'a')) != sha256_hex(std::string(56, 'a')));
}

TEST_CASE("semver: parsing") {
  auto v = parse_version("v1.2.3-rc.1+build.5");
  REQUIRE(v);
  CHECK(v->major == 1);
  CHECK(v->minor == 2);
  CHECK(v->patch == 3);
  CHECK(v->pre == "rc.1");
  CHECK(v->prerelease());
  CHECK(v->str() == "1.2.3-rc.1");
  CHECK(parse_version("0.9.0-dev")->pre == "dev");
  CHECK_FALSE(parse_version("1.2.3")->prerelease());
  for (const char* bad : {"", "1", "1.2", "1.2.3.4", "01.2.3", "1.02.3", "1.2.3-", "1.2.3-a..b",
                          "1.2.3-01", "1.2.3+", "1.2.x", "v", "1.2.3-a_b", "-1.2.3"})
    CHECK_MESSAGE(!parse_version(bad), bad);
}

TEST_CASE("semver: precedence (the semver.org example)") {
  const std::vector<const char*> order{"1.0.0-alpha",  "1.0.0-alpha.1", "1.0.0-alpha.beta",
                                       "1.0.0-beta",   "1.0.0-beta.2",  "1.0.0-beta.11",
                                       "1.0.0-rc.1",   "1.0.0",         "1.0.1",
                                       "1.1.0",        "2.0.0"};
  for (std::size_t i = 0; i + 1 < order.size(); ++i) {
    INFO(order[i], " < ", order[i + 1]);
    CHECK(std::is_lt(compare(*parse_version(order[i]), *parse_version(order[i + 1]))));
    CHECK(std::is_gt(compare(*parse_version(order[i + 1]), *parse_version(order[i]))));
  }
  CHECK(std::is_eq(compare(*parse_version("1.0.0+a"), *parse_version("1.0.0+b"))));  // build metadata ignored
  CHECK(std::is_lt(compare(*parse_version("0.3.1"), *parse_version("0.9.0-dev"))));
}

TEST_CASE("http: parse_head reads status, Location and Content-Length") {
  int status = 0;
  std::string location;
  std::size_t length = 0;
  CHECK(cxxman::net::parse_head("HTTP/2 302\r\nlocation: https://github.com/x/releases/tag/v1.0.0\r\n"
                                "content-length: 0",
                                status, location, length));
  CHECK(status == 302);
  CHECK(location == "https://github.com/x/releases/tag/v1.0.0");
  CHECK(cxxman::net::parse_head("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nCONTENT-LENGTH: 1234",
                                status, location, length));
  CHECK(status == 200);
  CHECK(location.empty());
  CHECK(length == 1234);
  CHECK_FALSE(cxxman::net::parse_head("<html>", status, location, length));
  CHECK_FALSE(cxxman::net::parse_head("HTTP/1.1 abc", status, location, length));
}

namespace {

// A fake GitHub: URL -> response. Unknown URLs are 404s.
struct FakeHub {
  std::map<std::string, cxxman::net::Response> pages;
  std::vector<std::string> asked;
  cxxman::update::Get get() {
    return [this](const std::string& url) {
      asked.push_back(url);
      auto it = pages.find(url);
      return it == pages.end() ? cxxman::net::Response{.status = 404} : it->second;
    };
  }
};

const std::string repo = "https://github.com/tamilarsen-dev/cxxman";

}  // namespace

TEST_CASE("update: allowlist and asset names") {
  CHECK(allowed_url(repo + "/releases/latest"));
  CHECK(allowed_url("https://objects.githubusercontent.com/x"));
  CHECK(allowed_url("https://release-assets.githubusercontent.com/x"));
  CHECK_FALSE(allowed_url("https://github.com/someone-else/cxxman/releases/latest"));
  CHECK_FALSE(allowed_url(repo + "evil/releases"));
  CHECK_FALSE(allowed_url("http://github.com/tamilarsen-dev/cxxman/x"));
  CHECK_FALSE(allowed_url("https://objects.githubusercontent.com.evil.test/x"));
  CHECK(setup_name("windows-x64") == "cxxman-windows-x64-setup.exe");
  CHECK(archive_name("windows-x86") == "cxxman-windows-x86.zip");
  CHECK(archive_name("macos-arm64") == "cxxman-macos-arm64.tar.gz");
  CHECK(asset_url("v1.0.0", "a.zip") == repo + "/releases/download/v1.0.0/a.zip");
  CHECK_FALSE(platform_key().empty());  // every CI platform has releases
}

TEST_CASE("update: latest stable from the Location of /releases/latest") {
  FakeHub hub;
  hub.pages[repo + "/releases/latest"] = {.status = 302, .location = repo + "/releases/tag/v1.2.0"};
  auto l = latest(hub.get(), false);
  CHECK(l.error.empty());
  CHECK(l.tag == "v1.2.0");
  CHECK(l.version.str() == "1.2.0");

  hub.pages[repo + "/releases/latest"] = {.status = 302, .location = "https://evil.test/releases/tag/v9.0.0"};
  CHECK(latest(hub.get(), false).error.starts_with("unexpected answer from GitHub"));
  hub.pages[repo + "/releases/latest"] = {.status = 302, .location = repo + "/releases/tag/nightly"};
  CHECK(latest(hub.get(), false).error == "GitHub's latest release has an unexpected tag 'nightly'");
  hub.pages.clear();
  CHECK(latest(hub.get(), false).error == "no release published yet");
  hub.pages[repo + "/releases/latest"] = {.error = "cannot connect"};
  CHECK(latest(hub.get(), false).error == "cannot connect");
}

TEST_CASE("update: --pre picks the highest tag in releases.atom") {
  FakeHub hub;
  hub.pages[repo + "/releases.atom"] = {
      .status = 200,
      .body = "<feed><entry><link href=\"" + repo + "/releases/tag/v1.3.0-rc.2\"/></entry>"
              "<entry><link href=\"" + repo + "/releases/tag/v1.2.0\"/></entry>"
              "<entry><link href=\"" + repo + "/releases/tag/v1.3.0-rc.10\"/></entry></feed>"};
  auto l = latest(hub.get(), true);
  CHECK(l.error.empty());
  CHECK(l.tag == "v1.3.0-rc.10");
}

TEST_CASE("update: downloads follow only allowed redirects and check the SHA-256") {
  FakeHub hub;
  const std::string asset = "cxxman-linux-x64.tar.gz";
  const std::string body = "the release bytes";
  hub.pages[asset_url("v1.2.0", asset)] = {.status = 302, .location = "https://release-assets.githubusercontent.com/a1"};
  hub.pages["https://release-assets.githubusercontent.com/a1"] = {.status = 200, .body = body};
  hub.pages[asset_url("v1.2.0", asset + ".sha256")] = {.status = 200, .body = sha256_hex(body) + "  " + asset + "\n"};
  auto ok = verified_asset(hub.get(), "v1.2.0", asset);
  CHECK(ok.error.empty());
  CHECK(ok.body == body);

  // A corrupted download is refused (PLAN §12.1 M7: exit 4, nothing changed).
  hub.pages["https://release-assets.githubusercontent.com/a1"].body = "tampered";
  CHECK(verified_asset(hub.get(), "v1.2.0", asset).error ==
        "checksum mismatch for cxxman-linux-x64.tar.gz: the download is not the release");
  hub.pages[asset_url("v1.2.0", asset + ".sha256")].body = "not a digest";
  CHECK(verified_asset(hub.get(), "v1.2.0", asset).error == "cxxman-linux-x64.tar.gz.sha256 holds no SHA-256 digest");

  // A redirect off the allowlist is never fetched.
  hub.pages[asset_url("v1.2.0", "x")] = {.status = 302, .location = "https://evil.test/x"};
  hub.asked.clear();
  CHECK(download(hub.get(), asset_url("v1.2.0", "x")).error == "refusing to download from https://evil.test/x");
  CHECK(hub.asked.size() == 1);
  // Redirect loops stop.
  hub.pages[asset_url("v1.2.0", "loop")] = {.status = 302, .location = asset_url("v1.2.0", "loop")};
  CHECK(download(hub.get(), asset_url("v1.2.0", "loop")).error.starts_with("too many redirects"));

  CHECK(digest_of(std::string(64, 'A')) == std::string(64, 'a'));
  CHECK_FALSE(digest_of(std::string(63, 'a')));
  CHECK_FALSE(digest_of(""));
}

TEST_CASE("update --check through app::run (fake network)") {
  using namespace cxxman;
  FakeHub hub;
  app::Context ctx;
  ctx.env = [](const char*) -> const char* { return nullptr; };
  ctx.catalog = Catalog::builtin();
  ctx.http = [&](const std::string& url, bool) { return hub.get()(url); };
  auto run = [&](std::vector<std::string> args, app::Output& io) { return app::run(args, ctx, io); };

  hub.pages[repo + "/releases/latest"] = {.status = 302, .location = repo + "/releases/tag/v99.0.0"};
  app::Output newer;
  CHECK(run({"update", "--check"}, newer) == 0);
  CHECK(newer.out == "cxxman 99.0.0 is available (you have " + std::string(app::version()) + ")\n");

  hub.pages[repo + "/releases/latest"] = {.status = 302, .location = repo + "/releases/tag/v0.3.1"};
  app::Output same;
  CHECK(run({"check-updates"}, same) == 0);
  CHECK(same.out == "up to date (cxxman " + std::string(app::version()) + ")\n");
  app::Output quiet;
  CHECK(run({"update", "--check", "--quiet"}, quiet) == 0);
  CHECK(quiet.out.empty());

  hub.pages[repo + "/releases/latest"] = {.error = "cannot connect"};
  app::Output down;
  CHECK(run({"update", "--check"}, down) == 4);
  CHECK(down.err == "cxxman: update failed: cannot connect\n");

  ctx.http = nullptr;
  app::Output none;
  CHECK(run({"update", "--check"}, none) == 4);
}

namespace {

namespace fs = std::filesystem;

// A fresh directory under the temp directory, removed at the end of the test.
struct TempDir {
  fs::path path;
  TempDir() {
    path = fs::temp_directory_path() / ("cxxman-test-" + std::to_string(std::random_device{}()));
    fs::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};

void write(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; }

std::string read(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

TEST_CASE("apply: install kind, asset names and leftovers") {
  TempDir dir;
  const fs::path exe = dir.path / "cxxman.exe";
  write(exe, "old");
#ifdef _WIN32
  CHECK(install_kind(exe) == Install::Portable);
  write(dir.path / "unins000.exe", "");
  CHECK(install_kind(exe) == Install::Setup);
#else
  CHECK(install_kind(exe) == Install::Archive);
#endif
  CHECK(asset_for(Install::Setup, "windows-x64") == "cxxman-windows-x64-setup.exe");
  CHECK(asset_for(Install::Portable, "windows-x86") == "cxxman-windows-x86.zip");
  CHECK(asset_for(Install::Archive, "linux-x64") == "cxxman-linux-x64.tar.gz");
  write(dir.path / "cxxman.old.exe", "older");
  remove_leftover(exe);
  CHECK_FALSE(fs::exists(dir.path / "cxxman.old.exe"));
  remove_leftover(exe);  // nothing to remove: no error
}

TEST_CASE("apply: replacing the executable") {
  TempDir dir;
  const fs::path target = dir.path / "cxxman";
  const fs::path fresh = dir.path / "fresh";
  write(target, "old");
  write(fresh, "new");

  CHECK(replace_portable(target, fresh).empty());
  CHECK(read(target) == "new");
  CHECK(read(dir.path / "cxxman.old.exe") == "old");

  write(target, "old");
  fs::remove(dir.path / "cxxman.old.exe");
  CHECK(replace_posix(target, fresh).empty());
  CHECK(read(target) == "new");
  CHECK_FALSE(fs::exists(dir.path / ".cxxman.update"));

  // A fresh file that is not there changes nothing.
  write(target, "old");
  CHECK_FALSE(replace_portable(target, dir.path / "missing").empty());
  CHECK(read(target) == "old");
  CHECK_FALSE(replace_posix(target, dir.path / "missing").empty());
  CHECK(read(target) == "old");
}

TEST_CASE("update through app::run asks main() to install only a verified asset") {
  using namespace cxxman;
  FakeHub hub;
  app::Context ctx;
  ctx.env = [](const char*) -> const char* { return nullptr; };
  ctx.catalog = Catalog::builtin();
  ctx.http = [&](const std::string& url, bool) { return hub.get()(url); };
  ctx.exe = fs::temp_directory_path() / "no-such-dir" / "cxxman.exe";
  const std::string name = asset_for(install_kind(ctx.exe), platform_key());
  const std::string body = "release bytes";
  hub.pages[repo + "/releases/latest"] = {.status = 302, .location = repo + "/releases/tag/v99.1.0"};
  hub.pages[asset_url("v99.1.0", name)] = {.status = 200, .body = body};
  hub.pages[asset_url("v99.1.0", name + ".sha256")] = {.status = 200, .body = sha256_hex(body) + "  " + name};

  std::vector<std::string> args{"update", "--quiet"};
  app::Output io;
  CHECK(app::run(args, ctx, io) == 0);
  REQUIRE(io.install);
  CHECK(io.install->bytes == body);
  CHECK(io.install->version == "99.1.0");
  CHECK(io.install->quiet);

  // PLAN 12.1 M7: a corrupted download exits 4 and changes nothing.
  hub.pages[asset_url("v99.1.0", name)].body = "tampered";
  app::Output bad;
  CHECK(app::run(args, ctx, bad) == 4);
  CHECK_FALSE(bad.install);
  CHECK(bad.err == "cxxman: update failed: checksum mismatch for " + name +
                       ": the download is not the release; nothing was changed\n");
}
