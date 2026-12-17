#include "thengine/net/NetPacket.h"

namespace thengine::net {

bool NetPacketHeader::validate() const noexcept {
  return magic == kPacketMagic && protocolVersion == kProtocolVersion;
}

NetStreamWriter &operator<<(NetStreamWriter &w, const NetPacketHeader &h) noexcept {
  w << h.magic << h.protocolVersion << h.messageType << h.sessionId << h.sequence
    << h.tick;
  return w;
}

NetStreamReader &operator>>(NetStreamReader &r, NetPacketHeader &h) noexcept {
  r >> h.magic >> h.protocolVersion >> h.messageType >> h.sessionId >> h.sequence >>
      h.tick;
  return r;
}

NetStreamWriter beginPacket(NetPacketBuffer &out,
                            const NetPacketHeader &header) noexcept {
  out.clear();
  NetStreamWriter w(out.data(), out.capacity());
  w << header;
  return w;
}

bool finishPacket(NetPacketBuffer &out, const NetStreamWriter &w) noexcept {
  if (!w || w.size() > out.capacity() || w.size() > 0xFFFFu) {
    out.size = 0;
    return false;
  }
  out.size = static_cast<uint16_t>(w.size());
  return true;
}

bool readPacketHeader(const NetPacketBuffer &in, NetPacketHeader &outHeader,
                      NetStreamReader &outReader) noexcept {
  if (in.size < NetPacketHeader::kWireSize) {
    return false;
  }
  outReader.reset(in.data(), in.size);
  outReader >> outHeader;
  if (!outReader || !outHeader.validate()) {
    return false;
  }
  return true;
}

bool sequenceIsNewer(uint32_t a, uint32_t b) noexcept {
  if (a == b) {
    return false;
  }
  // Treat difference as signed int32 wrap space.
  return static_cast<int32_t>(a - b) > 0;
}

} // namespace thengine::net
