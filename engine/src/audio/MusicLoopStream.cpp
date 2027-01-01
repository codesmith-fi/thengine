#include "audio/MusicLoopStream.h"

#include "thengine/audio/Synth.h"

#include <algorithm>
#include <array>
#include <utility>

namespace thengine::audio {

bool MusicLoopStream::play(SDL_AudioDeviceID device,
                           std::vector<std::int16_t> stereo, bool loop) noexcept {
  if (device == 0 || stereo.empty() || stereo.size() % 2 != 0) return false;
  unbind();
  m_stereo = std::move(stereo);
  m_loop = loop;
  m_frame.store(0, std::memory_order_relaxed);
  m_cursor = 0;
  if (bind(device)) return true;
  stop();
  return false;
}

bool MusicLoopStream::bind(SDL_AudioDeviceID device) noexcept {
  if (m_stereo.empty() || m_stream) return true;
  const SDL_AudioSpec format{SDL_AUDIO_S16, 2, synth::kSampleRate};
  m_stream = SDL_CreateAudioStream(&format, nullptr);
  if (!m_stream) return false;
  SDL_SetAudioStreamGain(m_stream, m_volume / 100.0f);
  if (SDL_SetAudioStreamGetCallback(m_stream, feed, this) &&
      SDL_BindAudioStream(device, m_stream)) return true;
  unbind();
  return false;
}

void MusicLoopStream::unbind() noexcept {
  if (!m_stream) return;
  SDL_SetAudioStreamGetCallback(m_stream, nullptr, nullptr);
  SDL_DestroyAudioStream(m_stream);
  m_stream = nullptr;
}

void MusicLoopStream::stop() noexcept {
  unbind();
  m_stereo = std::vector<std::int16_t>{};
  m_frame.store(0, std::memory_order_relaxed);
  m_cursor = 0;
}

void MusicLoopStream::setVolume(int volume) noexcept {
  m_volume = std::clamp(volume, 0, 100);
  if (m_stream) SDL_SetAudioStreamGain(m_stream, m_volume / 100.0f);
}

void SDLCALL MusicLoopStream::feed(void *userdata, SDL_AudioStream *stream,
                                  int additional, int) noexcept {
  if (additional <= 0) return;
  auto &self = *static_cast<MusicLoopStream *>(userdata);

  constexpr std::size_t bytesPerFrame = 2 * sizeof(std::int16_t);
  std::size_t remaining = (static_cast<std::size_t>(additional) + bytesPerFrame - 1) /
                         bytesPerFrame * 2;
  std::array<std::int16_t, 4096> chunk;
  while (remaining > 0) {
    auto count = std::min(remaining, chunk.size());
    if (!self.m_loop) {
      count = std::min(count, self.m_stereo.size() - self.m_cursor);
      if (count == 0) return;
    }
    std::size_t cursor = self.m_cursor;
    std::size_t written = 0;
    while (written < count) {
      const auto length = std::min(count - written, self.m_stereo.size() - cursor);
      std::copy_n(self.m_stereo.data() + cursor, length, chunk.data() + written);
      written += length;
      cursor += length;
      if (self.m_loop && cursor == self.m_stereo.size()) cursor = 0;
    }
    if (!SDL_PutAudioStreamData(stream, chunk.data(),
                                static_cast<int>(count * sizeof(std::int16_t)))) return;
    self.m_cursor = cursor;
    self.m_frame.store(static_cast<std::uint32_t>(cursor / 2), std::memory_order_relaxed);
    if (!self.m_loop && cursor == self.m_stereo.size()) {
      SDL_FlushAudioStream(stream);
      return;
    }
    remaining -= count;
  }
}

} // namespace thengine::audio
