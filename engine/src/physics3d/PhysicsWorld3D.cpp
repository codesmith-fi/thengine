#include "thengine/physics3d/PhysicsWorld3D.h"
#include "thengine/physics3d/RigidBody3D.h"

#include <algorithm>
#include <cmath>

namespace thengine::p3d {

PhysicsWorld3D::PhysicsWorld3D(size_t maxBodiesHint,
                               size_t maxGravitySourcesHint,
                               size_t maxContactsHint) {
    m_bodies.reserve(maxBodiesHint);
    m_gravitySources.reserve(maxGravitySourcesHint);
    m_contacts.reserve(maxContactsHint);
}

void PhysicsWorld3D::addBody(RigidBody3D* body) {
    if (!body) return;
    if (std::find(m_bodies.begin(), m_bodies.end(), body) == m_bodies.end()) {
        m_bodies.push_back(body);
    }
}

void PhysicsWorld3D::removeBody(RigidBody3D* body) {
    m_bodies.erase(std::remove(m_bodies.begin(), m_bodies.end(), body), m_bodies.end());
}

void PhysicsWorld3D::clearBodies() noexcept {
    m_bodies.clear();
}

void PhysicsWorld3D::addGravitySource(const GravitySource3D& source) {
    m_gravitySources.push_back(source);
}

void PhysicsWorld3D::clearGravitySources() noexcept {
    m_gravitySources.clear();
}

Vector3 PhysicsWorld3D::computeGravityAcceleration(const Vector3& targetPos,
                                                   const GravitySource3D& source) noexcept {
    if (source.mu == 0.0f || !std::isfinite(source.mu)) {
        return Vector3(0.0f, 0.0f, 0.0f);
    }

    const Vector3 rVec = source.position - targetPos;
    const float rSq = rVec.lengthSquared();

    if (source.maxRange > 0.0f && rSq > source.maxRange * source.maxRange) {
        return Vector3(0.0f, 0.0f, 0.0f);
    }
    if (rSq <= 1.0e-12f) {
        // At exact source center, directional pull vanishes (no NaN/Inf).
        return Vector3(0.0f, 0.0f, 0.0f);
    }

    const float epsSq = source.softeningRadius * source.softeningRadius;
    const float denom = rSq + epsSq;
    if (denom <= 1.0e-12f) {
        return Vector3(0.0f, 0.0f, 0.0f);
    }

    const float r = std::sqrt(rSq);
    const float accelMag = source.mu / denom;
    return rVec * (accelMag / r);
}

void PhysicsWorld3D::step(float dt) noexcept {
    m_contacts.clear();
    if (dt <= 0.0f || !std::isfinite(dt)) {
        return;
    }

    // 1. Apply point-mass gravitational sources to all dynamic bodies
    for (RigidBody3D* body : m_bodies) {
        if (!body || body->isStatic()) {
            continue;
        }
        for (const GravitySource3D& src : m_gravitySources) {
            const Vector3 accel = computeGravityAcceleration(body->position, src);
            body->addForce(accel * body->mass);
        }
    }

    // 2. Integrate all bodies (semi-implicit Euler)
    for (RigidBody3D* body : m_bodies) {
        if (body) {
            body->integrate(dt);
        }
    }

    // 3. Detect & resolve Sphere-Sphere collisions
    const size_t n = m_bodies.size();
    for (size_t i = 0; i < n; ++i) {
        RigidBody3D* a = m_bodies[i];
        if (!a || a->boundingRadius <= 0.0f) continue;

        for (size_t j = i + 1; j < n; ++j) {
            RigidBody3D* b = m_bodies[j];
            if (!b || b->boundingRadius <= 0.0f) continue;
            if (a->isStatic() && b->isStatic()) continue;

            const ContactManifold3D m = testSphereSphere(
                a->position, a->boundingRadius,
                b->position, b->boundingRadius);
            if (!m.hit) continue;

            const float closingSpeed = std::max(0.0f, -(b->velocity - a->velocity).dot(m.normal));
            resolveCollision(*a, *b, m);

            if (m_contacts.size() < m_contacts.capacity()) {
                ContactEvent3D ev;
                ev.bodyIndexA = i;
                ev.bodyIndexB = j;
                ev.bodyA = a;
                ev.bodyB = b;
                ev.manifold = m;
                ev.closingSpeed = closingSpeed;
                m_contacts.push_back(ev);
            }
        }
    }
}

} // namespace thengine::p3d
