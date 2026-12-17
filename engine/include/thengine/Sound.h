#pragma once
#include <memory>
#include <string>

namespace thengine {

class AudioSystem;

class Sound {
    friend class AudioSystem;

public:
    Sound();
    ~Sound();

    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;
    Sound(Sound&&) = delete;
    Sound& operator=(Sound&&) = delete;

    bool load(const std::string& path);
    [[nodiscard]] bool isValid() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
