// What the genes build: a body with legs and fins, its weight, and how well it
// swims, walks and crawls. Plain C++, no engine.
#pragma once

#include "Genome.h"

namespace ottiaiset {

enum class Gait : std::uint8_t { Swim, Walk, Crawl };

struct Body {
    int legPairs = 0;
    int bones = 1;          // per leg
    float legLength = 0.0f; // in body radii
    float length = 1.0f;    // half length and half width, in body radii
    float width = 1.0f;
    float mass = 1.0f;
    float cadence = 1.0f;   // how quick the steps are; 1 is an ordinary pace
    float step = 1.0f;      // ground covered by one step, in body radii
    float swim = 0.0f;      // speed factors in the two elements
    float walk = 0.0f;
    float crawl = 0.0f;
    float upkeep = 0.0f;    // energy per second for just being
    float effort = 0.0f;    // energy per second at an ordinary pace, on land
};

inline Body buildBody(const Genome& g) {
    Body b;
    b.legPairs = std::min(4, static_cast<int>(g[kLegs] * 5.0f));
    b.bones = 1 + std::min(3, static_cast<int>(g[kJoints] * 4.0f));
    b.legLength = b.legPairs > 0 ? 0.4f + 1.6f * g[kLegLength] : 0.0f;
    const float slender = g[kSlender];
    b.length = 0.85f + 0.75f * slender;
    b.width = 0.8f - 0.35f * slender;
    const float size = 0.4f + g[kSize];
    const float limbs = static_cast<float>(2 * b.legPairs) * b.legLength;
    b.mass = size * size * (1.0f + 0.05f * limbs);
    b.cadence = 0.5f + 1.5f * g[kRhythm];

    // Walking: longer legs stride further. A long leg is a slow pendulum, so
    // hurrying it (or dawdling with a short one) wastes the step.
    if (b.legPairs > 0) {
        static constexpr float kStance[5] = {0.0f, 0.7f, 1.0f, 1.08f, 1.05f}; // balance by pairs
        static constexpr float kBend[5] = {0.0f, 0.75f, 1.0f, 1.07f, 1.1f};   // reach by bones
        const float natural = 1.25f / std::sqrt(b.legLength);
        const float fit = 1.0f / (1.0f + 1.2f * (b.cadence - natural) * (b.cadence - natural));
        const float carried = std::min(1.0f, 0.55f + 0.2f * static_cast<float>(b.legPairs) / (b.mass * b.legLength));
        b.walk = 0.75f * std::sqrt(b.legLength) * std::sqrt(b.cadence) * fit * carried *
                 kStance[b.legPairs] * kBend[b.bones];
        b.step = 0.35f + 0.55f * b.legLength / std::sqrt(b.cadence);
    } else {
        b.step = 0.6f + 0.6f * slender;
    }
    // Crawling on the belly: long thin bodies wriggle well, legs are not needed.
    b.crawl = 0.18f + 0.42f * slender * slender;
    // Fins get in the way on land; legs drag in the water.
    const float land = 1.0f - 0.7f * g[kFins] * g[kFins];
    b.walk *= land;
    b.crawl *= land;
    b.swim = (0.2f + 0.7f * g[kFins] * g[kFins] + 0.15f * slender) / (1.0f + 0.05f * limbs);

    // Every bone and every eye costs something to keep.
    b.upkeep = 0.25f + 1.4f * g[kSize] * g[kSize] + 0.5f * g[kSense] +
               0.025f * static_cast<float>(2 * b.legPairs * b.bones) + 0.05f * limbs * size + 0.25f * g[kFins];
    b.effort = 4.0f * g[kMuscle] * g[kMuscle] * g[kMuscle] * b.mass * (0.6f + 0.4f * b.cadence * b.cadence);
    return b;
}

// How it gets along in this element, and how fast that is.
inline Gait gaitIn(const Body& b, bool water) {
    if (water) return Gait::Swim;
    return b.walk > b.crawl ? Gait::Walk : Gait::Crawl;
}
inline float paceFactor(const Body& b, bool water) { return water ? b.swim : std::max(b.walk, b.crawl); }

} // namespace ottiaiset
