#pragma once

#include "thengine/net/NetTypes.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace thengine::net {

/**
 * Fixed-buffer binary writer with stream-style `<<` operators.
 * Wire format is big-endian. Overflow sets fail() — no heap traffic.
 */
class NetStreamWriter {
public:
  NetStreamWriter() = default;
  NetStreamWriter(uint8_t *buffer, std::size_t capacity) noexcept;

  void reset(uint8_t *buffer, std::size_t capacity) noexcept;
  void clear() noexcept;

  [[nodiscard]] bool fail() const noexcept { return m_fail; }
  [[nodiscard]] bool good() const noexcept { return !m_fail && m_buf != nullptr; }
  explicit operator bool() const noexcept { return good(); }

  [[nodiscard]] std::size_t size() const noexcept { return m_pos; }
  [[nodiscard]] std::size_t capacity() const noexcept { return m_cap; }
  [[nodiscard]] std::size_t remaining() const noexcept {
    return (m_pos < m_cap) ? (m_cap - m_pos) : 0u;
  }
  [[nodiscard]] const uint8_t *data() const noexcept { return m_buf; }
  [[nodiscard]] uint8_t *data() noexcept { return m_buf; }

  NetStreamWriter &operator<<(uint8_t v) noexcept;
  NetStreamWriter &operator<<(int8_t v) noexcept;
  NetStreamWriter &operator<<(uint16_t v) noexcept;
  NetStreamWriter &operator<<(int16_t v) noexcept;
  NetStreamWriter &operator<<(uint32_t v) noexcept;
  NetStreamWriter &operator<<(int32_t v) noexcept;
  NetStreamWriter &operator<<(float v) noexcept;

  /** Write exactly `len` bytes; fails if remaining < len. */
  NetStreamWriter &writeBytes(const void *src, std::size_t len) noexcept;

  /**
   * Fixed-width string field: writes `fixedLen` bytes (truncated or zero-padded).
   * Does not write a length prefix.
   */
  NetStreamWriter &writeFixedString(std::string_view text,
                                    std::size_t fixedLen) noexcept;

private:
  bool ensure(std::size_t n) noexcept;

  uint8_t *m_buf = nullptr;
  std::size_t m_cap = 0;
  std::size_t m_pos = 0;
  bool m_fail = true;
};

/**
 * Fixed-buffer binary reader with stream-style `>>` operators.
 * Underflow / truncated fields set fail() — no heap traffic.
 */
class NetStreamReader {
public:
  NetStreamReader() = default;
  NetStreamReader(const uint8_t *buffer, std::size_t size) noexcept;

  void reset(const uint8_t *buffer, std::size_t size) noexcept;

  [[nodiscard]] bool fail() const noexcept { return m_fail; }
  [[nodiscard]] bool good() const noexcept { return !m_fail && m_buf != nullptr; }
  [[nodiscard]] bool eof() const noexcept { return m_pos >= m_size; }
  explicit operator bool() const noexcept { return good(); }

  [[nodiscard]] std::size_t position() const noexcept { return m_pos; }
  [[nodiscard]] std::size_t size() const noexcept { return m_size; }
  [[nodiscard]] std::size_t remaining() const noexcept {
    return (m_pos < m_size) ? (m_size - m_pos) : 0u;
  }
  [[nodiscard]] const uint8_t *data() const noexcept { return m_buf; }

  NetStreamReader &operator>>(uint8_t &v) noexcept;
  NetStreamReader &operator>>(int8_t &v) noexcept;
  NetStreamReader &operator>>(uint16_t &v) noexcept;
  NetStreamReader &operator>>(int16_t &v) noexcept;
  NetStreamReader &operator>>(uint32_t &v) noexcept;
  NetStreamReader &operator>>(int32_t &v) noexcept;
  NetStreamReader &operator>>(float &v) noexcept;

  NetStreamReader &readBytes(void *dst, std::size_t len) noexcept;

  /**
   * Read `fixedLen` bytes into a caller buffer and NUL-terminate if `outCap > 0`.
   * `outCap` includes room for the terminator when writing a C-string.
   */
  NetStreamReader &readFixedString(char *out, std::size_t outCap,
                                   std::size_t fixedLen) noexcept;

private:
  bool ensure(std::size_t n) noexcept;

  const uint8_t *m_buf = nullptr;
  std::size_t m_size = 0;
  std::size_t m_pos = 0;
  bool m_fail = true;
};

} // namespace thengine::net
