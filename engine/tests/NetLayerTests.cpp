#include "thengine/net/Net.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

namespace {

int g_failures = 0;

void expectTrue(bool cond, const char *msg) {
  if (!cond) {
    std::fprintf(stderr, "[FAIL] %s\n", msg);
    ++g_failures;
  }
}

using namespace thengine::net;

void testStreamRoundTripAndBounds() {
  std::array<uint8_t, 64> buf{};
  NetStreamWriter w(buf.data(), buf.size());
  const uint8_t u8 = 0xABu;
  const int8_t i8 = -5;
  const uint16_t u16 = 0xBEEFu;
  const int16_t i16 = -300;
  const uint32_t u32 = 0xDEADBEEFu;
  const int32_t i32 = -100000;
  const float f = 3.1415926f;

  w << u8 << i8 << u16 << i16 << u32 << i32 << f;
  w.writeFixedString("HELLO", 8);
  expectTrue(w.good(), "Writer must succeed for in-range payload");
  expectTrue(w.size() == 1 + 1 + 2 + 2 + 4 + 4 + 4 + 8, "Writer size matches fields");

  NetStreamReader r(buf.data(), w.size());
  uint8_t ou8 = 0;
  int8_t oi8 = 0;
  uint16_t ou16 = 0;
  int16_t oi16 = 0;
  uint32_t ou32 = 0;
  int32_t oi32 = 0;
  float of = 0.0f;
  char str[9]{};
  r >> ou8 >> oi8 >> ou16 >> oi16 >> ou32 >> oi32 >> of;
  r.readFixedString(str, sizeof(str), 8);
  expectTrue(r.good(), "Reader must succeed");
  expectTrue(ou8 == u8 && oi8 == i8, "8-bit roundtrip");
  expectTrue(ou16 == u16 && oi16 == i16, "16-bit roundtrip");
  expectTrue(ou32 == u32 && oi32 == i32, "32-bit roundtrip");
  expectTrue(std::fabs(of - f) < 1e-6f, "float roundtrip");
  expectTrue(std::strcmp(str, "HELLO") == 0, "fixed string roundtrip");

  // Overflow
  std::array<uint8_t, 4> tiny{};
  NetStreamWriter wo(tiny.data(), tiny.size());
  wo << uint32_t{1} << uint32_t{2};
  expectTrue(wo.fail(), "Writer overflow must set fail");

  // Underflow
  NetStreamReader ru(tiny.data(), 2);
  uint32_t x = 0;
  ru >> x;
  expectTrue(ru.fail(), "Reader underflow must set fail");
}

void testPacketHeaderCodec() {
  NetPacketBuffer packet;
  NetPacketHeader h;
  h.messageType = static_cast<uint16_t>(NetMessageType::Data);
  h.sessionId = 42;
  h.sequence = 7;
  h.tick = 99;

  NetStreamWriter w = beginPacket(packet, h);
  w << uint16_t{1234};
  expectTrue(finishPacket(packet, w), "finishPacket ok");
  expectTrue(packet.size == NetPacketHeader::kWireSize + 2, "packet size");

  NetPacketHeader out{};
  NetStreamReader r;
  expectTrue(readPacketHeader(packet, out, r), "header validate");
  expectTrue(out.sessionId == 42 && out.sequence == 7 && out.tick == 99, "header fields");
  uint16_t payload = 0;
  r >> payload;
  expectTrue(payload == 1234, "payload after header");

  expectTrue(sequenceIsNewer(5, 4), "seq 5 newer than 4");
  expectTrue(!sequenceIsNewer(4, 5), "seq 4 not newer than 5");
  expectTrue(sequenceIsNewer(0, 0xFFFFFFFEu), "seq wrap newer");
}

void testSessionSeqAndTimeout() {
  NetSession s;
  s.state = SessionState::Connected;
  s.sessionId = 1;
  expectTrue(s.acceptIncoming(1, 10), "first packet accepted");
  expectTrue(!s.acceptIncoming(1, 10), "duplicate rejected");
  expectTrue(!s.acceptIncoming(1, 9), "older tick rejected");
  expectTrue(s.acceptIncoming(2, 10), "newer seq same tick accepted");
  expectTrue(s.acceptIncoming(1, 11), "newer tick accepted");

  // In-memory handshake + timeout via SessionManager without relying on racey sleeps
  SessionManager host;
  expectTrue(host.host(0) == NetResult::Ok, "host bind ephemeral");
  const uint16_t hostPort = host.socket().boundPort();
  expectTrue(hostPort != 0, "ephemeral port assigned");

  SessionManager client;
  expectTrue(client.connect(UdpEndpoint::loopback(hostPort), 0.0) == NetResult::Ok,
             "client connect Hello");

  // Exchange until connected (poll both sides)
  bool connected = false;
  for (int i = 0; i < 50; ++i) {
    host.update(0.01 * i);
    client.update(0.01 * i);
    if (client.isConnected() && host.activeSessionCount() == 1) {
      connected = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  expectTrue(connected, "handshake completes on loopback");
  expectTrue(client.localSessionId() != 0, "client got session id");

  // Data roundtrip
  const uint32_t sid = client.localSessionId();
  expectTrue(client.sendData(
                   sid, 1,
                   [](NetStreamWriter &w) {
                     w << uint32_t{0xCAFEBABEu} << float{1.5f};
                   },
                   1.0) == NetResult::Ok,
             "client sendData");

  bool gotData = false;
  for (int i = 0; i < 40; ++i) {
    host.update(1.0 + 0.01 * i);
    uint32_t recvSid = 0;
    NetStreamReader payload;
    if (host.takeNextData(recvSid, payload)) {
      uint32_t magic = 0;
      float fv = 0.0f;
      payload >> magic >> fv;
      expectTrue(payload.good() && magic == 0xCAFEBABEu && std::fabs(fv - 1.5f) < 1e-6f,
                 "host received payload");
      gotData = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  expectTrue(gotData, "host got client data packet");

  // A burst that arrives between two updates (a late network thread) stays whole.
  constexpr uint32_t kBurst = 50;
  for (uint32_t i = 0; i < kBurst; ++i) {
    expectTrue(client.sendData(
                     sid, 2 + i, [i](NetStreamWriter &w) { w << i; }, 1.5) == NetResult::Ok,
               "client burst send");
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  uint32_t burstReceived = 0;
  for (int i = 0; i < 40 && burstReceived < kBurst; ++i) {
    host.update(1.5);
    uint32_t recvSid = 0;
    NetStreamReader payload;
    while (host.takeNextData(recvSid, payload)) {
      ++burstReceived;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  expectTrue(burstReceived == kBurst, "no datagram of a burst is dropped");

  // Timeout: freeze client, advance host past timeout
  host.setTimeoutSec(0.05);
  host.update(10.0);
  expectTrue(host.activeSessionCount() == 0, "host expires silent session");
}

void testUdpLoopbackRaw() {
  UdpSocket a;
  UdpSocket b;
  expectTrue(a.bind(0) == NetResult::Ok, "socket A bind");
  expectTrue(b.bind(0) == NetResult::Ok, "socket B bind");
  const UdpEndpoint dest = UdpEndpoint::loopback(a.boundPort());

  const char msg[] = "ping";
  expectTrue(b.sendTo(reinterpret_cast<const uint8_t *>(msg), sizeof(msg), dest) ==
                 NetResult::Ok,
             "sendTo loopback");

  bool received = false;
  std::array<uint8_t, 64> rx{};
  for (int i = 0; i < 40; ++i) {
    std::size_t len = 0;
    UdpEndpoint from{};
    const NetResult r = a.recvFrom(rx.data(), rx.size(), len, from);
    if (r == NetResult::Ok) {
      expectTrue(len == sizeof(msg), "recv length");
      expectTrue(std::memcmp(rx.data(), msg, sizeof(msg)) == 0, "recv payload");
      received = true;
      break;
    }
    expectTrue(r == NetResult::WouldBlock || r == NetResult::Ok, "WouldBlock idle ok");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  expectTrue(received, "UDP loopback received");
}

} // namespace

int main() {
  testStreamRoundTripAndBounds();
  testPacketHeaderCodec();
  testUdpLoopbackRaw();
  testSessionSeqAndTimeout();

  if (g_failures > 0) {
    std::fprintf(stderr, "%d net layer test(s) failed\n", g_failures);
    return 1;
  }
  std::printf("Net layer tests passed\n");
  return 0;
}
