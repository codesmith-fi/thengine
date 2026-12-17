#include "thengine/physics3d/RigidBody3D.h"

#include <algorithm>
#include <cmath>

namespace thengine::p3d {

void RigidBody3D::setMass(float mass_) noexcept {
    if (mass_ <= 0.0f || !std::isfinite(mass_)) {
        mass = 0.0f;
        invMass = 0.0f;
        invInertia = Vector3(0.0f, 0.0f, 0.0f);
    } else {
        mass = mass_;
        invMass = 1.0f / mass_;
        setInertia(inertia);
    }
}

void RigidBody3D::setInertia(const Vector3& principalInertia) noexcept {
    inertia = principalInertia;
    if (invMass <= 0.0f) {
        invInertia = Vector3(0.0f, 0.0f, 0.0f);
        return;
    }
    invInertia.x = (principalInertia.x > 0.0f && std::isfinite(principalInertia.x)) ? (1.0f / principalInertia.x) : 0.0f;
    invInertia.y = (principalInertia.y > 0.0f && std::isfinite(principalInertia.y)) ? (1.0f / principalInertia.y) : 0.0f;
    invInertia.z = (principalInertia.z > 0.0f && std::isfinite(principalInertia.z)) ? (1.0f / principalInertia.z) : 0.0f;
}

void RigidBody3D::setSolidSphereInertia(float radius) noexcept {
    const float r = std::max(0.0f, radius);
    const float i = 0.4f * mass * r * r;
    setInertia(Vector3(i, i, i));
}

void RigidBody3D::addForce(const Vector3& worldForce) noexcept {
    if (isStatic()) return;
    forceAccum += worldForce;
}

void RigidBody3D::addLocalForce(const Vector3& localForce) noexcept {
    if (isStatic()) return;
    forceAccum += orientation.normalized().rotate(localForce);
}

void RigidBody3D::addTorque(const Vector3& worldTorque) noexcept {
    if (isStatic()) return;
    torqueAccum += worldTorque;
}

void RigidBody3D::addLocalTorque(const Vector3& localTorque) noexcept {
    if (isStatic()) return;
    torqueAccum += orientation.normalized().rotate(localTorque);
}

void RigidBody3D::addImpulse(const Vector3& worldImpulse) noexcept {
    if (isStatic()) return;
    velocity += worldImpulse * invMass;
}

void RigidBody3D::addLocalImpulse(const Vector3& localImpulse) noexcept {
    if (isStatic()) return;
    velocity += orientation.normalized().rotate(localImpulse) * invMass;
}

void RigidBody3D::applyFlightAssist(float linearStrength, float angularStrength, float dt) noexcept {
    if (isStatic() || dt <= 0.0f || !std::isfinite(dt)) {
        return;
    }

    if (linearStrength > 0.0f && std::isfinite(linearStrength)) {
        const float factor = std::exp(-linearStrength * dt);
        velocity *= factor;
        if (velocity.lengthSquared() < 1.0e-12f) {
            velocity = Vector3(0.0f, 0.0f, 0.0f);
        }
    }

    if (angularStrength > 0.0f && std::isfinite(angularStrength)) {
        const float factor = std::exp(-angularStrength * dt);
        angularVelocity *= factor;
        if (angularVelocity.lengthSquared() < 1.0e-12f) {
            angularVelocity = Vector3(0.0f, 0.0f, 0.0f);
        }
    }
}

void RigidBody3D::integrate(float dt) noexcept {
    if (isStatic() || dt <= 0.0f || !std::isfinite(dt)) {
        clearAccumulators();
        return;
    }

    // 1. Linear semi-implicit Euler
    velocity += (forceAccum * invMass) * dt;
    if (linearDamping > 0.0f) {
        velocity *= std::exp(-linearDamping * dt);
    }
    position += velocity * dt;

    // 2. Angular semi-implicit Euler using body-local diagonal inertia tensor
    const Quaternion q = orientation.normalized();
    const Vector3 localTorque = q.conjugate().rotate(torqueAccum);
    const Vector3 localAlpha(
        localTorque.x * invInertia.x,
        localTorque.y * invInertia.y,
        localTorque.z * invInertia.z
    );
    const Vector3 worldAlpha = q.rotate(localAlpha);

    angularVelocity += worldAlpha * dt;
    if (angularDamping > 0.0f) {
        angularVelocity *= std::exp(-angularDamping * dt);
    }
    orientation = q.integrateAngularVelocity(angularVelocity, dt);

    clearAccumulators();
}

void RigidBody3D::clearAccumulators() noexcept {
    forceAccum = Vector3(0.0f, 0.0f, 0.0f);
    torqueAccum = Vector3(0.0f, 0.0f, 0.0f);
}

Vector3 RigidBody3D::right() const noexcept {
    return orientation.normalized().rotate(Vector3(1.0f, 0.0f, 0.0f));
}

Vector3 RigidBody3D::up() const noexcept {
    return orientation.normalized().rotate(Vector3(0.0f, 1.0f, 0.0f));
}

Vector3 RigidBody3D::forward() const noexcept {
    return orientation.normalized().rotate(Vector3(0.0f, 0.0f, -1.0f));
}

Matrix4x4 RigidBody3D::getModelMatrix(const Vector3& scale) const noexcept {
    const Matrix4x4 t = Matrix4x4::createTranslation(position.x, position.y, position.z);
    const Matrix4x4 r = orientation.normalized().toMatrix4x4();
    const Matrix4x4 s = Matrix4x4::createScale(scale.x, scale.y, scale.z);
    return t * r * s;
}

Matrix4x4 RigidBody3D::getCameraRelativeModelMatrix(const Vector3& cameraPos,
                                                    const Vector3& scale) const noexcept {
    const Vector3 rel = position - cameraPos;
    const Matrix4x4 t = Matrix4x4::createTranslation(rel.x, rel.y, rel.z);
    const Matrix4x4 r = orientation.normalized().toMatrix4x4();
    const Matrix4x4 s = Matrix4x4::createScale(scale.x, scale.y, scale.z);
    return t * r * s;
}

} // namespace thengine::p3d
