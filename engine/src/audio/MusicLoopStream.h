#pragma once

#include <SDL3/SDL_audio.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace thengine::audio {

// AudioManager owns this stream. SDL serializes callbacks with stream destruction.
class MusicLoopStream {
public:
  ~MusicLoopStream() { unbind(); }
  bool play(SDL_AudioDeviceID device, std::vector<std::int16_t> stereo, bool loop = true) noexcept;
  void stop() noexcept;
  bool bind(SDL_AudioDeviceID device) noexcept;
  void unbind() noexcept;
  void setVolume(int volume) noexcept;
  [[nodiscard]] std::uint32_t frame() const noexcept { return m_frame.load(std::memory_order_relaxed); }
  [[nodiscard]] int volume() const noexcept { return m_volume; }

private:
  static void SDLCALL feed(void *userdata, SDL_AudioStream *stream,
                           int additional, int total) noexcept;

  SDL_AudioStream *m_stream = nullptr;
  std::vector<std::int16_t> m_stereo;
  std::size_t m_cursor = 0;
  std::atomic<std::uint32_t> m_frame{0};
  bool m_loop = true;
  int m_volume = 100;
};

} // namespace thengine::audio
