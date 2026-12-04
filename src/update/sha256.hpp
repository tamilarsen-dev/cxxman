// SHA-256 (FIPS 180-4), in-house so the runtime needs no crypto library
// (PLAN §9). Used to verify downloaded release assets.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace cxxman::update {

class Sha256 {
 public:
  Sha256();
  void add(std::string_view data);
  // The digest; the object must not be used afterwards.
  std::array<std::uint8_t, 32> finish();

 private:
  void block(const std::uint8_t* p);

  std::array<std::uint32_t, 8> h_;
  std::array<std::uint8_t, 64> buf_{};
  std::size_t used_ = 0;
  std::uint64_t bytes_ = 0;
};

// Lowercase hex digest of `data`.
std::string sha256_hex(std::string_view data);

}  // namespace cxxman::update
