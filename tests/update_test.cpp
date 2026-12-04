// SHA-256 against the NIST vectors (PLAN §10) and SemVer precedence.
#include "update/semver.hpp"
#include "update/sha256.hpp"

#include <doctest/doctest.h>

#include <compare>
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
