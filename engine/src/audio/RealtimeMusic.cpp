#include "thengine/audio/LiveInstrument.h"
#include "thengine/audio/RealtimeMusic.h"

#include "audio/MusicVoice.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace thengine::audio {
namespace {

constexpr std::size_t kMaxVoices = 64;
constexpr std::size_t kMaxTracks = 32;
constexpr std::uint32_t kQueueSize = 64;
constexpr std::size_t kMaxSimultaneousOnsets = 32;
constexpr std::uint32_t kBlendFrames = 480; // Ten milliseconds at 48 kHz.
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

bool validGain(float gain) noexcept { return gain >= 0.0f && gain <= 1.0f; }

struct MixCommand {
  enum class Kind { Override, Crossfade, Base, Delay, Reverb };
  Kind kind = Kind::Override;
  std::size_t track = 0;
  MusicTrackMix mix{};
  std::uint32_t ramp = 0;
  std::size_t incoming = 0;
  synth::DelaySettings delay{};
  double beats = 0;
  synth::ReverbSettings reverb{};
};

/// What the score says about one track. Curves refer to the automation beside them.
struct TrackScore {
  std::size_t instrument = 0;
  std::optional<detail::MixCurve> gain, pan; ///< Both or neither.
  std::optional<detail::ParameterCurves> parameters;
  std::optional<MusicDucking> ducking;
};

struct Channel {
  float left = 0;
  float right = 0;
  float targetLeft = 0;
  float targetRight = 0;
  std::uint32_t remaining = 0;
  float pan = 0;
  bool manual = false;
  MusicTrackMix base{};
  synth::EffectRamp baseGain, basePan, audible{1}; ///< Used with the mix curves.
  bool modulated = false;
  detail::VoiceModulation modulation{};
  std::uint32_t blend = 0; ///< Remaining frames of a move from replaced curves.
  float blendLeft = 0, blendRight = 0;
  detail::VoiceModulation blendModulation{};
  std::unique_ptr<synth::Delay> delay;
  synth::DelaySettings echo{};
  double echoBeats = 0; ///< Nonzero while the delay follows the tempo.
  detail::Ducker ducker{};
  synth::StereoFrame dry{};

  void set(MusicTrackMix mix, std::uint32_t ramp) noexcept {
    pan = mix.pan;
    synth::constantPowerGains(pan, targetLeft, targetRight);
    const float gain = mix.muted ? 0.0f : mix.gain;
    targetLeft *= gain;
    targetRight *= gain;
    remaining = ramp;
    if (ramp == 0) {
      left = targetLeft;
      right = targetRight;
    }
  }

  void setBase(MusicTrackMix mix, std::uint32_t ramp, bool curved) noexcept {
    base = mix;
    manual = false;
    if (curved) {
      baseGain.set(mix.gain, ramp);
      basePan.set(mix.pan, ramp);
      audible.set(mix.muted ? 0.f : 1.f, ramp);
    } else {
      set(mix, ramp);
    }
  }

  /// Continue from the current sound after the track's curves were replaced.
  void replaceCurves(bool wereCurved, bool curved, bool restarting) noexcept {
    blend = restarting ? 0 : kBlendFrames; // Curves start over with the cycle in any case.
    if (manual) return;
    if (curved && !wereCurved) setBase(base, 0, true);
    if (!curved && wereCurved) set(base, kBlendFrames);
  }

  void follow(TrackScore &score, std::size_t position) noexcept {
    const bool starting = blend == kBlendFrames;
    const float weight = static_cast<float>(blend) / kBlendFrames;
    if (score.gain && !manual) {
      if (!position) score.gain->next = score.pan->next = 0;
      score.gain->fallback = baseGain.advance();
      score.pan->fallback = basePan.advance();
      const float oldLeft = left, oldRight = right;
      set({score.gain->at(position) * audible.advance(), score.pan->at(position)}, 0);
      if (starting) {
        blendLeft = oldLeft - left;
        blendRight = oldRight - right;
      }
      if (blend) {
        left += blendLeft * weight;
        right += blendRight * weight;
      }
    }
    if (score.parameters || modulated) {
      const auto old = modulation;
      modulation = {};
      if (score.parameters) {
        if (!position) score.parameters->rewind();
        modulation = score.parameters->at(position);
      }
      if (starting) blendModulation = detail::difference(old, modulation);
      if (blend) detail::addScaled(modulation, blendModulation, weight);
      modulated = score.parameters || blend;
    }
    if (blend) --blend;
  }

  void advance() noexcept {
    if (remaining == 0) return;
    if (remaining == 1) {
      left = targetLeft;
      right = targetRight;
    } else {
      left += (targetLeft - left) / static_cast<float>(remaining);
      right += (targetRight - right) / static_cast<float>(remaining);
    }
    --remaining;
  }
};

struct PreparedPatch {
  explicit PreparedPatch(MusicInstrument patch)
      : instrument(std::move(patch)), stepper(instrument.pitchSequencer), filter(instrument.filter),
        sources(instrument.oscillators ? 1u + instrument.oscillators->bEnabled : instrument.partials.size()),
        filtered(detail::filterEnabled(instrument.filter)) {}

  MusicInstrument instrument;
  MusicPitchStepper stepper;
  synth::VoiceFilter filter;
  std::size_t sources;
  bool filtered;
};

constexpr std::uint32_t kPatchQueueSize = 8;
constexpr std::uint32_t kFadeFrames = 192; // Four milliseconds at 48 kHz.

struct Event {
  MusicNote note;
  std::size_t onset;
  std::size_t gate;
  std::size_t track;
  float glide;
  std::uint32_t seed;
};

/// A note is the same one across scores while these stay equal: track, patch, beat and pitch.
using NoteKey = std::tuple<std::size_t, std::size_t, double, int>;

struct PreparedScore {
  std::vector<MusicTrackAutomation> automation;
  std::vector<TrackScore> tracks;
  std::vector<Event> events;
  std::vector<std::size_t> fresh; ///< Events that the previous score did not have.
  double secondsPerBeat = 0;
  std::size_t loopFrames = 0;
  std::size_t loopStart = 0;
  // Only what this score adds to the previous one.
  struct AddedTrack {
    MusicTrackMix mix;
    std::unique_ptr<synth::Delay> delay;
    synth::DelaySettings echo;
    double echoBeats = 0;
  };
  std::vector<AddedTrack> addedTracks;
  std::vector<std::unique_ptr<PreparedPatch>> addedPatches;

  [[nodiscard]] std::size_t onset(double beat) const noexcept {
    return detail::frames(beat * secondsPerBeat) % loopFrames;
  }
};

/// Carries either a patch or a score. The producer destroys what the consumer swapped out.
struct Change {
  std::size_t index = 0;
  std::unique_ptr<PreparedPatch> patch;
  std::unique_ptr<PreparedScore> score;
};

struct VoiceSlot {
  detail::MusicVoice voice;
  Event event{};
  bool incoming = false;

  void trigger(const PreparedPatch &patch, std::size_t patchIndex, const Event &onset, std::uint64_t time) noexcept {
    incoming = false;
    event = onset;
    instrument = patchIndex;
    track = onset.track;
    sources = patch.sources;
    started = time;
    voice.start(onset.note, patch.instrument, patch.filter, patch.stepper, onset.gate, time,
                patch.instrument.portamento.enabled ? onset.glide : 0.f, onset.seed, patch.filtered);
  }
  std::size_t track = 0;
  std::size_t instrument = 0;
  std::size_t sources = 0;
  std::uint64_t started = 0;
};

} // namespace

struct RealtimeMusic::Impl {
  RealtimeMusicOptions options;
  // Producer state, describing the latest accepted score.
  std::size_t trackCount = 0, patchCount = 0;
  std::vector<NoteKey> notes;

  std::unique_ptr<PreparedScore> score;
  std::vector<std::unique_ptr<PreparedPatch>> patches;
  std::array<Change, kPatchQueueSize> changes{};
  std::atomic<std::uint32_t> changeRead{0}, changeWrite{0}, rendered{0};
  std::atomic<float> renderedBeat{0};
  std::atomic<bool> looping{true}, atEnd{false};
  std::atomic<std::uint32_t> playingTracks{0}; ///< Tracks that the consumer can control.
  std::uint32_t fading = 0;
  std::vector<VoiceSlot> tails;
  std::size_t tailCount = 0;
  std::array<Channel, kMaxTracks> channels{};
  std::vector<VoiceSlot> voices;
  std::optional<synth::Reverb> reverb;
  std::array<MixCommand, kQueueSize> queue{};
  std::atomic<std::uint32_t> read{0};
  std::atomic<std::uint32_t> write{0};
  std::atomic<std::uint32_t> dropped{0};
  std::atomic<std::uint32_t> stolen{0};
  std::size_t position = 0;
  std::size_t nextEvent = 0;
  std::uint64_t clock = 0;

  Impl(MusicSequence sequence, RealtimeMusicOptions settings) : options(std::move(settings)) {
    if (options.trackCapacity < 1 || options.trackCapacity > kMaxTracks || options.instrumentCapacity > 32 ||
        options.voiceLimit < 1 || options.voiceLimit > kMaxVoices ||
        options.oscillatorLimit < 1 || options.oscillatorLimit > 128) {
      throw std::invalid_argument("Invalid real-time music capacity");
    }
    voices.resize(options.voiceLimit);
    tails.resize(options.voiceLimit);
    patches.resize(options.instrumentCapacity);
    looping = options.loop;
    score = prepare(std::move(sequence), {std::move(options.automation), std::move(options.delays),
                                          std::move(options.muted), std::move(options.delayBeats),
                                          std::move(options.ducking)});
    if (options.adjustableEffects || options.reverb.wet != 0.0f)
      reverb.emplace(options.reverb, synth::kSampleRate, effectCapacity());
    addTracksAndPatches();
  }

  [[nodiscard]] synth::EffectCapacity effectCapacity() const noexcept {
    return options.adjustableEffects ? synth::EffectCapacity::Adjustable : synth::EffectCapacity::Fixed;
  }

  /// Validate and allocate everything that the consumer needs to play the score.
  std::unique_ptr<PreparedScore> prepare(MusicSequence sequence, RealtimeScoreSettings settings) {
    const auto count = sequence.tracks.size();
    if (count < trackCount || count > options.trackCapacity ||
        sequence.instruments.size() < patchCount || sequence.instruments.size() > options.instrumentCapacity ||
        settings.delays.size() > count || settings.muted.size() > count || settings.automation.size() > count ||
        settings.delayBeats.size() > count)
      throw std::invalid_argument("Invalid real-time music capacity");
    auto result = std::make_unique<PreparedScore>();
    auto &next = *result;
    next.secondsPerBeat = 60.0 / sequence.bpm;
    detail::validate(sequence, {}, next.secondsPerBeat, options.allowEmpty || trackCount > 0);
    next.loopFrames = detail::frames(musicLoopBeats(sequence) * next.secondsPerBeat);
    next.loopStart = detail::frames(sequence.loopStartBeat * next.secondsPerBeat);
    detail::validateDelayBeats(settings.delayBeats);
    detail::validateDucking(settings.ducking, count);
    for (std::size_t i = patchCount; i < sequence.instruments.size(); ++i) {
      auto prepared = std::make_unique<PreparedPatch>(std::move(sequence.instruments[i]));
      if (prepared->sources > options.oscillatorLimit)
        throw std::invalid_argument("Music patch exceeds the oscillator budget");
      next.addedPatches.push_back(std::move(prepared));
    }
    next.automation = std::move(settings.automation);
    next.automation.resize(count);
    next.tracks.resize(count);
    std::vector<NoteKey> keys;
    for (std::size_t trackIndex = 0; trackIndex < count; ++trackIndex) {
      const auto &track = sequence.tracks[trackIndex];
      const auto &lane = next.automation[trackIndex];
      auto &typed = next.tracks[trackIndex];
      typed.instrument = track.instrument;
      detail::validateAutomation(lane, musicLoopBeats(sequence), trackIndex);
      if (const auto duck = std::ranges::find(settings.ducking, trackIndex, &MusicDucking::track);
          duck != settings.ducking.end())
        typed.ducking = *duck;
      if (std::ranges::any_of(lane.parameters, [](const auto &entry) { return !entry.points.empty(); }))
        typed.parameters.emplace(lane, next.secondsPerBeat);
      if (!lane.gain.empty() || !lane.pan.empty()) {
        typed.gain.emplace(detail::MixCurve{lane.gain, track.gain, next.secondsPerBeat});
        typed.pan.emplace(detail::MixCurve{lane.pan, track.pan, next.secondsPerBeat});
      }
      if (trackIndex >= trackCount) {
        const bool muted = trackIndex < settings.muted.size() && settings.muted[trackIndex];
        const auto echo = trackIndex < settings.delays.size() ? settings.delays[trackIndex] : synth::DelaySettings{};
        auto &added = next.addedTracks.emplace_back();
        added.mix = {track.gain, track.pan, muted};
        added.echoBeats = trackIndex < settings.delayBeats.size() ? settings.delayBeats[trackIndex] : 0;
        added.echo = detail::syncedDelay(echo, added.echoBeats, next.secondsPerBeat);
        if (options.adjustableEffects || echo.wet != 0)
          added.delay = std::make_unique<synth::Delay>(
              added.echo, synth::kSampleRate,
              // A synced delay needs room for the times of later tempos.
              added.echoBeats > 0 ? synth::EffectCapacity::Adjustable : effectCapacity());
      }
      // Portamento can be enabled live, so retain the potential legato offsets.
      const auto offsets = detail::portamentoOffsets(track, next.secondsPerBeat, next.loopFrames);
      for (std::size_t i = 0; i < track.notes.size(); ++i) {
        const auto &note = track.notes[i];
        if (note.velocity == 0.0f) continue;
        const auto seed = options.deriveNoiseSeed
            ? deriveMusicSeed(options.seed, static_cast<std::uint32_t>(trackIndex), static_cast<std::uint32_t>(i))
            : 0u;
        next.events.push_back({note, next.onset(note.beat), detail::frames(note.duration * next.secondsPerBeat),
                               trackIndex, offsets[i], seed});
        keys.emplace_back(trackIndex, track.instrument, note.beat, note.pitch);
      }
    }
    std::stable_sort(next.events.begin(), next.events.end(), [](const Event &a, const Event &b) {
      return a.onset < b.onset;
    });
    for (std::size_t i = kMaxSimultaneousOnsets; i < next.events.size(); ++i) {
      if (next.events[i].onset == next.events[i - kMaxSimultaneousOnsets].onset) {
        throw std::invalid_argument("Too many simultaneous music note onsets");
      }
    }
    for (std::size_t i = 0; i < next.events.size(); ++i) {
      const auto &event = next.events[i];
      const NoteKey key{event.track, next.tracks[event.track].instrument, event.note.beat, event.note.pitch};
      if (!std::ranges::binary_search(notes, key)) next.fresh.push_back(i);
    }
    std::ranges::sort(keys);
    notes = std::move(keys);
    trackCount = count;
    patchCount = sequence.instruments.size();
    return result;
  }

  void addTracksAndPatches() noexcept {
    const auto firstTrack = score->tracks.size() - score->addedTracks.size();
    for (std::size_t i = 0; i < score->addedTracks.size(); ++i) {
      auto &channel = channels[firstTrack + i];
      channel.delay = std::move(score->addedTracks[i].delay);
      channel.echo = score->addedTracks[i].echo;
      channel.echoBeats = score->addedTracks[i].echoBeats;
      channel.setBase(score->addedTracks[i].mix, 0, score->tracks[firstTrack + i].gain.has_value());
    }
    auto slot = std::ranges::find_if(patches, [](const auto &patch) { return !patch; });
    for (auto &patch : score->addedPatches) *slot++ = std::move(patch);
    playingTracks.store(static_cast<std::uint32_t>(score->tracks.size()), std::memory_order_release);
  }

  bool enqueueScore(MusicSequence sequence, RealtimeScoreSettings settings) {
    const auto tail = changeWrite.load(std::memory_order_relaxed);
    if (tail - changeRead.load(std::memory_order_acquire) == kPatchQueueSize) {
      dropped.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    changes[tail % kPatchQueueSize] = {0, nullptr, prepare(std::move(sequence), std::move(settings))};
    changeWrite.store(tail + 1, std::memory_order_release);
    return true;
  }

  /// The sounding note's event in the score, or null when it was removed or changed.
  const Event *find(const VoiceSlot &slot) const noexcept {
    const auto &note = slot.event.note;
    if (score->tracks[slot.track].instrument != slot.instrument) return nullptr;
    const auto onset = score->onset(note.beat);
    auto event = std::ranges::lower_bound(score->events, onset, {}, &Event::onset);
    for (; event != score->events.end() && event->onset == onset; ++event)
      if (event->track == slot.track && event->note.beat == note.beat && event->note.pitch == note.pitch)
        return &*event;
    return nullptr;
  }

  void applyScore(std::unique_ptr<PreparedScore> &change) noexcept {
    score.swap(change);
    const auto &old = *change;
    const bool ended = position == old.loopFrames;
    const auto before = position;
    const bool retimed = score->secondsPerBeat != old.secondsPerBeat;
    if (retimed) position = detail::frames(static_cast<double>(position) / detail::kRate * score->secondsPerBeat /
                                           old.secondsPerBeat);
    const bool wrapped = !ended && position >= score->loopFrames;
    if (ended) position = score->loopFrames;
    else if (wrapped) position = looping.load(std::memory_order_relaxed)
        ? score->loopStart + (position - score->loopStart) % (score->loopFrames - score->loopStart)
        : score->loopFrames;
    if (retimed)
      for (auto &channel : std::span(channels).first(old.tracks.size()))
        if (channel.echoBeats > 0 && channel.delay) {
          channel.echo = detail::syncedDelay(channel.echo, channel.echoBeats, score->secondsPerBeat);
          channel.delay->set(channel.echo);
        }
    // Rounding at a new tempo must neither skip nor repeat a note, so compare at the old tempo.
    const auto passed = [&](const Event &event) {
      return wrapped || !retimed ? event.onset < position : old.onset(event.note.beat) < before;
    };
    nextEvent = static_cast<std::size_t>(std::ranges::partition_point(score->events, passed) - score->events.begin());

    for (std::size_t i = 0; i < score->tracks.size(); ++i) {
      auto &track = score->tracks[i];
      if (track.gain) {
        track.gain->seek(position);
        track.pan->seek(position);
      }
      if (track.parameters) track.parameters->seek(position);
      if (i < old.tracks.size()) 
        channels[i].replaceCurves(old.tracks[i].gain.has_value(), track.gain.has_value(), position == 0);
    }
    addTracksAndPatches();

    for (auto &slot : voices) {
      if (!slot.voice.active() || slot.voice.released()) continue;
      const auto *event = find(slot);
      if (event && !retimed && event->note.duration == slot.event.note.duration) continue;
      double seconds = 0;
      if (event) {
        const double beats = static_cast<double>(slot.voice.gate() - slot.voice.age()) /
                                 (detail::kRate * old.secondsPerBeat) +
                             event->note.duration - slot.event.note.duration;
        seconds = beats * score->secondsPerBeat;
        slot.event.note.duration = event->note.duration;
      }
      slot.voice.holdFor(seconds > 0 ? detail::frames(seconds) : 0);
      slot.event.gate = slot.voice.gate();
    }
    if (position == score->loopFrames) return;
    // Notes written under the playhead sound for the rest of their length.
    constexpr std::size_t kShortest = 480;
    for (const auto index : score->fresh) {
      if (index >= nextEvent) break;
      auto event = score->events[index];
      const auto elapsed = position > event.onset ? position - event.onset : 0;
      if (elapsed + kShortest > event.gate) continue;
      event.gate -= elapsed;
      start(event);
    }
  }

  bool enqueue(MixCommand command) noexcept {
    const auto tail = write.load(std::memory_order_relaxed);
    if (tail - read.load(std::memory_order_acquire) == kQueueSize) {
      dropped.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    queue[tail % kQueueSize] = command;
    write.store(tail + 1, std::memory_order_release);
    return true;
  }

  void applyCommands() noexcept {
    auto head = read.load(std::memory_order_relaxed);
    const auto tail = write.load(std::memory_order_acquire);
    while (head != tail) {
      const auto &cmd = queue[head % kQueueSize];
      auto &out = channels[cmd.track];
      switch (cmd.kind) {
      case MixCommand::Kind::Override:
        out.manual = true;
        out.set(cmd.mix, cmd.ramp);
        break;
      case MixCommand::Kind::Crossfade: {
        auto &in = channels[cmd.incoming];
        out.manual = in.manual = true;
        out.set({0, out.pan, true}, cmd.ramp);
        in.set({cmd.mix.gain, in.pan}, cmd.ramp);
        break;
      }
      case MixCommand::Kind::Base:
        out.setBase(cmd.mix, cmd.ramp, score->tracks[cmd.track].gain.has_value());
        break;
      case MixCommand::Kind::Delay:
        out.echoBeats = cmd.beats;
        out.echo = detail::syncedDelay(cmd.delay, cmd.beats, score->secondsPerBeat);
        out.delay->set(out.echo);
        break;
      case MixCommand::Kind::Reverb: reverb->set(cmd.reverb); break;
      }
      ++head;
    }
    read.store(head, std::memory_order_release);
  }

  bool enqueuePatch(std::size_t index, MusicInstrument instrument) {
    if (index >= patchCount) return false;
    detail::validateInstrument(instrument);
    const auto tail = changeWrite.load(std::memory_order_relaxed);
    if (tail - changeRead.load(std::memory_order_acquire) == kPatchQueueSize) {
      dropped.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    auto patch = std::make_unique<PreparedPatch>(std::move(instrument));
    if (patch->sources > options.oscillatorLimit) return false;
    // Only the producer destroys retired patches and their vector storage.
    changes[tail % kPatchQueueSize] = {index, std::move(patch), nullptr};
    changeWrite.store(tail + 1, std::memory_order_release);
    return true;
  }

  void applyChange() noexcept {
    const auto head = changeRead.load(std::memory_order_relaxed);
    if (fading || head == changeWrite.load(std::memory_order_acquire)) return;
    auto &change = changes[head % kPatchQueueSize];
    if (change.score) {
      applyScore(change.score);
      changeRead.store(head + 1, std::memory_order_release);
      return;
    }
    auto &patch = patches[change.index];
    patch.swap(change.patch);
    tailCount = 0;
    const auto slots = std::span(voices);
    std::size_t sources = 0;
    for (auto &slot : slots) slot.incoming = false;
    for (const auto &slot : slots)
      if (slot.voice.active() && slot.instrument != change.index) sources += slot.sources;
    for (auto &slot : slots) {
      if (!slot.voice.active() || slot.instrument != change.index) continue;
      auto &old = tails[tailCount++];
      old = slot;
      if (sources + patch->sources > options.oscillatorLimit) {
        slot.voice.stop();
        stolen.fetch_add(1, std::memory_order_relaxed);
        continue;
      }
      slot.trigger(*patch, change.index, old.event, old.started);
      slot.voice.resume(old.voice, clock);
      slot.incoming = true;
      if (slot.voice.active()) sources += patch->sources;
    }
    // Old voices reference the retired patch until the last fade sample.
    if (tailCount) fading = kFadeFrames;
    else changeRead.store(head + 1, std::memory_order_release);
  }

  void start(const Event &event) noexcept {
    const auto patchId = score->tracks[event.track].instrument;
    const auto &patch = *patches[patchId];
    const auto slots = std::span(voices);
    std::size_t sources = 0;
    VoiceSlot *available = nullptr;
    for (auto &slot : slots) {
      if (slot.voice.active()) sources += slot.sources;
      else if (!available) available = &slot;
    }
    while (!available || sources + patch.sources > options.oscillatorLimit) {
      VoiceSlot *victim = nullptr;
      for (auto &slot : slots) {
        if (!slot.voice.active()) continue;
        if (!victim || (slot.voice.released() && !victim->voice.released()) ||
            (slot.voice.released() == victim->voice.released() && slot.started < victim->started)) {
          victim = &slot;
        }
      }
      sources -= victim->sources;
      victim->voice.stop();
      if (!available) available = victim;
      stolen.fetch_add(1, std::memory_order_relaxed);
    }
    available->trigger(patch, patchId, event, clock);
  }

  /// Return to the loop start, which skips any intro.
  void wrap() noexcept {
    position = score->loopStart;
    nextEvent = static_cast<std::size_t>(
        std::ranges::lower_bound(score->events, position, {}, &Event::onset) - score->events.begin());
    for (auto &track : score->tracks) {
      if (track.gain) {
        track.gain->seek(position);
        track.pan->seek(position);
      }
      if (track.parameters) track.parameters->seek(position);
    }
  }

  synth::StereoFrame next() noexcept {
    const bool loop = looping.load(std::memory_order_relaxed);
    if (position == score->loopFrames && loop) wrap();
    const bool ended = position == score->loopFrames;
    if (ended && !options.ringOut) return {};
    while (!ended && nextEvent < score->events.size() && score->events[nextEvent].onset <= position) {
      const auto &event = score->events[nextEvent++];
      for (std::size_t i = 0; i < score->tracks.size(); ++i)
        if (const auto &duck = score->tracks[i].ducking; duck && duck->source == event.track)
          channels[i].ducker.trigger(*duck, event.note.velocity);
      start(event);
    }
    const auto activeChannels = std::span(channels).first(score->tracks.size());
    for (std::size_t i = 0; i < activeChannels.size(); ++i) {
      auto &channel = activeChannels[i];
      channel.follow(score->tracks[i], position);
      channel.advance();
      channel.dry = {};
    }
    auto mix = [&](VoiceSlot &slot, float gain) {
      auto &channel = channels[slot.track];
      const auto sample = slot.voice.next(channel.modulated ? &channel.modulation : nullptr) * gain;
      channel.dry.left += sample * channel.left;
      channel.dry.right += sample * channel.right;
    };
    const float outgoing = static_cast<float>(fading) / kFadeFrames;
    const auto head = changeRead.load(std::memory_order_relaxed);
    for (auto &slot : std::span(voices)) {
      if (!slot.voice.active()) continue;
      mix(slot, slot.incoming ? 1 - outgoing : 1);
    }
    if (fading) {
      for (auto &old : std::span(tails).first(tailCount))
        if (old.voice.active()) mix(old, outgoing);
      if (!--fading) changeRead.store(head + 1, std::memory_order_release);
    }
    synth::StereoFrame bus{};
    for (auto &channel : activeChannels) {
      const float ducked = channel.ducker.next();
      channel.dry.left *= ducked;
      channel.dry.right *= ducked;
      const auto signal = channel.delay ? channel.delay->process(channel.dry) : channel.dry;
      bus.left += signal.left;
      bus.right += signal.right;
    }
    ++clock;
    if (!ended && ++position == score->loopFrames && loop) wrap();
    if (reverb) bus = reverb->process(bus);
    bus.left = std::clamp(bus.left, -1.0f, 1.0f);
    bus.right = std::clamp(bus.right, -1.0f, 1.0f);
    return bus;
  }
};

RealtimeMusic::RealtimeMusic(MusicSequence sequence, RealtimeMusicOptions options)
    : impl_(std::make_unique<Impl>(std::move(sequence), std::move(options))) {}

RealtimeMusic::~RealtimeMusic() = default;

void RealtimeMusic::render(std::span<synth::StereoFrame> output) noexcept {
  impl_->applyCommands();
  if (!output.empty()) impl_->applyChange();
  for (auto &frame : output) frame = impl_->next();
  const auto position = impl_->position;
  impl_->rendered.store(static_cast<std::uint32_t>(position), std::memory_order_relaxed);
  impl_->renderedBeat.store(static_cast<float>(position / (detail::kRate * impl_->score->secondsPerBeat)),
                            std::memory_order_relaxed);
  impl_->atEnd.store(position == impl_->score->loopFrames, std::memory_order_relaxed);
}

bool RealtimeMusic::setScore(MusicSequence sequence, RealtimeScoreSettings settings) {
  return impl_->enqueueScore(std::move(sequence), std::move(settings));
}

void RealtimeMusic::setLoop(bool loop) noexcept { impl_->looping.store(loop, std::memory_order_relaxed); }

double RealtimeMusic::beat() const noexcept { return impl_->renderedBeat.load(std::memory_order_relaxed); }

bool RealtimeMusic::ended() const noexcept { return impl_->atEnd.load(std::memory_order_relaxed); }

bool RealtimeMusic::setInstrument(std::size_t index, MusicInstrument instrument) {
  return impl_->enqueuePatch(index, std::move(instrument));
}

std::uint32_t RealtimeMusic::frame() const noexcept {
  return impl_->rendered.load(std::memory_order_relaxed);
}

bool RealtimeMusic::setTrackMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames) noexcept {
  return track < impl_->playingTracks.load(std::memory_order_acquire) && validGain(mix.gain) &&
         mix.pan >= -1.0f && mix.pan <= 1.0f &&
         impl_->enqueue({.track = track, .mix = mix, .ramp = rampFrames});
}

bool RealtimeMusic::setTrackBaseMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames) noexcept {
  return track < impl_->playingTracks.load(std::memory_order_acquire) && validGain(mix.gain) &&
         mix.pan >= -1.0f && mix.pan <= 1.0f &&
         impl_->enqueue({.kind = MixCommand::Kind::Base, .track = track, .mix = mix, .ramp = rampFrames});
}

bool RealtimeMusic::setTrackDelay(std::size_t track, synth::DelaySettings settings) noexcept {
  return impl_->options.adjustableEffects && track < impl_->playingTracks.load(std::memory_order_acquire) &&
         synth::Delay::valid(settings) &&
         impl_->enqueue({.kind = MixCommand::Kind::Delay, .track = track, .delay = settings});
}

bool RealtimeMusic::setReverb(synth::ReverbSettings settings) noexcept {
  return impl_->options.adjustableEffects && synth::Reverb::valid(settings) &&
         impl_->enqueue({.kind = MixCommand::Kind::Reverb, .reverb = settings});
}

bool RealtimeMusic::setTrackSyncedDelay(std::size_t track, synth::DelaySettings settings,
                                        double beats) noexcept {
  settings.seconds = .1f; // Replaced by the length in beats.
  return impl_->options.adjustableEffects && track < impl_->playingTracks.load(std::memory_order_acquire) &&
         beats > 0 && beats <= 1e6 && synth::Delay::valid(settings) &&
         impl_->enqueue({.kind = MixCommand::Kind::Delay, .track = track, .delay = settings, .beats = beats});
}

bool RealtimeMusic::crossfade(std::size_t outgoing, std::size_t incoming, float incomingGain,
                             std::uint32_t rampFrames) noexcept {
  const auto count = impl_->playingTracks.load(std::memory_order_acquire);
  return outgoing != incoming && outgoing < count && incoming < count && validGain(incomingGain) &&
         impl_->enqueue({.kind = MixCommand::Kind::Crossfade, .track = outgoing, .mix = {incomingGain},
                          .ramp = rampFrames, .incoming = incoming});
}

RealtimeMusicStats RealtimeMusic::stats() const noexcept {
  return {impl_->stolen.load(std::memory_order_relaxed), impl_->dropped.load(std::memory_order_relaxed)};
}

struct LiveInstrument::Impl {
  static constexpr std::size_t kNotes = 16;
  enum class State { Free, Pending, Playing };
  // The producer owns `next` when idle and the consumer otherwise.
  enum class Change { Idle, Queued, Fading };
  // The producer owns a free slot and the consumer owns it otherwise. The state hands it over.
  struct Slot {
    std::atomic<State> state{State::Free};
    std::atomic<bool> released{false};
    std::atomic<Change> change{Change::Idle};
    std::unique_ptr<PreparedPatch> patch, next; ///< While fading, `next` holds the outgoing patch.
    detail::MusicVoice voice, outgoing;
    std::uint32_t fading = 0;
    MusicNote note;
    float glide = 0;
    std::uint32_t id = 0;
  };
  std::array<Slot, kNotes> slots{};
  std::uint32_t lastId = 0;
  std::uint64_t clock = 0;

  void startPending() noexcept {
    for (auto &slot : slots) {
      if (slot.state.load(std::memory_order_acquire) != State::Pending) continue;
      // Legato from the most recent note that is still held. Portamento can be enabled later.
      const Slot *previous = nullptr;
      for (const auto &other : slots) {
        if (other.state.load(std::memory_order_relaxed) == State::Playing && !other.voice.released() &&
            (!previous || other.id > previous->id)) previous = &other;
      }
      slot.glide = previous ? 100.0f * (previous->note.pitch - slot.note.pitch) : 0.f;
      slot.fading = 0;
      start(slot, std::numeric_limits<std::size_t>::max() / 2);
      slot.state.store(State::Playing, std::memory_order_relaxed);
    }
  }

  void start(Slot &slot, std::size_t gate) noexcept {
    const auto &patch = *slot.patch;
    slot.voice.start(slot.note, patch.instrument, patch.filter, patch.stepper, gate, clock,
                     patch.instrument.portamento.enabled ? slot.glide : 0.f, 0, patch.filtered);
  }

  void applyChange(Slot &slot) noexcept {
    if (slot.change.load(std::memory_order_acquire) != Change::Queued) return;
    slot.patch.swap(slot.next);
    slot.outgoing = slot.voice;
    start(slot, slot.outgoing.gate());
    slot.voice.resume(slot.outgoing, clock);
    slot.fading = kFadeFrames;
    slot.change.store(Change::Fading, std::memory_order_relaxed);
  }
};

LiveInstrument::LiveInstrument() : impl_(std::make_unique<Impl>()) {}
LiveInstrument::~LiveInstrument() = default;

std::uint32_t LiveInstrument::noteOn(const MusicInstrument &instrument, int pitch, float velocity) {
  detail::validateInstrument(instrument);
  if (pitch < 0 || pitch > 127 || !validGain(velocity)) return 0;
  for (auto &slot : impl_->slots) {
    if (slot.state.load(std::memory_order_acquire) != Impl::State::Free) continue;
    slot.patch = std::make_unique<PreparedPatch>(instrument);
    // The previous note may have ended before its last change was applied.
    slot.change.store(Impl::Change::Idle, std::memory_order_relaxed);
    slot.note = {0, 0, pitch, velocity};
    slot.id = ++impl_->lastId;
    slot.released.store(false, std::memory_order_relaxed);
    slot.state.store(Impl::State::Pending, std::memory_order_release);
    return slot.id;
  }
  return 0;
}

bool LiveInstrument::setInstrument(std::uint32_t id, const MusicInstrument &instrument) {
  detail::validateInstrument(instrument);
  for (auto &slot : impl_->slots) {
    if (id == 0 || slot.id != id) continue;
    if (slot.state.load(std::memory_order_acquire) == Impl::State::Free ||
        slot.change.load(std::memory_order_acquire) != Impl::Change::Idle) return false;
    slot.next = std::make_unique<PreparedPatch>(instrument);
    slot.change.store(Impl::Change::Queued, std::memory_order_release);
    return true;
  }
  return false;
}

void LiveInstrument::noteOff(std::uint32_t id) noexcept {
  for (auto &slot : impl_->slots)
    if (id != 0 && slot.id == id) slot.released.store(true, std::memory_order_release);
}

void LiveInstrument::allNotesOff() noexcept {
  for (auto &slot : impl_->slots) slot.released.store(true, std::memory_order_release);
}

void LiveInstrument::render(std::span<synth::StereoFrame> output) noexcept {
  impl_->startPending();
  std::ranges::fill(output, synth::StereoFrame{});
  float left, right;
  synth::constantPowerGains(0, left, right);
  for (auto &slot : impl_->slots) {
    if (slot.state.load(std::memory_order_relaxed) != Impl::State::Playing) continue;
    if (!output.empty()) impl_->applyChange(slot);
    if (slot.released.load(std::memory_order_acquire)) slot.voice.release();
    for (auto &frame : output) {
      if (!slot.voice.active() && slot.fading == 0) break;
      float sample = slot.voice.active() ? slot.voice.next() * 0.8f : 0.f;
      if (slot.fading > 0) {
        const float old = slot.outgoing.active() ? slot.outgoing.next() * 0.8f : 0.f;
        sample = std::lerp(sample, old, static_cast<float>(slot.fading) / kFadeFrames);
        if (--slot.fading == 0) slot.change.store(Impl::Change::Idle, std::memory_order_release);
      }
      frame.left += sample * left;
      frame.right += sample * right;
    }
    if (!slot.voice.active() && slot.fading == 0)
      slot.state.store(Impl::State::Free, std::memory_order_release);
  }
  for (auto &frame : output) {
    frame.left = std::clamp(frame.left, -1.0f, 1.0f);
    frame.right = std::clamp(frame.right, -1.0f, 1.0f);
  }
  impl_->clock += output.size();
}

} // namespace thengine::audio
