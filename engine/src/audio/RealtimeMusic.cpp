#include "thengine/audio/LiveInstrument.h"
#include "thengine/audio/RealtimeMusic.h"

#include "audio/MusicVoice.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <limits>
#include <stdexcept>
#include <utility>

namespace thengine::audio {
namespace {

constexpr std::size_t kMaxVoices = 64;
constexpr std::size_t kMaxTracks = 32;
constexpr std::uint32_t kQueueSize = 64;
constexpr std::size_t kMaxSimultaneousOnsets = 32;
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
  synth::ReverbSettings reverb{};
};

struct Channel {
  float left = 0;
  float right = 0;
  float targetLeft = 0;
  float targetRight = 0;
  std::uint32_t remaining = 0;
  float pan = 0;
  bool manual = false;
  std::optional<detail::MixCurve> gainCurve, panCurve;
  synth::EffectRamp baseGain, basePan, audible{1}; ///< Used with the mix curves.
  std::optional<detail::ParameterCurves> parameters;
  detail::VoiceModulation modulation{};
  std::optional<synth::Delay> delay;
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

  void setBase(MusicTrackMix mix, std::uint32_t ramp) noexcept {
    if (gainCurve) {
      manual = false;
      baseGain.set(mix.gain, ramp);
      basePan.set(mix.pan, ramp);
      audible.set(mix.muted ? 0.f : 1.f, ramp);
    } else {
      set(mix, ramp);
    }
  }

  void followCurves(std::size_t position) noexcept {
    if (!position) gainCurve->next = panCurve->next = 0;
    gainCurve->fallback = baseGain.advance();
    panCurve->fallback = basePan.advance();
    set({gainCurve->at(position) * audible.advance(), panCurve->at(position)}, 0);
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

struct PatchChange {
  std::size_t index = 0;
  std::unique_ptr<PreparedPatch> patch;
};

struct Event {
  MusicNote note;
  std::size_t onset;
  std::size_t gate;
  std::size_t track;
  float glide;
  std::uint32_t seed;
};

struct VoiceSlot {
  detail::MusicVoice voice;
  const Event *event = nullptr;
  bool incoming = false;

  void trigger(const PreparedPatch &patch, const Event &onset, std::uint64_t time) noexcept {
    incoming = false;
    event = &onset;
    track = onset.track;
    sources = patch.sources;
    started = time;
    voice.start(onset.note, patch.instrument, patch.filter, patch.stepper, onset.gate, time,
                patch.instrument.portamento.enabled ? onset.glide : 0.f, onset.seed, patch.filtered);
  }
  std::size_t track = 0;
  std::size_t sources = 0;
  std::uint64_t started = 0;
};

} // namespace

struct RealtimeMusic::Impl {
  MusicSequence score;
  RealtimeMusicOptions options;
  std::vector<Event> events;
  std::vector<std::unique_ptr<PreparedPatch>> patches;
  std::array<PatchChange, kPatchQueueSize> changes{};
  std::atomic<std::uint32_t> changeRead{0}, changeWrite{0}, rendered{0};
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
  std::size_t loopFrames = 0;
  std::size_t position = 0;
  std::size_t nextEvent = 0;
  std::uint64_t clock = 0;

  Impl(MusicSequence sequence, RealtimeMusicOptions settings)
      : score(std::move(sequence)), options(std::move(settings)) {
    if (options.trackCapacity < 1 || options.trackCapacity > kMaxTracks ||
        score.tracks.size() > options.trackCapacity || options.instrumentCapacity > 32 ||
        score.instruments.size() > options.instrumentCapacity ||
        options.delays.size() > score.tracks.size() || options.muted.size() > score.tracks.size() || options.automation.size() > score.tracks.size() ||
        options.voiceLimit < 1 || options.voiceLimit > kMaxVoices ||
        options.oscillatorLimit < 1 || options.oscillatorLimit > 128) {
      throw std::invalid_argument("Invalid real-time music capacity");
    }
    voices.resize(options.voiceLimit);
    tails.resize(options.voiceLimit);
    const double secondsPerBeat = 60.0 / score.bpm;
    detail::validate(score, {}, secondsPerBeat);
    loopFrames = detail::frames(musicLoopBeats(score) * secondsPerBeat);
    const auto capacity = options.adjustableEffects ? synth::EffectCapacity::Adjustable
                                                    : synth::EffectCapacity::Fixed;
    if (options.adjustableEffects || options.reverb.wet != 0.0f)
      reverb.emplace(options.reverb, synth::kSampleRate, capacity);

    for (auto &patch : score.instruments) {
      auto prepared = std::make_unique<PreparedPatch>(std::move(patch));
      if (prepared->sources > options.oscillatorLimit)
        throw std::invalid_argument("Music patch exceeds the oscillator budget");
      patches.push_back(std::move(prepared));
    }
    for (std::size_t trackIndex = 0; trackIndex < score.tracks.size(); ++trackIndex) {
      const auto &track = score.tracks[trackIndex];
      auto &channel = channels[trackIndex];
      const auto echo = trackIndex < options.delays.size() ? options.delays[trackIndex] : synth::DelaySettings{};
      if (options.adjustableEffects || echo.wet != 0)
        channel.delay.emplace(echo, synth::kSampleRate, capacity);
      if (trackIndex < options.automation.size()) {
        const auto &lane = options.automation[trackIndex];
        detail::validateAutomation(lane, musicLoopBeats(score));
        if (std::ranges::any_of(lane.parameters, [](const auto &entry) { return !entry.points.empty(); }))
          channel.parameters.emplace(lane, secondsPerBeat);
        if (!lane.gain.empty() || !lane.pan.empty()) {
          channel.gainCurve.emplace(detail::MixCurve{lane.gain, track.gain, secondsPerBeat});
          channel.panCurve.emplace(detail::MixCurve{lane.pan, track.pan, secondsPerBeat});
        }
      }
      const bool muted = trackIndex < options.muted.size() && options.muted[trackIndex];
      channel.setBase({track.gain, track.pan, muted}, 0);
      // Portamento can be enabled live, so retain the potential legato offsets.
      const auto offsets = detail::portamentoOffsets(track, secondsPerBeat, loopFrames);
      for (std::size_t i = 0; i < track.notes.size(); ++i) {
        const auto &note = track.notes[i];
        if (note.velocity == 0.0f) continue;
        const auto seed = options.deriveNoiseSeed
            ? deriveMusicSeed(options.seed, static_cast<std::uint32_t>(trackIndex), static_cast<std::uint32_t>(i))
            : 0u;
        events.push_back({note, detail::frames(note.beat * secondsPerBeat) % loopFrames,
                          detail::frames(note.duration * secondsPerBeat), trackIndex, offsets[i], seed});
      }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event &a, const Event &b) {
      return a.onset < b.onset;
    });
    for (std::size_t i = kMaxSimultaneousOnsets; i < events.size(); ++i) {
      if (events[i].onset == events[i - kMaxSimultaneousOnsets].onset) {
        throw std::invalid_argument("Too many simultaneous music note onsets");
      }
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
      case MixCommand::Kind::Base: out.setBase(cmd.mix, cmd.ramp); break;
      case MixCommand::Kind::Delay: out.delay->set(cmd.delay); break;
      case MixCommand::Kind::Reverb: reverb->set(cmd.reverb); break;
      }
      ++head;
    }
    read.store(head, std::memory_order_release);
  }

  bool enqueuePatch(std::size_t index, MusicInstrument instrument) {
    if (index >= patches.size()) return false;
    detail::validateInstrument(instrument);
    const auto tail = changeWrite.load(std::memory_order_relaxed);
    if (tail - changeRead.load(std::memory_order_acquire) == kPatchQueueSize) {
      dropped.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    auto patch = std::make_unique<PreparedPatch>(std::move(instrument));
    if (patch->sources > options.oscillatorLimit) return false;
    // Only the producer destroys retired patches and their vector storage.
    changes[tail % kPatchQueueSize] = {index, std::move(patch)};
    changeWrite.store(tail + 1, std::memory_order_release);
    return true;
  }

  void applyPatch() noexcept {
    const auto head = changeRead.load(std::memory_order_relaxed);
    if (fading || head == changeWrite.load(std::memory_order_acquire)) return;
    auto &change = changes[head % kPatchQueueSize];
    auto &patch = patches[change.index];
    patch.swap(change.patch);
    tailCount = 0;
    const auto slots = std::span(voices);
    std::size_t sources = 0;
    for (auto &slot : slots) slot.incoming = false;
    for (const auto &slot : slots)
      if (slot.voice.active() && score.tracks[slot.track].instrument != change.index) sources += slot.sources;
    for (auto &slot : slots) {
      if (!slot.voice.active() || score.tracks[slot.track].instrument != change.index) continue;
      auto &old = tails[tailCount++];
      old = slot;
      if (sources + patch->sources > options.oscillatorLimit) {
        slot.voice.stop();
        stolen.fetch_add(1, std::memory_order_relaxed);
        continue;
      }
      slot.trigger(*patch, *old.event, old.started);
      slot.voice.resume(old.voice, clock);
      slot.incoming = true;
      if (slot.voice.active()) sources += patch->sources;
    }
    // Old voices reference the retired patch until the last fade sample.
    if (tailCount) fading = kFadeFrames;
    else changeRead.store(head + 1, std::memory_order_release);
  }

  void start(const Event &event) noexcept {
    const auto patchId = score.tracks[event.track].instrument;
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
    available->trigger(patch, event, clock);
  }

  synth::StereoFrame next() noexcept {
    if (position == loopFrames) return {};
    while (nextEvent < events.size() && events[nextEvent].onset == position) {
      start(events[nextEvent++]);
    }
    const auto activeChannels = std::span(channels).first(score.tracks.size());
    for (auto &channel : activeChannels) {
      if (!channel.manual && channel.gainCurve) channel.followCurves(position);
      if (channel.parameters) {
        if (!position) channel.parameters->rewind();
        channel.modulation = channel.parameters->at(position);
      }
      channel.advance();
      channel.dry = {};
    }
    auto mix = [&](VoiceSlot &slot, float gain) {
      auto &channel = channels[slot.track];
      const auto sample = slot.voice.next(channel.parameters ? &channel.modulation : nullptr) * gain;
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
      const auto signal = channel.delay ? channel.delay->process(channel.dry) : channel.dry;
      bus.left += signal.left;
      bus.right += signal.right;
    }
    ++clock;
    if (++position == loopFrames && options.loop) {
      position = 0;
      nextEvent = 0;
    }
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
  if (!output.empty()) impl_->applyPatch();
  for (auto &frame : output) frame = impl_->next();
  impl_->rendered.store(static_cast<std::uint32_t>(impl_->position), std::memory_order_relaxed);
}

bool RealtimeMusic::setInstrument(std::size_t index, MusicInstrument instrument) {
  return impl_->enqueuePatch(index, std::move(instrument));
}

std::uint32_t RealtimeMusic::frame() const noexcept {
  return impl_->rendered.load(std::memory_order_relaxed);
}

bool RealtimeMusic::setTrackMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames) noexcept {
  return track < impl_->score.tracks.size() && validGain(mix.gain) &&
         mix.pan >= -1.0f && mix.pan <= 1.0f &&
         impl_->enqueue({.track = track, .mix = mix, .ramp = rampFrames});
}

bool RealtimeMusic::setTrackBaseMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames) noexcept {
  return track < impl_->score.tracks.size() && validGain(mix.gain) &&
         mix.pan >= -1.0f && mix.pan <= 1.0f &&
         impl_->enqueue({.kind = MixCommand::Kind::Base, .track = track, .mix = mix, .ramp = rampFrames});
}

bool RealtimeMusic::setTrackDelay(std::size_t track, synth::DelaySettings settings) noexcept {
  return impl_->options.adjustableEffects && track < impl_->score.tracks.size() &&
         synth::Delay::valid(settings) &&
         impl_->enqueue({.kind = MixCommand::Kind::Delay, .track = track, .delay = settings});
}

bool RealtimeMusic::setReverb(synth::ReverbSettings settings) noexcept {
  return impl_->options.adjustableEffects && synth::Reverb::valid(settings) &&
         impl_->enqueue({.kind = MixCommand::Kind::Reverb, .reverb = settings});
}

bool RealtimeMusic::crossfade(std::size_t outgoing, std::size_t incoming, float incomingGain,
                             std::uint32_t rampFrames) noexcept {
  const auto count = impl_->score.tracks.size();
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
