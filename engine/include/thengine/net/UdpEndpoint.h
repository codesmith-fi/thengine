#pragma once

#include <cstdint>

namespace thengine::net {

/**
 * IPv4 UDP endpoint. `address` is host-order IPv4 (e.g. 127.0.0.1 → 0x7F000001).
 * `port` is host-order.
 */
struct UdpEndpoint {
  uint32_t address = 0;
  uint16_t port = 0;

  [[nodiscard]] static UdpEndpoint loopback(uint16_t port) noexcept {
    return UdpEndpoint{0x7F000001u, port};
  }

  [[nodiscard]] static UdpEndpoint any(uint16_t port = 0) noexcept {
    return UdpEndpoint{0u, port};
  }

  [[nodiscard]] bool operator==(const UdpEndpoint &o) const noexcept {
    return address == o.address && port == o.port;
  }

  [[nodiscard]] bool operator!=(const UdpEndpoint &o) const noexcept {
    return !(*this == o);
  }
};

} // namespace thengine::net
