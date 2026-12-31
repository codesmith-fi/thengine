// The genes of a critter. Plain C++, no engine: Space Drifter can take this and
// Ecosystem as they are.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ottiaiset {

// Every critter has exactly these, each in [0, 1].
enum Gene : std::size_t {
    kSize,      // small .. big
    kSlender,   // body proportions: round .. long
    kMuscle,    // speed, paid for in energy
    kLegs,      // 0 to 4 pairs
    kJoints,    // 1 to 4 bones in a leg
    kLegLength, // short .. long
    kRhythm,    // slow, long steps .. quick, short ones
    kFins,      // tail and side fins
    kGills,     // 0 lungs .. 1 gills
    kSense,     // how far it sees
    kDiet,      // 0 plants .. 1 meat
    kFear,      // how early it runs from hunters
    kHabitat,   // where it likes to be: 0 land .. 1 water
    kFertility, // how full it must be before breeding
    kCare,      // share of its energy given to the young
    kWander,    // how often it changes course
    kHue,       // colour only; no effect, so it shows family and drift
    kGeneCount
};

inline constexpr std::array<const char*, kGeneCount> kGeneNames{
    "koko",       "pitkulaisuus", "lihakset",    "jalkaparit",    "nivelet",
    "jalan pituus", "askeltiheys", "evät",        "kidukset",      "aisti",
    "lihansyönti", "arkuus",       "vesihakuisuus", "lisääntymiskynnys", "hoiva",
    "vaeltelu",   "väri"};

using Genome = std::array<float, kGeneCount>;

// Small seeded generator, so a world can be replayed.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 1) : m_state(seed * 0x9E3779B97F4A7C15ull + 1) {}
    std::uint32_t next() {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 7;
        m_state ^= m_state << 17;
        return static_cast<std::uint32_t>(m_state >> 16);
    }
    float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * unit(); }
    float normal() { // close enough to a bell curve
        return (unit() + unit() + unit() + unit() - 2.0f) * 1.732f;
    }

private:
    std::uint64_t m_state;
};

// Copying mistakes: many small ones, now and then a jump.
inline void mutate(Genome& g, Rng& rng, std::uint32_t* changed = nullptr) {
    if (changed) *changed = 0;
    for (std::size_t i = 0; i < kGeneCount; ++i) {
        const float before = g[i];
        if (rng.unit() < 0.004f) g[i] = rng.unit();
        else if (rng.unit() < 0.5f) g[i] += rng.normal() * 0.045f;
        g[i] = std::clamp(g[i], 0.0f, 1.0f);
        if (changed && g[i] != before) *changed |= 1u << i;
    }
}

// Each gene from one parent or the other.
inline Genome crossover(const Genome& a, const Genome& b, Rng& rng, std::uint32_t* fromB = nullptr) {
    Genome child{};
    const std::uint32_t bits = rng.next();
    if (fromB) *fromB = ~bits & ((1u << kGeneCount) - 1);
    for (std::size_t i = 0; i < kGeneCount; ++i) child[i] = (bits >> i) & 1u ? a[i] : b[i];
    return child;
}

// Mean difference per gene, colour included: relatives are close.
inline float distance(const Genome& a, const Genome& b) {
    float sum = 0.0f;
    for (std::size_t i = 0; i < kGeneCount; ++i) sum += std::abs(a[i] - b[i]);
    return sum / static_cast<float>(kGeneCount);
}

} // namespace ottiaiset
