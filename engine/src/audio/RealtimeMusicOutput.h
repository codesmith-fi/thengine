#pragma once

#include "thengine/audio/LiveInstrument.h"
#include "thengine/audio/RealtimeMusic.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <concepts>
#include <utility>

namespace thengine::audio::detail {

// The synth runs at a fixed rate even when SDL switches output formats.
template <class Player> class DeviceOutput {
public:
  DeviceOutput() = default;
  DeviceOutput(MusicSequence score, RealtimeMusicOptions options)
    requires std::same_as<Player, RealtimeMusic>
      : player(std::move(score), std::move(options)) {}

  void mix(float *buffer, int count, int channels, int rate, float gain) noexcept {
    if (channels <= 0 || count < channels || rate < 8000 || rate > 192000) return;
    const auto started = std::chrono::steady_clock::now();
    if (rate_ == 0) {
      previous_ = pull();
      next_ = pull();
    } else if (rate != rate_) {
      phase_ = phase_ * rate / rate_;
    }
    rate_ = rate;
    for (int i = 0; i <= count - channels; i += channels) {
      const auto fraction = static_cast<float>(phase_) / rate;
      const float left = std::lerp(previous_.left, next_.left, fraction) * gain;
      const float right = std::lerp(previous_.right, next_.right, fraction) * gain;
      if (gain != 0.0f) {
        if (channels == 1) {
          buffer[i] = std::clamp(buffer[i] + (left + right) * 0.5f, -1.0f, 1.0f);
        } else {
          buffer[i] = std::clamp(buffer[i] + left, -1.0f, 1.0f);
          buffer[i + 1] = std::clamp(buffer[i + 1] + right, -1.0f, 1.0f);
        }
      }
      phase_ += synth::kSampleRate;
      while (phase_ >= rate) {
        phase_ -= rate;
        previous_ = next_;
        next_ = pull();
      }
    }
    const auto budget = std::chrono::duration<double>(static_cast<double>(count / channels) / rate);
    if (std::chrono::steady_clock::now() - started > budget) {
      overruns.fetch_add(1, std::memory_order_relaxed);
    }
  }

  Player player;
  std::atomic<std::uint32_t> overruns{0};

private:
  synth::StereoFrame pull() noexcept {
    if (cursor_ == block_.size()) {
      player.render(block_);
      cursor_ = 0;
    }
    return block_[cursor_++];
  }

  std::array<synth::StereoFrame, 64> block_{};
  std::size_t cursor_ = block_.size();
  synth::StereoFrame previous_{};
  synth::StereoFrame next_{};
  std::int64_t phase_ = 0;
  int rate_ = 0;
};

using RealtimeMusicOutput = DeviceOutput<RealtimeMusic>;
using LiveInstrumentOutput = DeviceOutput<LiveInstrument>;

} // namespace thengine::audio::detail
