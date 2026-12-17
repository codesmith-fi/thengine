#pragma once

#include "thengine/math/Vector3.h"

namespace thengine::g3d {

/**
 * 3D vertex format for procedural geometry and shader-based shading.
 * - position: mesh-space vertex position
 * - normal:   unit surface normal
 * - localPos: object-space coordinates for seamless 3D procedural noise / FBM
 * - r,g,b,a:  linear vertex color tint [0, 1]
 */
struct Vertex3D {
    Vector3 position{0.0f, 0.0f, 0.0f};
    Vector3 normal{0.0f, 1.0f, 0.0f};
    Vector3 localPos{0.0f, 0.0f, 0.0f};
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

static_assert(sizeof(Vertex3D) == 13 * sizeof(float),
              "Vertex3D must be tightly packed (13 floats)");

} // namespace thengine::g3d
