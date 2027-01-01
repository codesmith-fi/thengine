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

## Synthesized music

`thengine::audio::renderMusicLoop` ([MusicSequencer.h](../../engine/include/thengine/audio/MusicSequencer.h))
renders a typed score to one cycle of interleaved stereo S16 PCM at 48 kHz.
A score sets a tempo in beats per minute and a loop duration in beats.
Tracks select an instrument, gain and pan. Each note specifies its onset and
gate length in beats, MIDI pitch (69 is A4 at 440 Hz), and velocity from 0 to 1.
Each instrument mixes up to eight partials under one amplitude DADSR. Each
partial has a gain from 0 to 1 and a waveform selected from `Sine`,
`Triangle`, `Saw`, `Pulse` and `Noise`. Pitched partials use a frequency
ratio from 0.1 to 16 relative to the note. Pulse width is a duty cycle from
0.01 to 0.99, with 0.5 giving a square wave. Noise is unpitched and
deterministic. A partial specified as `{ratio, gain}` defaults to sine.
Notes mix at sample positions, and tails wrap across the cycle boundary.

Set `MusicLoopEffects::noiseSeed` to a 32-bit unsigned seed to derive
deterministic noise streams from track, note and oscillator or partial indices. The seed also
controls sample-and-hold noise vibrato. Use the same value in
`RealtimeMusicOptions::seed` to audition the same noise streams in real time.
Omitting the offline seed preserves the original offline rendering. Noise
sources ignore frequency ratio. Instrument editors can hide that control when
`Noise` is selected, and present `lowPassHz` and `filterEnvelope` for shaping
the brightness of percussion and other noise patches.

An instrument can use a low-pass or high-pass filter, or both stages in
series for a band-pass response. The high-pass cutoff sets the lower edge
of the band and the low-pass cutoff sets the upper edge. Set a base cutoff
for either stage and optionally its peak cutoff. The normalized envelope level interpolates from
the base at level 0 to the peak at level 1. The peak may be below the base
for a downward sweep. The optional `filterEnvelope` has its own envelope and
uses the same note-on and note-off times as the amplitude envelope. If it
is absent, the amplitude envelope also controls the filter. With neither
peak cutoff set, the filter is static. Attack and release range from
0.001 to 10 seconds, delay and decay from 0 to 10 seconds, and sustain
from 0 to 1. Set the trailing `synth::Adsr::delay` field to hold the
envelope at zero before its attack. The gate remains relative to note-on.
A gate that closes before or at the end of the delay stays silent. The
oscillator phases, pitch modulations and gate clock run during the delay.

```cpp
#include "thengine/audio/MusicSequencer.h"

using namespace thengine::audio;

MusicInstrument patch{
    .envelope = {.attack = .02f, .decay = .3f, .sustain = .55f, .release = .18f},
    .partials = {{1, .6f, MusicWaveform::Pulse, .3f}, {1, .08f, MusicWaveform::Noise}},
    .filter = {.highPassHz = 160, .lowPassHz = 900,
               .lowPassPeakHz = 4200, .highPassPeakHz = 320},
    .filterEnvelope = synth::Adsr{.attack = .12f, .decay = .25f,
                                  .sustain = .1f, .release = .15f}
};
```

Render at content load. The caller owns the returned buffer until it moves
the buffer into `AudioManager::playMusicLoop`. Invalid or oversized scores
throw `std::invalid_argument`. The rendering limit is five minutes.
`playMusicLoop` returns false for invalid PCM or an unavailable device.

Music uses the same audio device as procedural sound effects. Its stream
pulls successive samples on the audio thread, including across loop boundaries.
There is no per-frame music refill. Continue calling `AudioManager::update`
for device recovery. `setMusicVolume` and `getMusicVolume` use a 0–100
range on a dedicated bus. Use `stopMusic` to release the loop.

### Dual-oscillator patches

Set `MusicInstrument::oscillators` to select A/B synthesis in place of its
partial list. A and B each use a `MusicPartial` for waveform, ratio, gain
and pulse width, plus `detuneCents` from −100 to +100 for pitched waveforms.
B is disabled by default. A uses the instrument's amplitude envelope. When
enabled, B shares that envelope unless `bEnvelope` supplies its own. Both use
the note's gate. The combined signal passes through the instrument's voice
filter, whose cutoff uses the filter envelope or A's envelope as before.

Note velocity scales the whole note. `bVelocityAmount` also adjusts B's
level relative to A, using `lerp(1, velocity, bVelocityAmount)`. A value
of 0 keeps the blend fixed. At 1, a note with velocity 0.5 has half as much
B relative to A as a note at full velocity.

Either oscillator can add independent vibrato with `MusicVibrato`. Choose
the same five waveforms as for the oscillator, a rate from 0.01 to 30 Hz
and a peak frequency deviation from 0 to 200 cents. Pulse vibrato also
accepts a duty cycle. Noise vibrato holds a deterministic random pitch offset
for one cycle at a time. Modulation restarts at each note onset and continues
through release. Omit the setting or use zero depth to bypass it. Unpitched
noise oscillators ignore both vibrato and fine tuning.

```cpp
#include "thengine/audio/MusicSequencer.h"

using namespace thengine::audio;

MusicInstrument makeDualPatch() {
    MusicInstrument patch;
    patch.oscillators = MusicOscillators{
        .a = {.partial = {1, .55f, MusicWaveform::Triangle}},
        .b = {.partial = {1, .25f, MusicWaveform::Pulse, .3f}, .detuneCents = 7,
              .vibrato = MusicVibrato{.waveform = MusicWaveform::Triangle,
                                      .rateHz = 5, .depthCents = 12}},
        .bEnabled = true,
        .bEnvelope = synth::Adsr{.attack = .01f, .decay = .15f,
                                 .sustain = .12f, .release = .12f},
        .bVelocityAmount = .7f
    };
    return patch;
}
```

### Portamento

Set `patch.portamento = {.enabled = true, .seconds = .12f};` on either
instrument type. A note glides in cents from the target pitch of the most
recent earlier note on the same track whose gate overlaps or touches the new
onset. The glide reaches the new pitch in the specified time (0.001–2 seconds).
It also works across the loop boundary. Notes with the same onset do not
glide from one another. Each note still starts its own envelopes, and
overlapping voices remain polyphonic. Vibrato adds to the pitch glide on
pitched oscillators.

### Pitch step sequencer

Set `MusicInstrument::pitchSequencer` to apply a SID-style arpeggio or a
pitch attack. Each voice advances at an audio-clock rate from 0.125 to 1000 Hz
(default 50 Hz). Supply 1–32 signed offsets from −48 to +48 semitones.
For example, `[0, 4, 7]` cycles through a major chord, and `[24, 12, 0]`
with looping disabled gives a one-shot descending pitch attack. Each step
multiplies the pitched partials or both pitched oscillators by
`2^(offset / 12)`. The oscillator phases and the note's amplitude and
filter envelopes keep running through each change. Vibrato, tuning and
portamento still apply. Unpitched noise ignores pitch steps.

The effect is disabled by default. With `loop` disabled, the last offset
holds until the voice ends. Set `pingPong: true` together with `loop: true`
to alternate directions without playing either endpoint twice. Three
steps play as 0, 1, 2, 1, 0, 1, and a single-step patch stays on that step. With `keySync` enabled, each note starts at
step zero. With it disabled, each voice starts from the shared sample
clock, including the fraction of the current step already elapsed.
A non-looping free-running sequence therefore holds the final step for
notes started after the sequence ends. Offline rendering uses the note's
position within the render cycle as the absolute sample at note-on. A
voice that crosses the seam keeps stepping through its tail. Playback
repeats the rendered cycle, including its clock phase.

```json
{
  "pitchSequencer": {
    "enabled": true,
    "rateHz": 50,
    "steps": [0, 3, 7],
    "loop": true,
    "pingPong": true,
    "keySync": true
  }
}
```

`parseMusicPitchSequencer` and `serializeMusicPitchSequencer` accept and
return the inner object. A DAW or game can store it within its own
instrument document. They use `std::invalid_argument` for invalid fields
or values. Run these helpers outside the audio callback.

For sample-by-sample preview, construct a `MusicPitchStepper` at setup using
the preview sample rate (8–192 kHz). Each voice owns a cursor by value, and
can copy a prepared cursor instead of rebuilding its multiplier table.
Call `noteOn(absoluteSample)` when the voice starts, then call
`nextMultiplier()` **once per sample per voice** and apply that multiplier
to all its pitched oscillators. Advance the oscillator phases with the
resulting frequency. The clock uses bounded integer state. Voice reset
and stepping allocate nothing. The offline music renderer uses the same
cursor.

### Meter and loop length

Tempo is measured in quarter notes per minute. `MusicSequence::timeSignature`
defaults to 4/4. The numerator may be 1–32 and the denominator may be 2, 4,
8 or 16. `musicBeatsPerBar` reports quarter-note beats per bar, and
`musicStepsPerBar` reports sixteenth-note steps for an editor grid.
For example, 7/8 has 3.5 beats and 14 steps per bar. Multiply the beat count
by `60 / bpm` for the duration in seconds. Set `loopBars` to a positive
value to derive the loop length from whole bars. With its default of zero,
playback uses the authored `loopBeats` value. Note positions and lengths
always use quarter-note beats.

### Real-time playback

Use [RealtimeMusic.h](../../engine/include/thengine/audio/RealtimeMusic.h)
to render blocks of 48 kHz stereo float frames. The transport owns its
score, validates it and prepares its events, filters, pitch cursors and
optional master reverb during construction. Call `render` from one audio
consumer and enqueue controls from one producer. Rendering and mix
commands use fixed storage and lock-free atomics. Repeating events use the
same seeded per-track and per-note noise streams. When generating score
or arpeggio data in game code, `deriveMusicSeed(gameSeed, trackId, stepId)`
provides repeatable per-step seeds that are independent of generation order.
Voices, filter tails,
reverb and the free-running pitch clock continue across loop boundaries.
Portamento uses the same overlap and envelope retrigger rules as offline
rendering.

For device playback, `AudioManager::playRealtimeMusic` takes the score by
value and runs the transport in SDL's audio callback. The device path
converts the 48 kHz output to the device rate using linear interpolation
and mixes it into the front pair or mono channel. It shares the existing
music bus volume and replaces the current music loop. Invalid scores
throw before replacement. The method returns false if the device or its
postmix callback is unavailable. Use `stopMusic` for either mode. Device
playback was verified with SDL's native dummy driver.

```cpp
// Track 0 is exploration, track 1 is combat. Start track 1 at gain 0.
audio.playRealtimeMusic(score, {.trackCapacity = 4, .seed = levelSeed});
// Fade exploration out and combat in over 250 ms.
audio.crossfadeRealtimeMusic(0, 1, 0.8f, 12000);
```

One score can address 16 instrument slots and 4 mixer tracks by default.
Set `trackCapacity` up to 32 at setup. `setRealtimeMusicTrackMix` changes
track gain, pan or mute, with a timed ramp from the current stereo gains.
`crossfadeRealtimeMusic` queues both track changes together and keeps
each track's pan. Both controls return false for invalid values or when the
64-command queue is full. Commands take effect at the next render block.

Playback allows up to 16 concurrent notes and 32 sources, including
additive partials. Set lower limits for constrained devices. A new
note that exceeds either budget replaces the oldest released voice first,
then the oldest held voice. A score can schedule up to 32 note starts on
one sample. `realtimeMusicStats` reports stolen voices, queue saturation
and callback deadline overruns. The deadline counter measures music work
against the device buffer's duration. Hardware underrun telemetry depends
on the device backend.

## Synthesis effects

[SynthEffects.h](../../engine/include/thengine/audio/SynthEffects.h) provides
SDL-free processors. Construct them during setup at a sample rate from 8 to
192 kHz. Each `process` call accepts one sample or stereo frame and allocates
nothing. `reset` clears the effect history while retaining its buffers.

- `VoiceFilter` applies 6 dB/octave high-pass and low-pass stages to one
  voice. A base cutoff of zero bypasses that stage. With `highPassPeakHz`
  or `lowPassPeakHz` set, pass a normalized envelope level to `process` to
  control the cutoff. Cutoffs range from 20 Hz to the lesser of 20 kHz and
  49% of the sample rate.
- `Delay` adds stereo echoes with a delay of 0.005–2 seconds, a feedback gain
  of 0–0.8, and a wet gain of 0–1.
- `Reverb` adds a stereo tail with a 0.5–2 room size scale, an approximate
  decay time of 0.2–8 seconds, a damping cutoff in hertz, and a wet gain of 0–1.
- `applyLoopDelay` and `applyLoopReverb` process a complete stereo loop in
  place. They prime the processor from the repeating dry input so tails carry
  across the boundary. Run these helpers during loading or offline rendering.

The optional `MusicLoopEffects` argument to `renderMusicLoop` overrides
filter settings by instrument index and adds delays by track index, then runs
the master reverb. Unlisted instruments use their own filter settings.
Games and authoring tools can populate the settings from their own data
formats. Invalid values throw `std::invalid_argument`. Device-independent tests cover the filter response,
echo spacing, reverb decay, and repeat-boundary behavior.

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
