#pragma once

#include "thengine/graphics/BlendMode.h"

namespace thengine {

struct PointLight {
    float position[2];
    float radius;
    float intensity;
    float color[4];
};

} // namespace thengine
