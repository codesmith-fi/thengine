#pragma once

#include "thengine/math/Vector3.h"

namespace thengine::p3d {

struct RigidBody3D;

struct ContactManifold3D {
    bool hit = false;
    Vector3 normal{0.0f, 1.0f, 0.0f}; // unit normal pointing from A to B
    float penetration = 0.0f;
    Vector3 contactPoint{0.0f, 0.0f, 0.0f};
};

/** Exact Sphere-Sphere overlap test. */
[[nodiscard]] ContactManifold3D testSphereSphere(const Vector3& posA, float radiusA,
                                                 const Vector3& posB, float radiusB) noexcept;

/**
 * Resolve a collision between rigid bodies A and B:
 * 1) Positional correction proportional to inverse mass (static bodies do not move).
 * 2) Impulse resolution using restitution = min(a.restitution, b.restitution).
 * Returns true if a contact was processed.
 */
bool resolveCollision(RigidBody3D& a, RigidBody3D& b, const ContactManifold3D& manifold) noexcept;

} // namespace thengine::p3d
