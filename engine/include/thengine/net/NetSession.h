#pragma once

#include "thengine/net/NetPacket.h"
#include "thengine/net/NetTypes.h"
#include "thengine/net/UdpEndpoint.h"

#include <cstdint>

namespace thengine::net {

/** Per-peer session slot (fixed storage inside SessionManager). */
struct NetSession {
  SessionState state = SessionState::Free;
  uint32_t sessionId = 0;
  UdpEndpoint endpoint{};
  uint32_t lastSentSequence = 0;
  uint32_t lastRecvSequence = 0;
  uint32_t lastRecvTick = 0;
  double lastRecvTimeSec = 0.0;
  double lastSendTimeSec = 0.0;
  double connectStartTimeSec = 0.0;
  bool hasReceived = false;

  void reset() noexcept {
    state = SessionState::Free;
    sessionId = 0;
    endpoint = {};
    lastSentSequence = 0;
    lastRecvSequence = 0;
    lastRecvTick = 0;
    lastRecvTimeSec = 0.0;
    lastSendTimeSec = 0.0;
    connectStartTimeSec = 0.0;
    hasReceived = false;
  }

  [[nodiscard]] bool isActive() const noexcept {
    return state == SessionState::Connecting || state == SessionState::Connected;
  }

  /**
   * Accept incoming seq/tick only when newer than last accepted state.
   * Policy: newer `tick` wins; equal tick requires newer `sequence`.
   * Duplicates and reordered older packets return false.
   */
  [[nodiscard]] bool acceptIncoming(uint32_t sequence, uint32_t tick) noexcept {
    if (!isActive()) {
      return false;
    }
    if (!hasReceived) {
      hasReceived = true;
      lastRecvSequence = sequence;
      lastRecvTick = tick;
      return true;
    }
    if (sequenceIsNewer(tick, lastRecvTick)) {
      lastRecvSequence = sequence;
      lastRecvTick = tick;
      return true;
    }
    if (tick == lastRecvTick && sequenceIsNewer(sequence, lastRecvSequence)) {
      lastRecvSequence = sequence;
      lastRecvTick = tick;
      return true;
    }
    return false;
  }

  [[nodiscard]] uint32_t nextSendSequence() noexcept {
    ++lastSentSequence;
    return lastSentSequence;
  }
};

} // namespace thengine::net
