#pragma once

#include <algorithm>
#include <cstdint>

namespace thengine {

struct Color {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;

    constexpr Color() : r(255), g(255), b(255), a(255) {}
    constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}

    static constexpr Color fromFloats(float rf, float gf, float bf, float af = 1.0f) {
        return Color(
            static_cast<uint8_t>(std::clamp(rf, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<uint8_t>(std::clamp(gf, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<uint8_t>(std::clamp(bf, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<uint8_t>(std::clamp(af, 0.0f, 1.0f) * 255.0f + 0.5f)
        );
    }

    [[nodiscard]] constexpr Color withAlpha(float alphaFactor) const {
        return Color(r, g, b, static_cast<uint8_t>(std::clamp(static_cast<float>(a) * alphaFactor, 0.0f, 255.0f) + 0.5f));
    }
};

} // namespace thengine
