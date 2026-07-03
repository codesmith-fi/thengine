#include "thengine/Sound.h"
#include "thengine/DebugLogger.h"
#include <SDL3/SDL.h>

namespace thengine {

Sound::Sound() {
    SDL_zero(m_spec);
}

Sound::~Sound() {
    // std::vector cleans up automatically
}

bool Sound::load(const std::string& path) {
    Uint8* audioBuf = nullptr;
    Uint32 audioLen = 0;

    if (!SDL_LoadWAV(path.c_str(), &m_spec, &audioBuf, &audioLen)) {
        LOG_ERROR() << "SDL_LoadWAV failed for: " << path << ", error: " << SDL_GetError();
        return false;
    }

    m_buffer.assign(audioBuf, audioBuf + audioLen);
    SDL_free(audioBuf);

    LOG_INFO() << "Loaded WAV: " << path << " (" << audioLen << " bytes, spec: format=" 
               << m_spec.format << ", channels=" << (int)m_spec.channels << ", freq=" << m_spec.freq << ")";
    return true;
}

} // namespace thengine
