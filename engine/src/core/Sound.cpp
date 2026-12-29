#include "thengine/Sound.h"
#include "core/SoundImpl.h"
#include "vfs/AssetReadHelper.h"
#include "thengine/DebugLogger.h"
#include <SDL3/SDL.h>
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <vector>

#define STB_VORBIS_HEADER_ONLY
#include "audio/vendored/stb_vorbis.c"

namespace thengine {
namespace {

[[nodiscard]] bool hasExtensionIgnoreCase(const std::string &path,
                                          const char *ext) {
  const std::size_t extLen = std::char_traits<char>::length(ext);
  if (path.size() < extLen) {
    return false;
  }
  for (std::size_t i = 0; i < extLen; ++i) {
    const unsigned char a =
        static_cast<unsigned char>(path[path.size() - extLen + i]);
    const unsigned char b = static_cast<unsigned char>(ext[i]);
    if (std::tolower(a) != std::tolower(b)) {
      return false;
    }
  }
  return true;
}

} // namespace

Sound::Sound() : m_impl(std::make_unique<Impl>()) {
  SDL_zero(m_impl->spec);
}

Sound::~Sound() = default;

bool Sound::isValid() const noexcept {
  return m_impl && !m_impl->buffer.empty();
}

bool Sound::load(const std::string &path) {
  std::vector<uint8_t> fileBytes;
  std::string readErr;
  if (!vfs::detail::readAssetBytes(path, fileBytes, &readErr) || fileBytes.empty()) {
    LOG_ERROR() << "Failed to read sound asset: " << path << " (" << readErr << ")";
    return false;
  }

  if (hasExtensionIgnoreCase(path, ".ogg")) {
    int channels = 0;
    int sampleRate = 0;
    short *decoded = nullptr;
    const int samplesPerChannel = stb_vorbis_decode_memory(
        fileBytes.data(), static_cast<int>(fileBytes.size()),
        &channels, &sampleRate, &decoded);
    if (samplesPerChannel < 0 || !decoded || channels <= 0 ||
        sampleRate <= 0) {
      LOG_ERROR() << "stb_vorbis_decode_memory failed for: " << path
                  << " (code=" << samplesPerChannel << ")";
      if (decoded) {
        std::free(decoded);
      }
      return false;
    }

    const std::size_t byteCount = static_cast<std::size_t>(samplesPerChannel) *
                                  static_cast<std::size_t>(channels) *
                                  sizeof(short);
    const auto *bytes = reinterpret_cast<const std::uint8_t *>(decoded);
    m_impl->buffer.assign(bytes, bytes + byteCount);
    std::free(decoded);

    SDL_zero(m_impl->spec);
    m_impl->spec.format = SDL_AUDIO_S16LE;
    m_impl->spec.channels = static_cast<Uint8>(channels);
    m_impl->spec.freq = sampleRate;

    LOG_INFO() << "Loaded OGG: " << path << " (" << byteCount
               << " bytes PCM, channels=" << channels
               << ", freq=" << sampleRate << ")";
    return true;
  }

  SDL_IOStream *io = SDL_IOFromConstMem(fileBytes.data(), fileBytes.size());
  if (!io) {
    LOG_ERROR() << "SDL_IOFromConstMem failed for: " << path
                << ", error: " << SDL_GetError();
    return false;
  }

  Uint8 *audioBuf = nullptr;
  Uint32 audioLen = 0;

  if (!SDL_LoadWAV_IO(io, true, &m_impl->spec, &audioBuf, &audioLen)) {
    LOG_ERROR() << "SDL_LoadWAV_IO failed for: " << path
                << ", error: " << SDL_GetError();
    return false;
  }

  m_impl->buffer.assign(audioBuf, audioBuf + audioLen);
  SDL_free(audioBuf);

  LOG_INFO() << "Loaded WAV: " << path << " (" << audioLen
             << " bytes, spec: format=" << m_impl->spec.format
             << ", channels=" << static_cast<int>(m_impl->spec.channels)
             << ", freq=" << m_impl->spec.freq << ")";
  return true;
}

} // namespace thengine
