#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <SDL3/SDL_audio.h>

namespace thengine {

class Sound {
public:
    Sound();
    ~Sound();

    bool load(const std::string& path);

    const std::vector<std::uint8_t>& getBuffer() const { return m_buffer; }
    const SDL_AudioSpec& getSpec() const { return m_spec; }

private:
    std::vector<std::uint8_t> m_buffer;
    SDL_AudioSpec m_spec;
};

} // namespace thengine
