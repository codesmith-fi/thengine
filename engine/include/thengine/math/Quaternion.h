#pragma once

#include "thengine/math/Matrix4.h"
#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Vector3.h"

namespace thengine {

/**
 * Unit quaternion for gimbal-lock-free 3D orientation (+X right, +Y up, +Z forward).
 */
struct Quaternion {
    float w = 1.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Quaternion() = default;
    Quaternion(float w_, float x_, float y_, float z_)
        : w(w_), x(x_), y(y_), z(z_) {}

    static Quaternion identity() { return Quaternion(1.0f, 0.0f, 0.0f, 0.0f); }
    static Quaternion fromAxisAngle(const Vector3& axis, float radians);
    static Quaternion slerp(const Quaternion& a, const Quaternion& b, float t);

    Quaternion normalized() const;
    Quaternion conjugate() const { return Quaternion(w, -x, -y, -z); }

    Quaternion operator*(const Quaternion& other) const;
    Vector3 rotate(const Vector3& v) const;

    /** Integrate world-space angular velocity (rad/s) over dt seconds (6-DOF). */
    Quaternion integrateAngularVelocity(const Vector3& worldAngularVelocity, float dt) const;
    /** Integrate body-local angular velocity (rad/s) over dt seconds (6-DOF). */
    Quaternion integrateLocalAngularVelocity(const Vector3& localAngularVelocity, float dt) const;

    Vector3 right() const { return rotate(Vector3(1.0f, 0.0f, 0.0f)); }
    Vector3 up() const { return rotate(Vector3(0.0f, 1.0f, 0.0f)); }
    Vector3 forward() const { return rotate(Vector3(0.0f, 0.0f, 1.0f)); }

    Matrix4 toMatrix4() const;
    Matrix4x4 toMatrix4x4() const;
};

} // namespace thengine
