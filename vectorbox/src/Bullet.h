#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"

/** Lightweight projectile for the vectorbox aquarium ship. */
struct Bullet {
  thengine::Vector2 position;
  thengine::Vector2 velocity;
  float age = 0.0f;
  float lifetime = 1.75f;
  bool alive = true;

  [[nodiscard]] bool expired() const { return age >= lifetime || !alive; }
};

/** Short bloom spark spawned on bullet impact. */
struct SparkLinelet {
  thengine::Vector2 position;
  thengine::Vector2 velocity;
  float age = 0.0f;
  float lifetime = 0.28f;
  thengine::Color color{255, 240, 200, 255};

  [[nodiscard]] bool expired() const { return age >= lifetime; }
};
