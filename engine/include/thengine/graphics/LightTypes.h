#pragma once

namespace thengine {

enum class BlendMode {
    None,                  // Replace / opaque write (no blending)
    Alpha,                 // Standard translucent (SRC_ALPHA, ONE_MINUS_SRC_ALPHA)
    Additive,              // Alpha-weighted additive (SRC_ALPHA, ONE)
    Multiplicative,        // Modulate destination (DST_COLOR, ZERO)
    AdditivePremultiplied, // Linear HDR energy-conserving glow (ONE, ONE)
    SoftAdditive           // Highlight-preserving screen/HDR glow (ONE, ONE_MINUS_SRC_COLOR)
};

struct PointLight {
    float position[2];
    float radius;
    float intensity;
    float color[4];
};

} // namespace thengine
