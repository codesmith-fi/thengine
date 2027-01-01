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

`MusicSequence` in [MusicSequencer.h](../../engine/include/thengine/audio/MusicSequencer.h)
describes a looping score. Tracks select a shared instrument by zero-based index
and set their own gain (0 to 1) and pan (−1 to +1). Each note specifies its
onset and gate length in quarter-note beats, MIDI pitch (69 is A4 at 440 Hz)
and velocity from 0 to 1. See [meter and loop length](#meter-and-loop-length)
for bar-based scores.

| Use | API | Output |
| --- | --- | --- |
| Render at load time or export a loop | [`renderMusicLoop`](#offline-rendering) | One cycle of interleaved stereo S16 PCM at 48 kHz |
| Render a song that plays once | [`renderMusicOnce`](#songs-that-play-once) | The score and its tail as interleaved stereo S16 PCM at 48 kHz |
| Preview a score in an editor callback | [`RealtimeMusic::render`](#real-time-playback) | Successive stereo float blocks at 48 kHz |
| Play a score and mix tracks during gameplay | [`AudioManager::playRealtimeMusic`](#real-time-playback) | Sample-clock playback on the audio device with ramped track controls |

Games and editors own their score formats and convert them to the typed C++
API. The engine provides JSON helpers for the [pitch-step settings](#pitch-step-sequencer).

### Music instruments

Each instrument mixes up to eight partials under one amplitude DADSR. Each
partial has a gain from 0 to 1 and a waveform selected from `Sine`,
`Triangle`, `Saw`, `Pulse` and `Noise`. Pitched partials use a frequency
ratio from 0.1 to 16 relative to the note. Pulse width is a duty cycle from
0.01 to 0.99, with 0.5 giving a square wave. Noise is unpitched and
deterministic. A partial specified as `{ratio, gain}` defaults to sine.

Set `MusicLoopEffects::noiseSeed` to a 32-bit unsigned seed to derive
deterministic noise streams from track, note and oscillator or partial indices.
The seed also controls sample-and-hold noise vibrato. Use the same value in
`RealtimeMusicOptions::seed` to audition the same noise streams in real time.
Omitting the offline seed preserves the original offline rendering. Noise
sources ignore frequency ratio. Instrument editors can hide that control when
`Noise` is selected, and present `lowPassHz` and `filterEnvelope` for shaping
the brightness of percussion and other noise patches.

#### Amplitude and filter envelopes

Set `synth::Adsr::delay` to hold the envelope at zero before its attack.
The delay defaults to zero. Attack and release range from 0.001 to 10 seconds,
delay and decay from 0 to 10 seconds, and sustain from 0 to 1. The gate is
measured from note-on. If it closes during the delay, the envelope stays at
zero. If it closes during attack or decay, release starts from the level at
gate close. Oscillator phases, pitch modulations and the gate clock run
during the delay.

Voice filters run high-pass, band-pass and low-pass stages in series.
Set `bandPassHz` for the centre frequency and `bandPassPeakHz` for an
optional second centre at full envelope level. The optional `filterEnvelope` controls
the cutoff sweep with the same note-on and gate as the amplitude envelope.
If absent, the amplitude envelope controls the sweep. The envelope level
interpolates from the base cutoff at zero to the corresponding peak cutoff at
one. During a filter delay, the cutoff stays at its base. A peak cutoff below
the base sweeps downward. A stage with a base cutoff and no peak stays fixed.

```cpp
#include "thengine/audio/MusicSequencer.h"

using namespace thengine::audio;

MusicInstrument makeBrush() {
    return {
        .envelope = {.attack = .009f, .decay = .09f, .sustain = .05f,
                     .release = .08f, .delay = .004f},
        .partials = {{1.0f, .65f, MusicWaveform::Noise}},
        .filter = {.highPassHz = 150, .lowPassHz = 950, .lowPassPeakHz = 3800},
        .filterEnvelope = synth::Adsr{.attack = .017f, .decay = .09f,
                                      .sustain = .12f, .release = .10f, .delay = .014f}
    };
}
```

#### Dual-oscillator patches

Set `MusicInstrument::oscillators` to select A/B synthesis in place of its
partial list. A and B each use a `MusicPartial` for waveform, ratio, gain
and pulse width, plus `detuneCents` from −100 to +100 for pitched waveforms.
B is disabled by default. A uses the instrument's amplitude envelope. When
enabled, B shares that envelope unless `bEnvelope` supplies its own. Both use
the note's gate. By default their sum passes through the instrument's
voice filter. Different `MusicOscillator::filterRouting` values give A and B
independent filter state with the same base settings. A and B can use different envelope delays to stagger their audible
onsets while sharing the same note-on and gate.

Note velocity scales the whole note. `bVelocityAmount` also adjusts B's
level relative to A, using `lerp(1, velocity, bVelocityAmount)`. A value
of 0 keeps the blend fixed. At 1, a note with velocity 0.5 has half as much
B relative to A as a note at full velocity.

Set `MusicOscillators::hardSync` to restart B every time A wraps. Sync
requires two pitched sources. Set `ringMod` to multiply B by A's raw
waveform. Set A's gain to zero to hear only the affected B signal.
These are generic digital oscillators. Sync and ring modulation can
introduce aliasing at high pitches. Pulse oscillators have a note-synced
sine PWM LFO. `pwmHz` ranges from 0.01 to 30 Hz, `pwmDepth` from 0 to
0.49 in duty-cycle units. Width is limited to 0.01–0.99.

```cpp
thengine::audio::MusicOscillators pair;
pair.bEnabled = pair.hardSync = true;
pair.b.partial.waveform = thengine::audio::MusicWaveform::Pulse;
pair.b.partial.ratio = 1.5f;
pair.b.pwmDepth = .15f;
pair.b.filterRouting.velocityResonance = false;
```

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

#### Portamento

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
steps play as 0, 1, 2, 1, 0, 1, and a single-step patch stays on that step.
With `keySync` enabled, each note starts at step zero. With it disabled, each voice starts from the shared sample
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

### Offline rendering

`renderMusicLoop` renders a complete cycle from a typed score. It mixes
overlapping notes at sample positions and wraps note releases and effect tails
at the loop boundary. Set `MusicLoopEffects` to override filters by instrument
index, add track delays, set a master reverb or choose the offline noise seed.
Optional `MusicLoopEffects::automation` entries are indexed by track. Each gain
or pan curve has ordered quarter-note points and can hold or interpolate linearly
to the next point. The track's base setting applies before the first point and
the last point holds to the end of the cycle. Automation is applied to the dry
track before delay and master reverb.

`MusicTrackAutomation::parameters` adds up to one lane per `MusicParameter`.
Values are relative to the track's instrument, so the same lane works after
the patch changes. A lane is neutral before its first point.

| Parameter | Range | Neutral | Effect |
| --- | --- | --- | --- |
| `Pitch` | -24 to 24 | 0 | Semitones added to pitched sources |
| `FilterCutoff` | -6 to 6 | 0 | Octaves added to each enabled filter stage |
| `FilterResonance` | -1 to 1 | 0 | Added to low-pass and band-pass resonance |
| `PulseWidth` | -0.49 to 0.49 | 0 | Added to the duty cycle of pulse sources |
| `VibratoDepth` | 0 to 1 | 1 | Scales the oscillators' vibrato |
| `OscillatorBLevel` | 0 to 1 | 1 | Scales oscillator B |

`musicParameterRange` returns these limits. Lanes are evaluated at every
48 kHz sample and affect held notes and releases on that track only, including
when tracks share an instrument. Results are clamped to the synthesizer's
limits. An oscillator whose `filterRouting.resonance` is off ignores resonance
lanes. A duplicate lane, an unknown parameter or an out-of-range value throws
`std::invalid_argument`. A held step changes the sound in one sample, so use
`linearToNext` for smooth level changes.

```cpp
MusicTrackAutomation sweep;
sweep.parameters = {{MusicParameter::FilterCutoff, {{0, -2, true}, {8, 1}}}};
effects.automation = {sweep};
```

```cpp
#include "thengine/audio/AudioManager.h"

using namespace thengine::audio;

bool playPreparedLoop(AudioManager& audio, const MusicSequence& score, std::uint32_t seed) {
    // Call at load time with an initialized AudioManager.
    MusicLoopEffects effects;
    effects.noiseSeed = seed;
    return audio.playMusicLoop(renderMusicLoop(score, effects));
}
```

The returned buffer owns its samples. `AudioManager::playMusicLoop` takes
ownership on playback and returns false for invalid PCM or an unavailable
device. Score validation throws `std::invalid_argument` for invalid input or
scores that exceed the rendering budget. Tempo ranges from 20 to 300 BPM, loop
length from 0.05 seconds to five minutes, and note count up to 4096. Up to 32
instruments and 32 tracks are available for offline rendering.

Use `AudioManager::playMusicBuffer` with looping disabled to play a rendered
buffer once. `getMusicBufferFrame` provides the frame queued to the device
for buffered playback and may lead audible output.

Both `AudioManager` playback modes use the dedicated music volume from 0 to
100. Call `update` for device recovery. The device clock drives playback
between updates. Call `stopMusic` to release the music.

#### Ducking and tempo-synced delays

`MusicDucking` gives sidechain-style pumping: each note of the `source` track,
usually the kick, turns `track` down by `depth` times the note's velocity and
lets it recover over `releaseSeconds`. Notes trigger it, not the audio level, so
a muted source still pumps. A track takes at most one entry. Ducking applies to
the dry track before its delay and the master reverb. There is no master limiter.

`delayBeats` gives a track delay's length in beats, by track index. A value above
zero replaces `DelaySettings::seconds` and follows the tempo, including tempo
changes through `setScore`. The result is limited to 0.005 to 2 seconds.

```cpp
MusicLoopEffects effects;
effects.ducking = {{.track = 1, .source = 0, .depth = .7f, .releaseSeconds = .18f}};
effects.delays = {{}, {}, {.feedback = .35f, .wet = .3f}};
effects.delayBeats = {0, 0, .75}; // A dotted eighth on track 2.
```

`RealtimeMusicOptions` has the same `ducking` and `delayBeats` fields.
`RealtimeScoreSettings::ducking` replaces every entry with each new score, so
give it again with `setScore`. Its `delayBeats` is read for added tracks only.
With `adjustableEffects`, `setRealtimeMusicTrackSyncedDelay` changes a synced
delay during playback.

#### Louder noise for drums

A noise partial or oscillator takes a `gain` up to 4 (about +12 dB), where other
waveforms stop at 1. Use it for hats and snares that a high-pass filter and a
short envelope leave quiet. Levels of existing scores are unchanged.

#### Intro before the loop

Set `MusicSequence::loopStartBeat` to keep an intro in the same score. Real-time
playback starts at beat 0 and later loops back to that beat, and releases and
echoes continue across the jump. Restarting an ended score with looping on also
starts there. `renderMusicLoop` throws for a nonzero value, and
`renderMusicOnce` plays the score straight through.

#### Songs that play once

`renderMusicOnce(sequence, effects)` takes the same score as `renderMusicLoop`.
Releases, echoes and reverb continue after the score's length in place of
wrapping into its beginning. `musicTailSeconds` returns the length of that tail,
which counts toward the five-minute limit. Play the result with `loop` set to
false in `AudioManager::playMusicBuffer`.

In real time, set `loop` to false and `ringOut` to true in `RealtimeMusicOptions`.
Without `ringOut` the output is silent after the score's length.
`setRealtimeMusicLoop` changes the choice during playback, and looping a score
that has ended starts it again. `realtimeMusicEnded` returns true from the
score's length onward, while the tail may still sound.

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
Voices, filter tails, reverb and the free-running pitch clock continue across
loop boundaries. Portamento uses the same overlap and envelope retrigger rules
as offline rendering.

For device playback, `AudioManager::playRealtimeMusic` takes the score by
value and runs the transport in SDL's audio callback. The device path
converts the 48 kHz output to the device rate using linear interpolation
and mixes it into the front pair or mono channel. It shares the existing
music bus volume and replaces the current music loop. Invalid scores
throw before replacement. The method returns false if the device or its
postmix callback is unavailable. Use `stopMusic` for either mode. Device
playback was verified with SDL's native dummy driver.

```cpp
#include "thengine/audio/AudioManager.h"

#include <utility>

using namespace thengine::audio;

bool startExploration(AudioManager& audio, MusicSequence score, std::uint32_t seed) {
    // With an initialized AudioManager, start an exploration and combat score.
    score.tracks.at(1).gain = 0.0f; // Combat track, initially silent.
    return audio.playRealtimeMusic(std::move(score), {.seed = seed});
}

bool fadeToCombat(AudioManager& audio) {
    // Queue a 250 ms fade after the exploration score has started.
    return audio.crossfadeRealtimeMusic(0, 1, .8f, 12000);
}
```

One score can address 16 instrument slots and 4 mixer tracks by default.
Set `trackCapacity` up to 32 at setup. `setRealtimeMusicTrackMix` changes
track gain, pan or mute, with a timed ramp from the current stereo gains.
`crossfadeRealtimeMusic` queues both track changes together and keeps
each track's pan. Both controls return false for invalid values or when the
64-command queue is full. Ramps use frames at 48 kHz. Set a ramp length of
zero for an immediate mix change at the next render block. The direct
`RealtimeMusic` transport exposes the same controls through `setTrackMix`
and `crossfade`.

For a mixer that works alongside automation, use `setRealtimeMusicTrackBaseMix`.
It changes the track's own gain and pan, which apply wherever no gain or pan
lane does, and its mute silences the track regardless of lanes. Set
`useTrackSetting` on a `MusicMixPoint` to return a lane to the current track
setting. `RealtimeMusicOptions::muted` mutes tracks from the first sample.

Set `adjustableEffects` to change effects during playback with
`setRealtimeMusicTrackDelay` and `setRealtimeMusicReverb`. Echoes and tails
continue through a change. Gains ramp, and a new delay time or room size fades
in, over 10 ms. The option reserves a two-second stereo buffer (768 KB) for every
track and processes every effect even at zero wet gain. Both calls return false
without it, and share the 64-command queue.

The defaults are 16 concurrent notes and 32 sources. Set `voiceLimit` up to
64, `oscillatorLimit` up to 128 and `instrumentCapacity` up to 32 at setup.
The source budget counts all oscillators, including
additive partials. Set lower limits for constrained devices. A new
note that exceeds either budget replaces the oldest released voice first,
then the oldest held voice. A score can schedule up to 32 note starts on
one sample. `realtimeMusicStats` reports stolen voices, queue saturation
and callback deadline overruns. The deadline counter measures music work
against the device buffer's duration. Hardware underrun telemetry depends
on the device backend.

#### Live score changes

`player.setScore(sequence, settings)` and `audio.setRealtimeMusicScore` replace
the notes, automation, tempo, length and each track's instrument during
playback. The position stays on the same beat at a new tempo, and wraps when the
score becomes shorter than it. A sounding note continues while its track,
instrument, beat and pitch stay the same, and its end follows an edited
duration. Otherwise it is released. A new note under the playhead starts at once
for the rest of its length. Replaced curves move to their new values over 10 ms.

Tracks and instruments keep their index for the life of the player. Supply at
least as many as before, and leave the notes of a removed track empty. Extra
tracks and instruments are added up to `trackCapacity` and `instrumentCapacity`.
An added track takes its gain and pan from the score, and its delay and mute from
`RealtimeScoreSettings`. Existing tracks keep their mix and delay, and existing
instruments keep their patch. Setters for an added track return false until the
renderer has taken the new score.

Invalid scores throw `std::invalid_argument` and playback continues unchanged.
False means that the queue is full, so retry the latest score later. Scores and
instrument changes share one eight-entry queue and apply in order, at most one
per render block. Preparation and reclamation happen on the producer. A score
without notes is valid here, and `allowEmpty` also permits it at the start.
`getRealtimeMusicBeat` reports the position in beats across tempo changes.

#### Live instrument changes

On the producer thread call `player.setInstrument(index, patch)` or
`audio.setRealtimeMusicInstrument(index, patch)` with the original instrument
index. Both take ownership by value. Invalid synthesis settings throw
`std::invalid_argument`. A missing player, invalid index, oversized patch or
full eight-entry queue returns false. Retry the latest edit later. Preparation
and reclamation happen on the producer. The renderer takes at most one patch
per block, crossfading held notes over 192 frames before accepting another.
Temporary fade voices can double synthesis work. All tracks sharing the patch
change together. This API has no sample timestamp.

`RealtimeMusic::frame()` and `AudioManager::getRealtimeMusicFrame()` report
rendered frames at 48 kHz, wrapping each cycle or holding at the end with
`loop=false`. A missing player reports zero. Options accept per-track
`delays` and `automation`, including parameter lanes. A manual mix command
overrides that track's gain and pan curves. Parameter lanes continue. Set `deriveNoiseSeed=false` for legacy offline noise.
`MusicPitchStepper::resume(clock, age)` uses sample counts for global and
note-relative steps. `synth::VoiceFilter::resumeFrom(previous)` copies active
stage history and LFO phase for compatible rates without retaining references.
`AudioManager::initializeWithBufferFrames(512)` requests a shorter buffer.
Valid requests are 256, 512, 1024 and 2048 frames. Invalid requests or device
failure return false. Already-open devices retain their settings. Actual
buffer sizes depend on the backend, including after device recovery.

#### Held notes

`LiveInstrument` plays notes with no predetermined length. `noteOn` copies the
instrument and returns an ID, and `noteOff(id)` starts the release from the
current envelope level. Up to 16 notes sound at once. A held note renders like
a sequencer note on a centred track with gain 0.8. With portamento enabled, a
note glides from the most recently held one. `setInstrument(id, instrument)`
changes a sounding note with the same 4 ms crossfade as score instruments. It
returns false while the note's previous change is pending, so retry the latest edit.

`AudioManager::startLiveNote`, `setLiveNoteInstrument` and `stopLiveNote` play the same notes on the
device over any music, at the music volume.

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
- `thengine::audio::synth::VoiceFilterSettings::resonance` (0–1) blends the
  original low-pass response into a resonant two-pole response and raises
  the band-pass peak. Allow headroom for the boost. Construction rejects
  invalid ranges and peak frequencies without a base with `std::invalid_argument`.
- Music playback calls `VoiceFilter::noteOn(pitch, velocity, routing)`.
  For manual synthesis call it on each note to reset integrators and LFO
  phase and apply modulation. MIDI pitch clamps to 0–127, velocity to 0–1.
  The filter owns its state and copies settings and routing. `reset()` clears
  signal history and phase while retaining the last note parameters.
  `keyTrack` (−1 to 1) scales cutoff in octaves per octave relative to C4.
  Velocity adds up to `velocityOctaves` (−4 to 4) and `velocityResonance`
  (−1 to 1). The sine LFO uses `lfoHz` (0.01–30 Hz) and `lfoOctaves`
  (0–4). Final frequencies and resonance clamp to their valid ranges.
  `FilterRouting` switches default to on. Disabling `enabled` bypasses
  the entire filter. Disabling `resonance` also suppresses its velocity
  contribution. Modulation amounts default to zero in both renderers.
- `Delay` adds stereo echoes with a delay of 0.005–2 seconds, a feedback gain
  of 0–0.8, and a wet gain of 0–1.
- `Reverb` adds a stereo tail with a 0.5–2 room size scale, an approximate
  decay time of 0.2–8 seconds, a damping cutoff in hertz, and a wet gain of 0–1.
- Construct `Delay` or `Reverb` with `EffectCapacity::Adjustable` to change it
  while it runs. `set` allocates nothing and returns false for invalid settings
  or a `Fixed` effect.
- `applyLoopDelay` and `applyLoopReverb` process a complete stereo loop in
  place. They prime the processor from the repeating dry input so tails carry
  across the boundary. Run these helpers during loading or offline rendering.

The optional `MusicLoopEffects` argument to `renderMusicLoop` overrides
filter settings by instrument index and adds delays by track index, then runs
the master reverb. Unlisted instruments use their own filter settings. Real-time score playback
uses the instrument filters, track delays and the master reverb from `RealtimeMusicOptions`.
Invalid values throw `std::invalid_argument`. Device-independent tests cover
filter response, echo spacing, reverb decay and loop boundaries.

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
