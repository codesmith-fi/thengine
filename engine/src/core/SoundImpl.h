#pragma once

#include "thengine/Sound.h"
#include <SDL3/SDL_audio.h>
#include <cstdint>
#include <vector>

namespace thengine {

struct Sound::Impl {
    std::vector<std::uint8_t> buffer;
    SDL_AudioSpec spec{};
};

} // namespace thengine
