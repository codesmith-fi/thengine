# Audio and networking

[API index](README.md) · [Assets](../AssetPacking.md)

## Sample-based audio

`thengine::AudioSystem` and `Sound` provide buffered sound effects and music
plus Ogg Vorbis / WAV music streaming via the VFS.

```cpp
thengine::AudioSystem audio;
if (audio.initialize()) {
    audio.setMusicVolume(0.5f);
    audio.playMusicStream("assets/audio/theme.ogg", true, 0.6f);
    // In onUpdate: audio.update(dt);
    // During shutdown: audio.shutdown();
}
```

Load short effects via `ContentManager::load<Sound>` or `Sound::load`;
check validity before passing to `playSound` or `playMusic`.
`playMusicStream` returns success, `seekMusic` uses seconds;
`getMusicPositionSeconds`, `getMusicDurationSeconds`, `isMusicStreaming`,
`isMusicPlaying`, `stopMusic` and volume controls expose playback state.
`setTimeDilation` controls the documented 0.25–1.0 range.
For uncompressed streaming PAK entries, seeking does not require decoding
the entire track.

## Procedural audio

`thengine::audio::AudioManager` supplies synthesized effects (including
explosions, impacts, engines, alerts and other gameplay cues) and loop channels.
See [AudioManager.h](../../engine/include/thengine/audio/AudioManager.h) for
specific methods, gain, pan, pitch and loop controls.
`playBuffer` and the custom loop API accept game-generated samples; see the
header for format and gain/pitch details. Four custom loop slots support
queueLoopSegment, getLoopQueuedBytes, setLoopGain, stopLoop and stopAllLoops;
only advance the producer after a successful queue.
It can coexist with AudioSystem; the two open separate audio devices.
Call initialize/shutdown and check success.

`thengine::audio::synth` ([Synth.h](../../engine/include/thengine/audio/Synth.h))
contains SDL-free oscillator, noise, filter and envelope primitives for
original procedural sounds. Keep real-time audio processing bounded and
avoid locks, allocations and blocking work in audio callbacks.
On the web, audio may require a genuine user gesture to start.

## Native UDP (namespace thengine::net)

Include `thengine/net/Net.h` or individual headers. This is a lightweight
nonblocking IPv4 UDP toolkit (POSIX / Winsock2), not a ready-made replicated
game world. Raw native UDP is not a browser transport; use a separately
designed browser-compatible transport if needed.

| API | Responsibility |
| --- | --- |
| UdpEndpoint, UdpSocket | Endpoints, open/bind/sendTo/recvFrom/close using caller buffers; WouldBlock is normal. |
| NetEndian, NetStreamWriter / NetStreamReader | Explicit network byte order; bounded binary serialization with failure state. |
| NetPacketHeader / NetPacketBuffer | Fixed packet buffer, 20-byte big-endian wire header, version, kind, session, sequence and tick. |
| beginPacket, finishPacket, readPacketHeader | Write/commit and validate packet headers; reader positioned at payload after a valid header. |
| sequenceIsNewer | Wrap-aware sequence comparison. |
| NetTypes, NetSession, SessionManager | Result/status enums, session state, host/connect, disconnect/close, update, heartbeats, data send/receive. |

```cpp
thengine::net::NetPacketBuffer packet;
thengine::net::NetPacketHeader header;
auto writer = thengine::net::beginPacket(packet, header);
writer << std::uint32_t{42};
if (thengine::net::finishPacket(packet, writer)) {
    // packet.data() / packet.size are ready for a send operation.
}
```

Do not serialize raw struct memory (padding, byte order and size can differ).
Validate payload sizes and values, use explicit game message formats, and
treat incoming datagrams as untrusted. UDP does not guarantee delivery or
ordering. Game code owns authority, replication, reconciliation, reliability
policy and authentication as required; the engine's session layer alone
does not provide them. Update the session manager with a monotonic time
in seconds and inspect result codes.
