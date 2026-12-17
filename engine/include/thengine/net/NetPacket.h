#pragma once

#include "thengine/net/NetStream.h"
#include "thengine/net/NetTypes.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace thengine::net {

/** Common packet header — 20 bytes on the wire (all big-endian fields). */
struct NetPacketHeader {
  uint32_t magic = kPacketMagic;
  uint16_t protocolVersion = kProtocolVersion;
  uint16_t messageType = static_cast<uint16_t>(NetMessageType::Data);
  uint32_t sessionId = 0;
  uint32_t sequence = 0;
  uint32_t tick = 0;

  static constexpr std::size_t kWireSize = 20;

  [[nodiscard]] bool validate() const noexcept;
  [[nodiscard]] NetMessageType type() const noexcept {
    return static_cast<NetMessageType>(messageType);
  }
};

NetStreamWriter &operator<<(NetStreamWriter &w, const NetPacketHeader &h) noexcept;
NetStreamReader &operator>>(NetStreamReader &r, NetPacketHeader &h) noexcept;

/**
 * Fixed packet buffer owned by the caller / session layer.
 * Zero heap allocation; capacity == kMaxPacketSize.
 */
struct NetPacketBuffer {
  std::array<uint8_t, kMaxPacketSize> bytes{};
  uint16_t size = 0;

  void clear() noexcept {
    size = 0;
  }

  [[nodiscard]] uint8_t *data() noexcept { return bytes.data(); }
  [[nodiscard]] const uint8_t *data() const noexcept { return bytes.data(); }
  [[nodiscard]] std::size_t capacity() const noexcept { return bytes.size(); }
};

/**
 * Begin a packet: write header into `out`, return writer positioned after header.
 * On failure writer is in fail state. Call `finishPacket` when payload is done.
 */
[[nodiscard]] NetStreamWriter beginPacket(NetPacketBuffer &out,
                                          const NetPacketHeader &header) noexcept;

/** Commit writer cursor into `out.size` (no-op / false if writer failed). */
[[nodiscard]] bool finishPacket(NetPacketBuffer &out, const NetStreamWriter &w) noexcept;

/**
 * Parse & validate header from `in`; reader left at payload start on success.
 */
[[nodiscard]] bool readPacketHeader(const NetPacketBuffer &in, NetPacketHeader &outHeader,
                                    NetStreamReader &outReader) noexcept;

/**
 * Signed sequence comparison with wrap-around (a is newer than b).
 */
[[nodiscard]] bool sequenceIsNewer(uint32_t a, uint32_t b) noexcept;

} // namespace thengine::net
