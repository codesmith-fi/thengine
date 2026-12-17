#pragma once

#include <cstdint>
#include <cstring>

namespace thengine::net {

/** Host ↔ network byte order helpers (big-endian wire format). Zero-alloc. */
namespace detail {

[[nodiscard]] inline bool hostIsLittleEndian() noexcept {
  const uint16_t v = 0x0102u;
  return *reinterpret_cast<const uint8_t *>(&v) == 0x02u;
}

[[nodiscard]] inline uint16_t swap16(uint16_t v) noexcept {
  return static_cast<uint16_t>((v << 8) | (v >> 8));
}

[[nodiscard]] inline uint32_t swap32(uint32_t v) noexcept {
  return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
         ((v & 0x00FF0000u) >> 8) | ((v & 0xFF000000u) >> 24);
}

} // namespace detail

[[nodiscard]] inline uint16_t toNetwork16(uint16_t v) noexcept {
  return detail::hostIsLittleEndian() ? detail::swap16(v) : v;
}
[[nodiscard]] inline uint16_t fromNetwork16(uint16_t v) noexcept {
  return toNetwork16(v);
}
[[nodiscard]] inline uint32_t toNetwork32(uint32_t v) noexcept {
  return detail::hostIsLittleEndian() ? detail::swap32(v) : v;
}
[[nodiscard]] inline uint32_t fromNetwork32(uint32_t v) noexcept {
  return toNetwork32(v);
}

[[nodiscard]] inline uint32_t floatToNetworkBits(float f) noexcept {
  uint32_t bits = 0;
  static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32-bit");
  std::memcpy(&bits, &f, sizeof(bits));
  return toNetwork32(bits);
}

[[nodiscard]] inline float floatFromNetworkBits(uint32_t bits) noexcept {
  bits = fromNetwork32(bits);
  float f = 0.0f;
  std::memcpy(&f, &bits, sizeof(f));
  return f;
}

} // namespace thengine::net
