#include "thengine/physics/PhysicsBody2D.h"

#include "thengine/math/Math.h"

#include <algorithm>
#include <cmath>

namespace thengine {
namespace {

/** Soft linear speed cap (px/s); rescale when exceeded. */
constexpr float kMaxLinearSpeed = 1500.0f;
/** Emergency per-component runaway; NaN / |v_i| beyond this zeros motion. */
constexpr float kMaxVelocityComponent = 5000.0f;
/** Soft angular speed cap (rad/s). */
constexpr float kMaxAngularSpeed = 30.0f;

bool isFiniteVec(const Vector2 &v) noexcept {
  return std::isfinite(v.x) && std::isfinite(v.y);
}

} // namespace

void PhysicsBody2D::integrate(float dt) {
  if (inverseMass <= 0.0f) {
    force.x = 0.0f;
    force.y = 0.0f;
    return;
  }

  const Vector2 prevPos = position;

  velocity += force * (inverseMass * dt);
  position += velocity * dt;
  rotation += angularVelocity * dt;

  // Box2D-style medium damping (stable for variable dt).
  velocity *= 1.0f / (1.0f + linearDamping * dt);
  angularVelocity *= 1.0f / (1.0f + angularDamping * dt);

  force.x = 0.0f;
  force.y = 0.0f;

  // Soft angular clamp.
  if (std::isfinite(angularVelocity)) {
    angularVelocity =
        std::clamp(angularVelocity, -kMaxAngularSpeed, kMaxAngularSpeed);
  }

  // Soft linear speed cap — rescale direction, keep under 1500 px/s.
  if (isFiniteVec(velocity)) {
    const float speedSq =
        velocity.x * velocity.x + velocity.y * velocity.y;
    const float maxSq = kMaxLinearSpeed * kMaxLinearSpeed;
    if (speedSq > maxSq) {
      const float scale = kMaxLinearSpeed / std::sqrt(speedSq);
      velocity.x *= scale;
      velocity.y *= scale;
    }
  }

  // Wrap rotation into (-2π, 2π); keep finite.
  if (std::isfinite(rotation)) {
    rotation = std::fmod(rotation, math::TWO_PI);
  } else {
    rotation = 0.0f;
  }

  // NaN / runaway guard — zero motion; restore last finite position if needed.
  const bool badPos = !isFiniteVec(position);
  const bool badVel =
      !isFiniteVec(velocity) ||
      std::fabs(velocity.x) > kMaxVelocityComponent ||
      std::fabs(velocity.y) > kMaxVelocityComponent;
  if (badPos || badVel) {
    if (badPos) {
      position = isFiniteVec(prevPos) ? prevPos : Vector2(0.0f, 0.0f);
    }
    velocity = Vector2(0.0f, 0.0f);
    force = Vector2(0.0f, 0.0f);
    if (!std::isfinite(angularVelocity)) {
      angularVelocity = 0.0f;
    }
  }
}

void PhysicsBody2D::applyImpulse(const Vector2 &impulse) {
  if (inverseMass <= 0.0f) {
    return;
  }
  velocity += impulse * inverseMass;
}

void PhysicsBody2D::setMass(float mass_) {
  mass = mass_;
  inverseMass = (mass_ > 0.0f) ? (1.0f / mass_) : 0.0f;
}

void PhysicsBody2D::clearSubmerged() noexcept {
  submergedParticleCount = 0;
  submergedCenterSum = Vector2(0.0f, 0.0f);
}

void PhysicsBody2D::applyFluidBuoyancy(float dt, float gravityY,
                                       float particleArea,
                                       float buoyancyPerParticle) {
  if (inverseMass <= 0.0f || submergedParticleCount <= 0) {
    clearSubmerged();
    return;
  }

  const float safeArea = std::max(area, 1.0e-3f);
  const float safeParticleArea = std::max(particleArea, 1.0e-6f);
  const float capacity = safeArea / safeParticleArea;
  const float submergedFraction = std::min(
      1.0f, static_cast<float>(submergedParticleCount) / std::max(capacity, 1.0e-3f));

  // Archimedes: upward force opposite +Y-down gravity; soft-cap at 1.5× weight.
  const float weight = mass * std::fabs(gravityY);
  float buoyancy =
      static_cast<float>(submergedParticleCount) * buoyancyPerParticle;
  buoyancy = std::min(buoyancy, weight * 1.5f);

  // +Y down: buoyancy decreases downward velocity.
  if (mass > 0.0f && dt > 0.0f && buoyancy > 0.0f) {
    velocity.y -= (buoyancy * inverseMass) * dt;
  }

  // Viscous drag — stronger on spin so bodies settle calmly in the fluid.
  const float drag = 0.05f * submergedFraction;
  const float linearKeep = 1.0f - drag;
  const float angularKeep = 1.0f - drag * 2.0f;
  velocity *= linearKeep;
  angularVelocity *= angularKeep;

  clearSubmerged();
}

} // namespace thengine
