#include "thengine/net/UdpSocket.h"

#include <cerrno>
#include <cstring>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <unistd.h>
#endif

namespace thengine::net {
namespace {

#if defined(_WIN32)
using SockLen = int;

[[nodiscard]] bool ensureWsa() noexcept {
  static bool ready = false;
  static bool ok = false;
  if (!ready) {
    WSADATA data{};
    ok = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    ready = true;
  }
  return ok;
}

[[nodiscard]] NetResult mapSendRecvError() noexcept {
  const int e = WSAGetLastError();
  if (e == WSAEWOULDBLOCK || e == WSAEINTR) {
    return NetResult::WouldBlock;
  }
  return NetResult::Failed;
}
#else
using SockLen = socklen_t;

[[nodiscard]] NetResult mapSendRecvError() noexcept {
  if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
    return NetResult::WouldBlock;
  }
  return NetResult::Failed;
}
#endif

void fillSockAddr(sockaddr_in &out, const UdpEndpoint &ep) noexcept {
  std::memset(&out, 0, sizeof(out));
  out.sin_family = AF_INET;
  out.sin_port = htons(ep.port);
  out.sin_addr.s_addr = htonl(ep.address);
}

void fromSockAddr(const sockaddr_in &in, UdpEndpoint &out) noexcept {
  out.address = ntohl(in.sin_addr.s_addr);
  out.port = ntohs(in.sin_port);
}

} // namespace

UdpSocket::~UdpSocket() { close(); }

UdpSocket::UdpSocket(UdpSocket &&other) noexcept
    : m_fd(other.m_fd), m_boundPort(other.m_boundPort), m_wsaOwned(other.m_wsaOwned) {
  other.m_fd = kInvalid;
  other.m_boundPort = 0;
  other.m_wsaOwned = false;
}

UdpSocket &UdpSocket::operator=(UdpSocket &&other) noexcept {
  if (this != &other) {
    close();
    m_fd = other.m_fd;
    m_boundPort = other.m_boundPort;
    m_wsaOwned = other.m_wsaOwned;
    other.m_fd = kInvalid;
    other.m_boundPort = 0;
    other.m_wsaOwned = false;
  }
  return *this;
}

NetResult UdpSocket::setNonBlocking() noexcept {
  if (m_fd == kInvalid) {
    return NetResult::Failed;
  }
#if defined(_WIN32)
  u_long mode = 1;
  if (ioctlsocket(static_cast<SOCKET>(m_fd), FIONBIO, &mode) != 0) {
    return NetResult::Failed;
  }
#else
  const int flags = fcntl(m_fd, F_GETFL, 0);
  if (flags < 0 || fcntl(m_fd, F_SETFL, flags | O_NONBLOCK) < 0) {
    return NetResult::Failed;
  }
#endif
  return NetResult::Ok;
}

NetResult UdpSocket::open() noexcept {
  close();
#if defined(_WIN32)
  if (!ensureWsa()) {
    return NetResult::Failed;
  }
  m_wsaOwned = true;
  const SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == INVALID_SOCKET) {
    return NetResult::Failed;
  }
  m_fd = static_cast<SocketHandle>(s);
#else
  m_fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (m_fd < 0) {
    m_fd = kInvalid;
    return NetResult::Failed;
  }
#endif

  // Allow quick rebind in tests / restarts.
  const int yes = 1;
#if defined(_WIN32)
  setsockopt(static_cast<SOCKET>(m_fd), SOL_SOCKET, SO_REUSEADDR,
             reinterpret_cast<const char *>(&yes), sizeof(yes));
#else
  setsockopt(m_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#endif

  if (setNonBlocking() != NetResult::Ok) {
    close();
    return NetResult::Failed;
  }
  return NetResult::Ok;
}

NetResult UdpSocket::bind(const UdpEndpoint &local) noexcept {
  if (m_fd == kInvalid) {
    const NetResult opened = open();
    if (opened != NetResult::Ok) {
      return opened;
    }
  }

  sockaddr_in addr{};
  fillSockAddr(addr, local);
#if defined(_WIN32)
  if (::bind(static_cast<SOCKET>(m_fd), reinterpret_cast<sockaddr *>(&addr),
             sizeof(addr)) != 0) {
    return NetResult::Failed;
  }
#else
  if (::bind(m_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
    return NetResult::Failed;
  }
#endif

  // Discover ephemeral port if bound to 0.
  sockaddr_in bound{};
  SockLen len = sizeof(bound);
#if defined(_WIN32)
  if (getsockname(static_cast<SOCKET>(m_fd), reinterpret_cast<sockaddr *>(&bound),
                  &len) == 0) {
    m_boundPort = ntohs(bound.sin_port);
  } else {
    m_boundPort = local.port;
  }
#else
  if (getsockname(m_fd, reinterpret_cast<sockaddr *>(&bound), &len) == 0) {
    m_boundPort = ntohs(bound.sin_port);
  } else {
    m_boundPort = local.port;
  }
#endif
  return NetResult::Ok;
}

NetResult UdpSocket::sendTo(const uint8_t *data, std::size_t len,
                            const UdpEndpoint &to) noexcept {
  if (m_fd == kInvalid || data == nullptr || len == 0 || len > kMaxPacketSize) {
    return NetResult::Failed;
  }
  sockaddr_in addr{};
  fillSockAddr(addr, to);
#if defined(_WIN32)
  const int n =
      ::sendto(static_cast<SOCKET>(m_fd), reinterpret_cast<const char *>(data),
               static_cast<int>(len), 0, reinterpret_cast<sockaddr *>(&addr),
               sizeof(addr));
  if (n < 0) {
    return mapSendRecvError();
  }
#else
  const ssize_t n =
      ::sendto(m_fd, data, len, 0, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
  if (n < 0) {
    return mapSendRecvError();
  }
#endif
  return NetResult::Ok;
}

NetResult UdpSocket::recvFrom(uint8_t *data, std::size_t cap, std::size_t &outLen,
                              UdpEndpoint &from) noexcept {
  outLen = 0;
  if (m_fd == kInvalid || data == nullptr || cap == 0) {
    return NetResult::Failed;
  }
  sockaddr_in addr{};
  SockLen addrLen = sizeof(addr);
#if defined(_WIN32)
  const int n =
      ::recvfrom(static_cast<SOCKET>(m_fd), reinterpret_cast<char *>(data),
                 static_cast<int>(cap), 0, reinterpret_cast<sockaddr *>(&addr),
                 &addrLen);
  if (n < 0) {
    return mapSendRecvError();
  }
#else
  const ssize_t n = ::recvfrom(m_fd, data, cap, 0, reinterpret_cast<sockaddr *>(&addr),
                               &addrLen);
  if (n < 0) {
    return mapSendRecvError();
  }
#endif
  outLen = static_cast<std::size_t>(n);
  fromSockAddr(addr, from);
  return NetResult::Ok;
}

void UdpSocket::close() noexcept {
  if (m_fd != kInvalid) {
#if defined(_WIN32)
    closesocket(static_cast<SOCKET>(m_fd));
#else
    ::close(m_fd);
#endif
    m_fd = kInvalid;
  }
  m_boundPort = 0;
  // Intentionally do not WSACleanup — process-lifetime WSA is fine for tests/engine.
  m_wsaOwned = false;
}

} // namespace thengine::net
