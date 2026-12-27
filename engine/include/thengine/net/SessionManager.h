#pragma once

#include "thengine/net/NetPacket.h"
#include "thengine/net/NetSession.h"
#include "thengine/net/NetTypes.h"
#include "thengine/net/UdpEndpoint.h"
#include "thengine/net/UdpSocket.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace thengine::net {

enum class SessionRole : uint8_t { Host = 0, Client = 1 };

/**
 * Connection + multi-session lifecycle over UDP.
 * Host: bind, accept Hello → Welcome (or Reject when full).
 * Client: send Hello, wait Welcome.
 * Zero heap allocation — fixed session table + packet buffers.
 */
class SessionManager {
public:
  static constexpr double kDefaultTimeoutSec = 5.0;
  static constexpr double kDefaultHeartbeatSec = 1.0;
  static constexpr double kDefaultConnectTimeoutSec = 3.0;
  static constexpr std::size_t kRejectReasonLen = 32;

  SessionManager() = default;

  void setRole(SessionRole role) noexcept { m_role = role; }
  [[nodiscard]] SessionRole role() const noexcept { return m_role; }

  void setTimeoutSec(double sec) noexcept { m_timeoutSec = sec; }
  void setHeartbeatSec(double sec) noexcept { m_heartbeatSec = sec; }
  void setConnectTimeoutSec(double sec) noexcept { m_connectTimeoutSec = sec; }

  /** Host: open + bind local port. */
  [[nodiscard]] NetResult host(uint16_t port) noexcept;

  /** Client: open (ephemeral bind) and begin Hello handshake to `server`. */
  [[nodiscard]] NetResult connect(const UdpEndpoint &server, double nowSec) noexcept;

  void disconnect() noexcept;
  void close() noexcept;

  /**
   * Pump socket RX, handle handshake/heartbeat, expire sessions.
   * `nowSec` is monotonic seconds from the caller.
   */
  void update(double nowSec) noexcept;

  /**
   * Build + send a Data packet on an established session.
   * `writePayload(writer)` appends after the header; must not allocate.
   */
  template <typename PayloadFn>
  [[nodiscard]] NetResult sendData(uint32_t sessionId, uint32_t tick, PayloadFn &&writePayload,
                                   double nowSec) noexcept;

  /** Send Heartbeat on all Connected sessions (also called from update). */
  void sendHeartbeats(double nowSec) noexcept;

  [[nodiscard]] UdpSocket &socket() noexcept { return m_socket; }
  [[nodiscard]] const UdpSocket &socket() const noexcept { return m_socket; }

  [[nodiscard]] std::size_t activeSessionCount() const noexcept;
  [[nodiscard]] NetSession *findSession(uint32_t sessionId) noexcept;
  [[nodiscard]] const NetSession *findSession(uint32_t sessionId) const noexcept;
  [[nodiscard]] NetSession *sessionAt(std::size_t index) noexcept;
  [[nodiscard]] const NetSession *sessionAt(std::size_t index) const noexcept;

  /** Client convenience: local session id after Welcome (0 if not connected). */
  [[nodiscard]] uint32_t localSessionId() const noexcept { return m_localSessionId; }
  [[nodiscard]] bool isConnected() const noexcept;

  /**
   * Pop next validated application Data payload (header stripped).
   * Fixed ring of pending datagrams (Zero-Allocation) so chat + state
   * packets in the same tick are not overwritten.
   */
  [[nodiscard]] bool takeNextData(uint32_t &outSessionId, NetStreamReader &outReader) noexcept;

  /** @deprecated Prefer takeNextData — kept as an alias. */
  [[deprecated("Use takeNextData instead")]]
  [[nodiscard]] bool takeLastData(uint32_t &outSessionId, NetStreamReader &outReader) noexcept {
    return takeNextData(outSessionId, outReader);
  }

  /** Broadcast Data to every Connected session (skips Free slots). */
  template <typename PayloadFn>
  void broadcastData(uint32_t tick, PayloadFn &&writePayload, double nowSec) noexcept;

  /** Inject a packet as if received (unit tests / custom transports). */
  void handleDatagram(const uint8_t *data, std::size_t len, const UdpEndpoint &from,
                      double nowSec) noexcept;

private:
  [[nodiscard]] NetSession *allocSession() noexcept;
  [[nodiscard]] NetSession *findByEndpoint(const UdpEndpoint &ep) noexcept;
  [[nodiscard]] uint32_t allocSessionId() noexcept;

  void handleHello(NetStreamReader &reader, const NetPacketHeader &header,
                   const UdpEndpoint &from, double nowSec) noexcept;
  void handleWelcome(NetStreamReader &reader, const NetPacketHeader &header,
                     const UdpEndpoint &from, double nowSec) noexcept;
  void handleReject(NetStreamReader &reader, const UdpEndpoint &from,
                    double nowSec) noexcept;
  void handleHeartbeat(const NetPacketHeader &header, NetSession &session,
                       double nowSec) noexcept;
  void handleDisconnect(NetSession &session) noexcept;
  void handleData(const NetPacketHeader &header, NetStreamReader &reader,
                  NetSession &session, double nowSec) noexcept;

  void sendRaw(const NetPacketBuffer &packet, const UdpEndpoint &to) noexcept;
  void expireSessions(double nowSec) noexcept;

  SessionRole m_role = SessionRole::Host;
  UdpSocket m_socket;
  std::array<NetSession, kMaxSessions> m_sessions{};
  uint32_t m_nextSessionId = 1;
  uint32_t m_localSessionId = 0;
  UdpEndpoint m_pendingServer{};
  double m_timeoutSec = kDefaultTimeoutSec;
  double m_heartbeatSec = kDefaultHeartbeatSec;
  double m_connectTimeoutSec = kDefaultConnectTimeoutSec;

  // One update() reads at most this many datagrams, and the pending queue holds
  // them all, so a consumer that drains after every update loses none.
  static constexpr std::size_t kMaxDatagramsPerUpdate = 64;
  static constexpr std::size_t kPendingDataCapacity = kMaxDatagramsPerUpdate;

  struct PendingData {
    uint32_t sessionId = 0;
    NetPacketBuffer payload{};
  };

  NetPacketBuffer m_tx{};
  NetPacketBuffer m_rx{};
  std::array<PendingData, kPendingDataCapacity> m_pendingData{};
  std::size_t m_pendingHead = 0;
  std::size_t m_pendingCount = 0;
};

template <typename PayloadFn>
NetResult SessionManager::sendData(uint32_t sessionId, uint32_t tick, PayloadFn &&writePayload,
                                   double nowSec) noexcept {
  NetSession *session = findSession(sessionId);
  if (!session || session->state != SessionState::Connected) {
    return NetResult::NotReady;
  }

  NetPacketHeader header;
  header.messageType = static_cast<uint16_t>(NetMessageType::Data);
  header.sessionId = session->sessionId;
  header.sequence = session->nextSendSequence();
  header.tick = tick;

  NetStreamWriter w = beginPacket(m_tx, header);
  if (!w) {
    return NetResult::BufferOverflow;
  }
  writePayload(w);
  if (!w || !finishPacket(m_tx, w)) {
    return NetResult::BufferOverflow;
  }
  sendRaw(m_tx, session->endpoint);
  session->lastSendTimeSec = nowSec;
  return NetResult::Ok;
}

template <typename PayloadFn>
void SessionManager::broadcastData(uint32_t tick, PayloadFn &&writePayload,
                                   double nowSec) noexcept {
  for (NetSession &session : m_sessions) {
    if (session.state != SessionState::Connected) {
      continue;
    }
    (void)sendData(session.sessionId, tick, writePayload, nowSec);
  }
}

} // namespace thengine::net
