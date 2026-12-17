#include "thengine/net/NetStream.h"
#include "thengine/net/NetEndian.h"

#include <cstring>

namespace thengine::net {

NetStreamWriter::NetStreamWriter(uint8_t *buffer, std::size_t capacity) noexcept {
  reset(buffer, capacity);
}

void NetStreamWriter::reset(uint8_t *buffer, std::size_t capacity) noexcept {
  m_buf = buffer;
  m_cap = capacity;
  m_pos = 0;
  m_fail = (buffer == nullptr || capacity == 0);
}

void NetStreamWriter::clear() noexcept {
  m_pos = 0;
  m_fail = (m_buf == nullptr || m_cap == 0);
}

bool NetStreamWriter::ensure(std::size_t n) noexcept {
  if (m_fail || m_buf == nullptr) {
    m_fail = true;
    return false;
  }
  if (m_pos + n > m_cap) {
    m_fail = true;
    return false;
  }
  return true;
}

NetStreamWriter &NetStreamWriter::writeBytes(const void *src,
                                            std::size_t len) noexcept {
  if (len == 0) {
    return *this;
  }
  if (!ensure(len) || src == nullptr) {
    m_fail = true;
    return *this;
  }
  std::memcpy(m_buf + m_pos, src, len);
  m_pos += len;
  return *this;
}

NetStreamWriter &NetStreamWriter::writeFixedString(std::string_view text,
                                                  std::size_t fixedLen) noexcept {
  if (!ensure(fixedLen)) {
    return *this;
  }
  const std::size_t copy = (text.size() < fixedLen) ? text.size() : fixedLen;
  if (copy > 0) {
    std::memcpy(m_buf + m_pos, text.data(), copy);
  }
  if (copy < fixedLen) {
    std::memset(m_buf + m_pos + copy, 0, fixedLen - copy);
  }
  m_pos += fixedLen;
  return *this;
}

NetStreamWriter &NetStreamWriter::operator<<(uint8_t v) noexcept {
  return writeBytes(&v, 1);
}

NetStreamWriter &NetStreamWriter::operator<<(int8_t v) noexcept {
  return *this << static_cast<uint8_t>(v);
}

NetStreamWriter &NetStreamWriter::operator<<(uint16_t v) noexcept {
  const uint16_t n = toNetwork16(v);
  return writeBytes(&n, sizeof(n));
}

NetStreamWriter &NetStreamWriter::operator<<(int16_t v) noexcept {
  return *this << static_cast<uint16_t>(v);
}

NetStreamWriter &NetStreamWriter::operator<<(uint32_t v) noexcept {
  const uint32_t n = toNetwork32(v);
  return writeBytes(&n, sizeof(n));
}

NetStreamWriter &NetStreamWriter::operator<<(int32_t v) noexcept {
  return *this << static_cast<uint32_t>(v);
}

NetStreamWriter &NetStreamWriter::operator<<(float v) noexcept {
  const uint32_t bits = floatToNetworkBits(v);
  return writeBytes(&bits, sizeof(bits));
}

NetStreamReader::NetStreamReader(const uint8_t *buffer,
                                 std::size_t size) noexcept {
  reset(buffer, size);
}

void NetStreamReader::reset(const uint8_t *buffer, std::size_t size) noexcept {
  m_buf = buffer;
  m_size = size;
  m_pos = 0;
  m_fail = (buffer == nullptr);
}

bool NetStreamReader::ensure(std::size_t n) noexcept {
  if (m_fail || m_buf == nullptr) {
    m_fail = true;
    return false;
  }
  if (m_pos + n > m_size) {
    m_fail = true;
    return false;
  }
  return true;
}

NetStreamReader &NetStreamReader::readBytes(void *dst, std::size_t len) noexcept {
  if (len == 0) {
    return *this;
  }
  if (!ensure(len) || dst == nullptr) {
    m_fail = true;
    return *this;
  }
  std::memcpy(dst, m_buf + m_pos, len);
  m_pos += len;
  return *this;
}

NetStreamReader &NetStreamReader::readFixedString(char *out, std::size_t outCap,
                                                 std::size_t fixedLen) noexcept {
  if (!ensure(fixedLen)) {
    if (out && outCap > 0) {
      out[0] = '\0';
    }
    return *this;
  }
  if (out != nullptr && outCap > 0) {
    const std::size_t copy =
        (fixedLen < outCap - 1u) ? fixedLen : (outCap - 1u);
    std::memcpy(out, m_buf + m_pos, copy);
    // Trim trailing NULs already present; always terminate.
    std::size_t end = copy;
    while (end > 0 && out[end - 1] == '\0') {
      --end;
    }
    out[end] = '\0';
  }
  m_pos += fixedLen;
  return *this;
}

NetStreamReader &NetStreamReader::operator>>(uint8_t &v) noexcept {
  return readBytes(&v, 1);
}

NetStreamReader &NetStreamReader::operator>>(int8_t &v) noexcept {
  uint8_t u = 0;
  *this >> u;
  if (!m_fail) {
    v = static_cast<int8_t>(u);
  }
  return *this;
}

NetStreamReader &NetStreamReader::operator>>(uint16_t &v) noexcept {
  uint16_t n = 0;
  readBytes(&n, sizeof(n));
  if (!m_fail) {
    v = fromNetwork16(n);
  }
  return *this;
}

NetStreamReader &NetStreamReader::operator>>(int16_t &v) noexcept {
  uint16_t u = 0;
  *this >> u;
  if (!m_fail) {
    v = static_cast<int16_t>(u);
  }
  return *this;
}

NetStreamReader &NetStreamReader::operator>>(uint32_t &v) noexcept {
  uint32_t n = 0;
  readBytes(&n, sizeof(n));
  if (!m_fail) {
    v = fromNetwork32(n);
  }
  return *this;
}

NetStreamReader &NetStreamReader::operator>>(int32_t &v) noexcept {
  uint32_t u = 0;
  *this >> u;
  if (!m_fail) {
    v = static_cast<int32_t>(u);
  }
  return *this;
}

NetStreamReader &NetStreamReader::operator>>(float &v) noexcept {
  uint32_t bits = 0;
  readBytes(&bits, sizeof(bits));
  if (!m_fail) {
    v = floatFromNetworkBits(bits);
  }
  return *this;
}

} // namespace thengine::net
