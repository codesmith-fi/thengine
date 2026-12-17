#pragma once

#include <cstddef>
#include <cstdint>

namespace thengine::net {

/** UDP MTU-friendly payload ceiling (leaves room for IP/UDP headers). */
inline constexpr std::size_t kMaxPacketSize = 1200;

/** Fixed session table capacity (Zero-Allocation). */
inline constexpr std::size_t kMaxSessions = 16;

/** Protocol identity written into every packet header. */
inline constexpr uint32_t kPacketMagic = 0x54484E54u; // 'THNT'
inline constexpr uint16_t kProtocolVersion = 1;

enum class NetResult : uint8_t {
  Ok = 0,
  WouldBlock,
  Failed,
  Closed,
  BufferOverflow,
  BufferUnderflow,
  InvalidPacket,
  Rejected,
  Full,
  TimedOut,
  NotReady
};

enum class NetMessageType : uint16_t {
  Hello = 1,
  Welcome = 2,
  Reject = 3,
  Heartbeat = 4,
  Disconnect = 5,
  Data = 10
};

enum class SessionState : uint8_t {
  Free = 0,
  Connecting,
  Connected,
  TimedOut,
  Disconnected
};

[[nodiscard]] inline bool netResultOk(NetResult r) noexcept {
  return r == NetResult::Ok;
}

} // namespace thengine::net
