#pragma once

#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"

namespace thengine::p3d {

/**
 * 6-DOF Newtonian 3D rigid body.
 * Right-handed coordinate convention matching thengine::g3d:
 *   +X right, +Y up, -Z forward.
 * invMass == 0 represents a static/immovable body (e.g., planet or station).
 */
struct RigidBody3D {
    Vector3 position{0.0f, 0.0f, 0.0f};
    Vector3 velocity{0.0f, 0.0f, 0.0f};
    Quaternion orientation = Quaternion::identity();
    Vector3 angularVelocity{0.0f, 0.0f, 0.0f}; // world-space rad/s

    Vector3 forceAccum{0.0f, 0.0f, 0.0f};
    Vector3 torqueAccum{0.0f, 0.0f, 0.0f};

    float mass = 1.0f;
    float invMass = 1.0f;
    Vector3 inertia{1.0f, 1.0f, 1.0f};    // body-local principal moments
    Vector3 invInertia{1.0f, 1.0f, 1.0f};

    float linearDamping = 0.0f;
    float angularDamping = 0.0f;
    float restitution = 0.4f;    // [0, 1]
    float boundingRadius = 1.0f;

    RigidBody3D() = default;

    /** mass_ <= 0 makes the body static (invMass = 0, invInertia = 0). */
    void setMass(float mass_) noexcept;
    void setInertia(const Vector3& principalInertia) noexcept;
    void setSolidSphereInertia(float radius) noexcept;
    [[nodiscard]] bool isStatic() const noexcept { return invMass <= 0.0f; }

    void addForce(const Vector3& worldForce) noexcept;
    void addLocalForce(const Vector3& localForce) noexcept;
    void addTorque(const Vector3& worldTorque) noexcept;
    void addLocalTorque(const Vector3& localTorque) noexcept;
    void addImpulse(const Vector3& worldImpulse) noexcept;
    void addLocalImpulse(const Vector3& localImpulse) noexcept;

    /** Exponentially damps linear and angular velocity toward zero without overshoot/NaN. */
    void applyFlightAssist(float linearStrength, float angularStrength, float dt) noexcept;

    /** Deterministic semi-implicit Euler integration step. */
    void integrate(float dt) noexcept;

    void clearAccumulators() noexcept;

    [[nodiscard]] Vector3 right() const noexcept;
    [[nodiscard]] Vector3 up() const noexcept;
    [[nodiscard]] Vector3 forward() const noexcept;

    [[nodiscard]] Matrix4x4 getModelMatrix(const Vector3& scale = Vector3(1.0f, 1.0f, 1.0f)) const noexcept;
    [[nodiscard]] Matrix4x4 getCameraRelativeModelMatrix(const Vector3& cameraPos,
                                                         const Vector3& scale = Vector3(1.0f, 1.0f, 1.0f)) const noexcept;
};

} // namespace thengine::p3d
