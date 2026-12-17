#include "thengine/physics3d/Collision3D.h"
#include "thengine/physics3d/RigidBody3D.h"

#include <algorithm>
#include <cmath>

namespace thengine::p3d {

ContactManifold3D testSphereSphere(const Vector3& posA, float radiusA,
                                   const Vector3& posB, float radiusB) noexcept {
    ContactManifold3D m;
    const float radSum = std::max(0.0f, radiusA) + std::max(0.0f, radiusB);
    const Vector3 diff = posB - posA;
    const float distSq = diff.lengthSquared();

    if (distSq >= radSum * radSum) {
        m.hit = false;
        return m;
    }

    m.hit = true;
    if (distSq <= 1.0e-12f) {
        m.normal = Vector3(0.0f, 1.0f, 0.0f);
        m.penetration = radSum;
        m.contactPoint = posA;
    } else {
        const float dist = std::sqrt(distSq);
        m.normal = diff * (1.0f / dist);
        m.penetration = radSum - dist;
        m.contactPoint = posA + m.normal * (radiusA - m.penetration * 0.5f);
    }
    return m;
}

bool resolveCollision(RigidBody3D& a, RigidBody3D& b, const ContactManifold3D& manifold) noexcept {
    if (!manifold.hit) {
        return false;
    }

    const float invMassSum = a.invMass + b.invMass;
    if (invMassSum <= 0.0f) {
        return false;
    }

    // 1. Positional correction (static bodies with invMass == 0 stay fixed)
    if (manifold.penetration > 0.0f) {
        const Vector3 correction = manifold.normal * (manifold.penetration / invMassSum);
        a.position -= correction * a.invMass;
        b.position += correction * b.invMass;
    }

    // 2. Impulse resolution along contact normal (A -> B)
    const Vector3 relVel = b.velocity - a.velocity;
    const float velAlongNormal = relVel.dot(manifold.normal);
    if (velAlongNormal > 0.0f) {
        // Already separating
        return true;
    }

    const float e = std::clamp(std::min(a.restitution, b.restitution), 0.0f, 1.0f);
    const float j = -(1.0f + e) * velAlongNormal / invMassSum;
    const Vector3 impulse = manifold.normal * j;

    a.velocity -= impulse * a.invMass;
    b.velocity += impulse * b.invMass;
    return true;
}

} // namespace thengine::p3d
