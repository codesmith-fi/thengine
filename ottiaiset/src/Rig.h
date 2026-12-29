// The skeleton the genes build, and how it moves. One set of bones fits every
// critter: unused ones are shrunk to nothing. No drawing here.
//
// Body space: x forward, y up, z right; one unit is the critter's radius.
#pragma once

#include "Body.h"

#include "thengine/animation/SkinnedModel.h"

#include <array>

namespace ottiaiset {

inline constexpr int kRings = 11; // spine bones, tail to nose
inline constexpr int kMaxLegs = 8, kMaxSegments = 4;

enum Bone : int {
    kSpine = 0,
    kTailFin = kSpine + kRings,
    kSideFin,            // left, right
    kEye = kSideFin + 2, // left, right
    kJaw = kEye + 2,
    kGill = kJaw + 2,
    kLegBone = kGill + 2, // kMaxSegments for each leg
    kBoneCount = kLegBone + kMaxLegs * kMaxSegments
};
static_assert(kBoneCount < static_cast<int>(thengine::animation::MaxBones));

struct Joint {
    float x, y, z;
};

// A leg as solved: hip first, foot last.
struct Leg {
    std::array<Joint, kMaxSegments + 1> joint{};
    int segments = 0;
    int side = 1; // -1 left, 1 right
    bool planted = false;
};

struct Skeleton {
    thengine::animation::BonePalette bones{};
    std::array<Leg, kMaxLegs> legs{};
    int legCount = 0;
    float height = 0.0f; // of the spine above the ground
};

// `stride` is the gait phase of the simulation: pi for each step taken.
void pose(const Genome& genes, const Body& body, Gait gait, float stride, Skeleton& out);

} // namespace ottiaiset
