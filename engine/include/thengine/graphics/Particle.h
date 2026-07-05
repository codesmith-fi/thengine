#pragma once
#include "thengine/primitives/Vector2.h"
#include "thengine/primitives/Color.h"

namespace thengine {

struct Particle {
    Vector2 position = {0.0f, 0.0f};
    Vector2 velocity = {0.0f, 0.0f};
    Color color = {255, 255, 255, 255};
    float scale = 1.0f;
    float lifetime = 0.0f;
    float maxLifetime = 0.0f;
    bool isAlive = false;
    float renderOffsetX = 0.0f;
    float renderOffsetY = 0.0f;
    float height = 12.0f;
};

} // namespace thengine
