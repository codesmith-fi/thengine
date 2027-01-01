#include "thengine/audio/RealtimeMusic.h"

#include "audio/MusicVoice.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <stdexcept>
#include <utility>

namespace thengine::audio {
namespace {

constexpr std::size_t kMaxVoices = 16;
constexpr std::size_t kMaxTracks = 32;
constexpr std::uint32_t kQueueSize = 64;
constexpr std::size_t kMaxSimultaneousOnsets = 32;
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

bool validGain(float gain) noexcept { return gain >= 0.0f && gain <= 1.0f; }

struct MixCommand {
  std::size_t track;
  MusicTrackMix mix;
  std::uint32_t ramp;
  std::size_t incoming = kMaxTracks;
};

struct Channel {
  float left = 0;
  float right = 0;
  float targetLeft = 0;
  float targetRight = 0;
  std::uint32_t remaining = 0;
  float pan = 0;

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
  MusicPitchStepper stepper;
  synth::VoiceFilter filter;
  std::size_t sources;
  bool filtered;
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
  std::size_t track = 0;
  std::size_t sources = 0;
  std::uint64_t started = 0;
};

} // namespace

struct RealtimeMusic::Impl {
  MusicSequence score;
  RealtimeMusicOptions options;
  std::vector<Event> events;
  std::vector<PreparedPatch> patches;
  std::array<Channel, kMaxTracks> channels{};
  std::array<VoiceSlot, kMaxVoices> voices{};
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
      : score(std::move(sequence)), options(settings) {
    if (options.trackCapacity < 1 || options.trackCapacity > kMaxTracks ||
        score.tracks.size() > options.trackCapacity || score.instruments.size() > 16 ||
        options.voiceLimit < 1 || options.voiceLimit > kMaxVoices ||
        options.oscillatorLimit < 1 || options.oscillatorLimit > 32) {
      throw std::invalid_argument("Invalid real-time music capacity");
    }
    const double secondsPerBeat = 60.0 / score.bpm;
    detail::validate(score, {}, secondsPerBeat);
    loopFrames = detail::frames(musicLoopBeats(score) * secondsPerBeat);
    if (options.reverb.wet != 0.0f) reverb.emplace(options.reverb);

    for (const auto &patch : score.instruments) {
      const auto count = patch.oscillators ? 1u + patch.oscillators->bEnabled : patch.partials.size();
      if (count > options.oscillatorLimit) {
        throw std::invalid_argument("Music patch exceeds the oscillator budget");
      }
      patches.push_back({MusicPitchStepper(patch.pitchSequencer), synth::VoiceFilter(patch.filter),
                         count, detail::filterEnabled(patch.filter)});
    }
    for (std::size_t trackIndex = 0; trackIndex < score.tracks.size(); ++trackIndex) {
      const auto &track = score.tracks[trackIndex];
      channels[trackIndex].set({track.gain, track.pan}, 0);
      const auto offsets = score.instruments[track.instrument].portamento.enabled
          ? detail::portamentoOffsets(track, secondsPerBeat, loopFrames) : std::vector<float>{};
      for (std::size_t i = 0; i < track.notes.size(); ++i) {
        const auto &note = track.notes[i];
        if (note.velocity == 0.0f) continue;
        events.push_back({note, detail::frames(note.beat * secondsPerBeat) % loopFrames,
                          detail::frames(note.duration * secondsPerBeat), trackIndex,
                          offsets.empty() ? 0.0f : offsets[i], deriveMusicSeed(options.seed, static_cast<std::uint32_t>(trackIndex),
                                          static_cast<std::uint32_t>(i))});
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
      if (cmd.incoming == kMaxTracks) {
        out.set(cmd.mix, cmd.ramp);
      } else {
        auto &in = channels[cmd.incoming];
        out.set({0, out.pan, true}, cmd.ramp);
        in.set({cmd.mix.gain, in.pan}, cmd.ramp);
      }
      ++head;
    }
    read.store(head, std::memory_order_release);
  }

  void start(const Event &event) noexcept {
    const auto patchId = score.tracks[event.track].instrument;
    const auto &patch = patches[patchId];
    const auto slots = std::span(voices).first(options.voiceLimit);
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
    available->track = event.track;
    available->sources = patch.sources;
    available->started = clock;
    available->voice.start(event.note, score.instruments[patchId], patch.filter, patch.stepper,
                           event.gate, clock, event.glide, event.seed, patch.filtered);
  }

  synth::StereoFrame next() noexcept {
    while (nextEvent < events.size() && events[nextEvent].onset == position) {
      start(events[nextEvent++]);
    }
    for (auto &channel : std::span(channels).first(score.tracks.size())) channel.advance();
    synth::StereoFrame bus{};
    for (auto &slot : std::span(voices).first(options.voiceLimit)) {
      if (!slot.voice.active()) continue;
      const auto sample = slot.voice.next();
      bus.left += sample * channels[slot.track].left;
      bus.right += sample * channels[slot.track].right;
    }
    ++clock;
    if (++position == loopFrames) {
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
    : impl_(std::make_unique<Impl>(std::move(sequence), options)) {}

RealtimeMusic::~RealtimeMusic() = default;

void RealtimeMusic::render(std::span<synth::StereoFrame> output) noexcept {
  impl_->applyCommands();
  for (auto &frame : output) frame = impl_->next();
}

bool RealtimeMusic::setTrackMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames) noexcept {
  return track < impl_->score.tracks.size() && validGain(mix.gain) &&
         mix.pan >= -1.0f && mix.pan <= 1.0f && impl_->enqueue({track, mix, rampFrames});
}

bool RealtimeMusic::crossfade(std::size_t outgoing, std::size_t incoming, float incomingGain,
                             std::uint32_t rampFrames) noexcept {
  const auto count = impl_->score.tracks.size();
  return outgoing != incoming && outgoing < count && incoming < count && validGain(incomingGain) &&
         impl_->enqueue({outgoing, {incomingGain}, rampFrames, incoming});
}

RealtimeMusicStats RealtimeMusic::stats() const noexcept {
  return {impl_->stolen.load(std::memory_order_relaxed), impl_->dropped.load(std::memory_order_relaxed)};
}

} // namespace thengine::audio
