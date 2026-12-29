#pragma once
#include "thengine/math/Vector3.h"
#include <span>

namespace thengine::animation {

struct IKOptions {
    Vector3 pole{0, 1, 0}; // Preferred bend direction, in the same frame as the points.
    float weight = 1;
    std::span<const float> maxBend{}; // Radians from straight per interior joint.
    int iterations = 16;
    float tolerance = 0.001f;
};

// Separate input and output buffers, one point per joint including both ends.
// Return final distance to target after blending. No per-frame allocation.
float solveTwoBone(std::span<const Vector3> base, Vector3 target,
                   std::span<Vector3> out, IKOptions options = {});
float solveFabrik(std::span<const Vector3> base, Vector3 target,
                  std::span<Vector3> out, IKOptions options = {});

} // namespace thengine::animation
