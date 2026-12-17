#pragma once

/**
 * thengine::net — modular UDP session layer (Zero-Allocation hot path).
 *
 * Components:
 *   NetStreamWriter / NetStreamReader  — `<<` / `>>` fixed-buffer codec
 *   NetPacketHeader / NetPacketBuffer  — common header + MTU buffer
 *   UdpSocket / UdpEndpoint            — non-blocking IPv4 UDP transport
 *   NetSession / SessionManager        — handshake, heartbeat, timeout, seq/tick
 */

#include "thengine/net/NetEndian.h"
#include "thengine/net/NetPacket.h"
#include "thengine/net/NetSession.h"
#include "thengine/net/NetStream.h"
#include "thengine/net/NetTypes.h"
#include "thengine/net/SessionManager.h"
#include "thengine/net/UdpEndpoint.h"
#include "thengine/net/UdpSocket.h"
