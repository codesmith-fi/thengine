#include "thengine/net/SessionManager.h"

#include <cstring>

namespace thengine::net {

NetResult SessionManager::host(uint16_t port) noexcept {
  close();
  m_role = SessionRole::Host;
  m_localSessionId = 0;
  const NetResult r = m_socket.bind(port);
  return r;
}

NetResult SessionManager::connect(const UdpEndpoint &server, double nowSec) noexcept {
  close();
  m_role = SessionRole::Client;
  m_pendingServer = server;
  m_localSessionId = 0;

  NetResult r = m_socket.bind(UdpEndpoint::any(0));
  if (r != NetResult::Ok) {
    return r;
  }

  NetSession *slot = allocSession();
  if (!slot) {
    close();
    return NetResult::Full;
  }
  slot->state = SessionState::Connecting;
  slot->sessionId = 0; // assigned on Welcome
  slot->endpoint = server;
  slot->connectStartTimeSec = nowSec;
  slot->lastRecvTimeSec = nowSec;
  slot->lastSendTimeSec = nowSec;

  NetPacketHeader header;
  header.messageType = static_cast<uint16_t>(NetMessageType::Hello);
  header.sessionId = 0;
  header.sequence = slot->nextSendSequence();
  header.tick = 0;

  NetStreamWriter w = beginPacket(m_tx, header);
  // Optional client token / protocol note (fixed 8 bytes)
  w.writeFixedString("THCLIENT", 8);
  if (!w || !finishPacket(m_tx, w)) {
    close();
    return NetResult::BufferOverflow;
  }
  sendRaw(m_tx, server);
  return NetResult::Ok;
}

void SessionManager::disconnect() noexcept {
  for (NetSession &s : m_sessions) {
    if (!s.isActive()) {
      continue;
    }
    NetPacketHeader header;
    header.messageType = static_cast<uint16_t>(NetMessageType::Disconnect);
    header.sessionId = s.sessionId;
    header.sequence = s.nextSendSequence();
    header.tick = s.lastRecvTick;
    NetStreamWriter w = beginPacket(m_tx, header);
    if (w && finishPacket(m_tx, w)) {
      sendRaw(m_tx, s.endpoint);
    }
    s.reset();
  }
  m_localSessionId = 0;
}

void SessionManager::close() noexcept {
  disconnect();
  m_socket.close();
  for (NetSession &s : m_sessions) {
    s.reset();
  }
  m_pendingHead = 0;
  m_pendingCount = 0;
  m_localSessionId = 0;
  m_pendingServer = {};
}

void SessionManager::update(double nowSec) noexcept {
  if (!m_socket.isOpen()) {
    return;
  }

  // Drain RX (bounded per tick to avoid livelock)
  for (std::size_t i = 0; i < kMaxDatagramsPerUpdate; ++i) {
    std::size_t len = 0;
    UdpEndpoint from{};
    const NetResult rr =
        m_socket.recvFrom(m_rx.data(), m_rx.capacity(), len, from);
    if (rr == NetResult::WouldBlock) {
      break;
    }
    if (rr != NetResult::Ok || len == 0 || len > kMaxPacketSize) {
      continue;
    }
    m_rx.size = static_cast<uint16_t>(len);
    handleDatagram(m_rx.data(), len, from, nowSec);
  }

  sendHeartbeats(nowSec);
  expireSessions(nowSec);
}

void SessionManager::handleDatagram(const uint8_t *data, std::size_t len,
                                    const UdpEndpoint &from, double nowSec) noexcept {
  if (data == nullptr || len < NetPacketHeader::kWireSize || len > kMaxPacketSize) {
    return;
  }
  NetPacketBuffer tmp{};
  std::memcpy(tmp.data(), data, len);
  tmp.size = static_cast<uint16_t>(len);

  NetPacketHeader header{};
  NetStreamReader reader;
  if (!readPacketHeader(tmp, header, reader)) {
    return;
  }

  switch (header.type()) {
  case NetMessageType::Hello:
    handleHello(reader, header, from, nowSec);
    break;
  case NetMessageType::Welcome:
    handleWelcome(reader, header, from, nowSec);
    break;
  case NetMessageType::Reject:
    handleReject(reader, from, nowSec);
    break;
  case NetMessageType::Heartbeat:
  case NetMessageType::Data:
  case NetMessageType::Disconnect: {
    NetSession *session = findSession(header.sessionId);
    if (!session) {
      session = findByEndpoint(from);
    }
    if (!session || !session->isActive()) {
      break;
    }
    if (header.type() == NetMessageType::Disconnect) {
      handleDisconnect(*session);
      break;
    }
    // Heartbeats only refresh liveness — they must NOT participate in Data
    // seq/tick gating. Using peer lastRecvTick on outbound heartbeats previously
    // poisoned acceptIncoming and dropped WorldState / Chat packets.
    if (header.type() == NetMessageType::Heartbeat) {
      session->lastRecvTimeSec = nowSec;
      session->endpoint = from;
      handleHeartbeat(header, *session, nowSec);
      break;
    }
    if (!session->acceptIncoming(header.sequence, header.tick)) {
      break;
    }
    session->lastRecvTimeSec = nowSec;
    session->endpoint = from;
    handleData(header, reader, *session, nowSec);
    break;
  }
  default:
    break;
  }
}

void SessionManager::handleHello(NetStreamReader &reader, const NetPacketHeader &header,
                                 const UdpEndpoint &from, double nowSec) noexcept {
  (void)header;
  if (m_role != SessionRole::Host) {
    return;
  }
  // Ignore payload token if present
  char token[9]{};
  if (reader.remaining() >= 8) {
    reader.readFixedString(token, sizeof(token), 8);
  }

  if (NetSession *existing = findByEndpoint(from)) {
    // Re-Hello from same peer — re-send Welcome
    NetPacketHeader welcome;
    welcome.messageType = static_cast<uint16_t>(NetMessageType::Welcome);
    welcome.sessionId = existing->sessionId;
    welcome.sequence = existing->nextSendSequence();
    welcome.tick = 0;
    NetStreamWriter w = beginPacket(m_tx, welcome);
    w << existing->sessionId;
    if (w && finishPacket(m_tx, w)) {
      sendRaw(m_tx, from);
      existing->lastSendTimeSec = nowSec;
      existing->lastRecvTimeSec = nowSec;
    }
    return;
  }

  NetSession *slot = allocSession();
  if (!slot) {
    NetPacketHeader reject;
    reject.messageType = static_cast<uint16_t>(NetMessageType::Reject);
    reject.sessionId = 0;
    reject.sequence = 1;
    reject.tick = 0;
    NetStreamWriter w = beginPacket(m_tx, reject);
    w.writeFixedString("FULL", kRejectReasonLen);
    if (w && finishPacket(m_tx, w)) {
      sendRaw(m_tx, from);
    }
    return;
  }

  slot->state = SessionState::Connected;
  slot->sessionId = allocSessionId();
  slot->endpoint = from;
  slot->lastRecvTimeSec = nowSec;
  slot->lastSendTimeSec = nowSec;
  slot->connectStartTimeSec = nowSec;
  slot->hasReceived = true;
  slot->lastRecvSequence = header.sequence;
  slot->lastRecvTick = header.tick;

  NetPacketHeader welcome;
  welcome.messageType = static_cast<uint16_t>(NetMessageType::Welcome);
  welcome.sessionId = slot->sessionId;
  welcome.sequence = slot->nextSendSequence();
  welcome.tick = 0;
  NetStreamWriter w = beginPacket(m_tx, welcome);
  w << slot->sessionId;
  if (w && finishPacket(m_tx, w)) {
    sendRaw(m_tx, from);
  }
}

void SessionManager::handleWelcome(NetStreamReader &reader, const NetPacketHeader &header,
                                   const UdpEndpoint &from, double nowSec) noexcept {
  if (m_role != SessionRole::Client) {
    return;
  }
  if (m_pendingServer.port != 0 && from != m_pendingServer) {
    return;
  }
  uint32_t assigned = 0;
  reader >> assigned;
  if (!reader || assigned == 0) {
    assigned = header.sessionId;
  }
  if (assigned == 0) {
    return;
  }

  NetSession *slot = nullptr;
  for (NetSession &s : m_sessions) {
    if (s.state == SessionState::Connecting) {
      slot = &s;
      break;
    }
  }
  if (!slot) {
    slot = findByEndpoint(from);
  }
  if (!slot) {
    return;
  }

  slot->state = SessionState::Connected;
  slot->sessionId = assigned;
  slot->endpoint = from;
  slot->lastRecvTimeSec = nowSec;
  slot->lastSendTimeSec = nowSec;
  slot->hasReceived = true;
  slot->lastRecvSequence = header.sequence;
  slot->lastRecvTick = header.tick;
  m_localSessionId = assigned;
}

void SessionManager::handleReject(NetStreamReader &reader, const UdpEndpoint &from,
                                  double nowSec) noexcept {
  (void)reader;
  (void)nowSec;
  if (m_role != SessionRole::Client) {
    return;
  }
  if (m_pendingServer.port != 0 && from != m_pendingServer) {
    return;
  }
  for (NetSession &s : m_sessions) {
    if (s.endpoint == from || s.state == SessionState::Connecting) {
      s.reset();
    }
  }
  m_localSessionId = 0;
}

void SessionManager::handleHeartbeat(const NetPacketHeader &header, NetSession &session,
                                     double nowSec) noexcept {
  (void)header;
  session.lastRecvTimeSec = nowSec;
}

void SessionManager::handleDisconnect(NetSession &session) noexcept {
  if (m_localSessionId == session.sessionId) {
    m_localSessionId = 0;
  }
  session.reset();
}

void SessionManager::handleData(const NetPacketHeader &header, NetStreamReader &reader,
                                NetSession &session, double nowSec) noexcept {
  (void)nowSec;
  (void)header;
  const std::size_t payloadOffset = reader.position();
  const std::size_t payloadLen = reader.remaining();
  if (payloadLen > kMaxPacketSize) {
    return;
  }
  if (m_pendingCount >= m_pendingData.size()) {
    // Drop oldest to make room (prefer freshest game state)
    m_pendingHead = (m_pendingHead + 1) % m_pendingData.size();
    --m_pendingCount;
  }
  const std::size_t idx = (m_pendingHead + m_pendingCount) % m_pendingData.size();
  PendingData &slot = m_pendingData[idx];
  slot.sessionId = session.sessionId;
  std::memcpy(slot.payload.data(), reader.data() + payloadOffset, payloadLen);
  slot.payload.size = static_cast<uint16_t>(payloadLen);
  ++m_pendingCount;
}

void SessionManager::sendHeartbeats(double nowSec) noexcept {
  for (NetSession &s : m_sessions) {
    if (s.state != SessionState::Connected) {
      continue;
    }
    if (m_heartbeatSec <= 0.0 || (nowSec - s.lastSendTimeSec) < m_heartbeatSec) {
      continue;
    }
    NetPacketHeader header;
    header.messageType = static_cast<uint16_t>(NetMessageType::Heartbeat);
    header.sessionId = s.sessionId;
    header.sequence = s.nextSendSequence();
    header.tick = 0; // Liveness-only; must not participate in Data tick gating.
    NetStreamWriter w = beginPacket(m_tx, header);
    if (w && finishPacket(m_tx, w)) {
      sendRaw(m_tx, s.endpoint);
      s.lastSendTimeSec = nowSec;
    }
  }
}

void SessionManager::expireSessions(double nowSec) noexcept {
  for (NetSession &s : m_sessions) {
    if (s.state == SessionState::Connecting) {
      if ((nowSec - s.connectStartTimeSec) > m_connectTimeoutSec) {
        s.reset();
        if (m_role == SessionRole::Client) {
          m_localSessionId = 0;
        }
      }
      continue;
    }
    if (s.state == SessionState::Connected) {
      if ((nowSec - s.lastRecvTimeSec) > m_timeoutSec) {
        if (m_localSessionId == s.sessionId) {
          m_localSessionId = 0;
        }
        s.reset();
      }
    }
  }
}

void SessionManager::sendRaw(const NetPacketBuffer &packet,
                             const UdpEndpoint &to) noexcept {
  if (!m_socket.isOpen() || packet.size == 0) {
    return;
  }
  (void)m_socket.sendTo(packet.data(), packet.size, to);
}

NetSession *SessionManager::allocSession() noexcept {
  for (NetSession &s : m_sessions) {
    if (s.state == SessionState::Free) {
      s.reset();
      return &s;
    }
  }
  return nullptr;
}

NetSession *SessionManager::findByEndpoint(const UdpEndpoint &ep) noexcept {
  for (NetSession &s : m_sessions) {
    if (s.isActive() && s.endpoint == ep) {
      return &s;
    }
  }
  return nullptr;
}

uint32_t SessionManager::allocSessionId() noexcept {
  uint32_t id = m_nextSessionId++;
  if (m_nextSessionId == 0) {
    m_nextSessionId = 1;
  }
  return id;
}

NetSession *SessionManager::findSession(uint32_t sessionId) noexcept {
  if (sessionId == 0) {
    return nullptr;
  }
  for (NetSession &s : m_sessions) {
    if (s.isActive() && s.sessionId == sessionId) {
      return &s;
    }
  }
  return nullptr;
}

const NetSession *SessionManager::findSession(uint32_t sessionId) const noexcept {
  return const_cast<SessionManager *>(this)->findSession(sessionId);
}

NetSession *SessionManager::sessionAt(std::size_t index) noexcept {
  if (index >= m_sessions.size()) {
    return nullptr;
  }
  return &m_sessions[index];
}

const NetSession *SessionManager::sessionAt(std::size_t index) const noexcept {
  return const_cast<SessionManager *>(this)->sessionAt(index);
}

std::size_t SessionManager::activeSessionCount() const noexcept {
  std::size_t n = 0;
  for (const NetSession &s : m_sessions) {
    if (s.isActive()) {
      ++n;
    }
  }
  return n;
}

bool SessionManager::isConnected() const noexcept {
  if (m_role == SessionRole::Client) {
    const NetSession *s = findSession(m_localSessionId);
    return s != nullptr && s->state == SessionState::Connected;
  }
  return activeSessionCount() > 0;
}

bool SessionManager::takeNextData(uint32_t &outSessionId,
                                  NetStreamReader &outReader) noexcept {
  if (m_pendingCount == 0) {
    return false;
  }
  PendingData &slot = m_pendingData[m_pendingHead];
  outSessionId = slot.sessionId;
  outReader.reset(slot.payload.data(), slot.payload.size);
  m_pendingHead = (m_pendingHead + 1) % m_pendingData.size();
  --m_pendingCount;
  return true;
}

} // namespace thengine::net
