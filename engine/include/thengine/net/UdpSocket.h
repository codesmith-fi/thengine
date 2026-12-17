#pragma once

#include "thengine/net/NetTypes.h"
#include "thengine/net/UdpEndpoint.h"

#include <cstddef>
#include <cstdint>

namespace thengine::net {

/**
 * Non-blocking IPv4 UDP socket. Hot-path send/recv use caller buffers only.
 * `WouldBlock` is a normal idle result, not a hard failure.
 */
class UdpSocket {
public:
  UdpSocket() = default;
  ~UdpSocket();

  UdpSocket(const UdpSocket &) = delete;
  UdpSocket &operator=(const UdpSocket &) = delete;
  UdpSocket(UdpSocket &&other) noexcept;
  UdpSocket &operator=(UdpSocket &&other) noexcept;

  /** Create socket and put it in non-blocking mode. */
  [[nodiscard]] NetResult open() noexcept;

  /** Bind to local IPv4 endpoint (address 0 = INADDR_ANY). */
  [[nodiscard]] NetResult bind(const UdpEndpoint &local) noexcept;

  /** Convenience: bind INADDR_ANY:port. */
  [[nodiscard]] NetResult bind(uint16_t port) noexcept {
    return bind(UdpEndpoint::any(port));
  }

  [[nodiscard]] NetResult sendTo(const uint8_t *data, std::size_t len,
                                 const UdpEndpoint &to) noexcept;

  /**
   * Receive one datagram into `data` (capacity `cap`).
   * On Ok: `outLen` and `from` are set. On WouldBlock: no datagram ready.
   */
  [[nodiscard]] NetResult recvFrom(uint8_t *data, std::size_t cap, std::size_t &outLen,
                                   UdpEndpoint &from) noexcept;

  void close() noexcept;

  [[nodiscard]] bool isOpen() const noexcept { return m_fd != kInvalid; }
  [[nodiscard]] uint16_t boundPort() const noexcept { return m_boundPort; }

private:
  [[nodiscard]] NetResult setNonBlocking() noexcept;

#if defined(_WIN32)
  using SocketHandle = std::uintptr_t;
  static constexpr SocketHandle kInvalid = static_cast<SocketHandle>(~0ull);
#else
  using SocketHandle = int;
  static constexpr SocketHandle kInvalid = -1;
#endif

  SocketHandle m_fd = kInvalid;
  uint16_t m_boundPort = 0;
  bool m_wsaOwned = false;
};

} // namespace thengine::net
