#pragma once

#include "thengine/math/Vector3.h"
#include "thengine/physics3d/Collision3D.h"

#include <cstddef>
#include <vector>

namespace thengine::p3d {

struct RigidBody3D;

/** Point-mass gravitational source (star, planet, moon). */
struct GravitySource3D {
    Vector3 position{0.0f, 0.0f, 0.0f};
    float mu = 0.0f;              // G * M gravitational parameter
    float softeningRadius = 1.0f; // epsilon: prevents singularity at r -> 0
    float maxRange = 0.0f;        // 0 = infinite, > 0 = sphere of influence (SOI)
};

struct ContactEvent3D {
    size_t bodyIndexA = 0;
    size_t bodyIndexB = 0;
    RigidBody3D* bodyA = nullptr;
    RigidBody3D* bodyB = nullptr;
    ContactManifold3D manifold;
    float closingSpeed = 0.0f;
};

/**
 * Zero-allocation 3D Newtonian physics simulation world.
 * All containers are pre-reserved at construction; step(dt) performs zero heap allocations.
 */
class PhysicsWorld3D {
public:
    explicit PhysicsWorld3D(size_t maxBodiesHint = 128,
                            size_t maxGravitySourcesHint = 16,
                            size_t maxContactsHint = 128);

    void addBody(RigidBody3D* body);
    void removeBody(RigidBody3D* body);
    void clearBodies() noexcept;

    void addGravitySource(const GravitySource3D& source);
    void clearGravitySources() noexcept;
    [[nodiscard]] std::vector<GravitySource3D>& gravitySources() noexcept { return m_gravitySources; }
    [[nodiscard]] const std::vector<GravitySource3D>& gravitySources() const noexcept { return m_gravitySources; }

    [[nodiscard]] const std::vector<RigidBody3D*>& bodies() const noexcept { return m_bodies; }
    [[nodiscard]] const std::vector<ContactEvent3D>& lastContacts() const noexcept { return m_contacts; }

    /** Compute softened Newtonian gravitational acceleration: a = (mu / (r^2 + eps^2)) * r_hat. */
    [[nodiscard]] static Vector3 computeGravityAcceleration(const Vector3& targetPos,
                                                            const GravitySource3D& source) noexcept;

    /**
     * Advance simulation by dt seconds:
     * 1) Apply point-mass gravity to dynamic bodies.
     * 2) Integrate all bodies (semi-implicit Euler).
     * 3) Detect and resolve Sphere-Sphere collisions, recording contacts into lastContacts().
     */
    void step(float dt) noexcept;

private:
    std::vector<RigidBody3D*> m_bodies;
    std::vector<GravitySource3D> m_gravitySources;
    std::vector<ContactEvent3D> m_contacts;
};

} // namespace thengine::p3d
