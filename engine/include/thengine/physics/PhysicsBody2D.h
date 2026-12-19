#pragma once

#include "thengine/primitives/Vector2.h"

namespace thengine {

struct PhysicsBody2D {
  Vector2 position;
  Vector2 velocity;
  Vector2 force;
  float mass = 1.0f;
  float inverseMass = 1.0f;
  float rotation = 0.0f;
  float angularVelocity = 0.0f;
  float restitution = 0.85f;
  float staticFriction = 0.5f;
  float dynamicFriction = 0.3f;
  float linearDamping = 0.05f;
  float angularDamping = 0.05f;

  /**
   * Shape area estimate for submergedFraction (πr² / width×height).
   * Used with particle fluid Archimedes buoyancy; set by the owner.
   */
  float area = 1.0f;

  /**
   * Fluid contact accumulators — filled during ParticleFluid2D obstacle
   * collision (one-way; no per-particle impulse). Cleared after
   * applyFluidBuoyancy each step.
   */
  int submergedParticleCount = 0;
  Vector2 submergedCenterSum;

  /**
   * Legacy game-specific destructibility fields (Frozen API — kept for
   * backward compatibility with existing games; new games should store
   * health/tier in a game-side component outside PhysicsBody2D).
   */
  float health = 100.0f;
  float maxHealth = 100.0f;
  /** Fragment generation: 0 = large … maxTier then particle death. */
  int tier = 0;
  static constexpr int maxTier = 2;

  PhysicsBody2D() = default;

  PhysicsBody2D(Vector2 pos, float mass_)
      : position(pos), mass(mass_),
        inverseMass(mass_ > 0.0f ? 1.0f / mass_ : 0.0f) {}

  /**
   * Euler: v += (F/m)*dt, x += v*dt; apply linear/angular damping; clear force.
   * Static (inverseMass=0) skips integration.
   * Soft clamps: |ω| ≤ 30 rad/s; |v| ≤ 1500 px/s (rescale).
   * Rotation wrapped with fmod(..., 2π) and kept finite.
   * Emergency: NaN position → restore previous; |vx|/|vy| > 5000 or NaN vel →
   * zero velocity and forces.
   */
  void integrate(float dt);

  /** Instantaneous change in velocity: v += impulse * inverseMass. */
  void applyImpulse(const Vector2 &impulse);

  /** mass <= 0 → static (inverseMass = 0); else inverseMass = 1/mass. */
  void setMass(float mass_);

  /** Zero fluid-contact accumulators for the next fluid step. */
  void clearSubmerged() noexcept;

  /**
   * Archimedes buoyancy + viscous drag from submergedParticleCount.
   * Call after fluid obstacle collision has filled the counters.
   * gravityY: +Y down (same as ParticleFluid2D / arena gravity.y).
   * particleArea: π * fluidRadius².
   * buoyancyPerParticle: force per contacting particle (tune ~8 at g≈220).
   * Cap: buoyancy ≤ mass * |gravityY| * 1.5. Static bodies skipped.
   * Resets submerged counters when done.
   */
  void applyFluidBuoyancy(float dt, float gravityY, float particleArea,
                          float buoyancyPerParticle);
};

} // namespace thengine
