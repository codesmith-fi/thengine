#include "thengine/math/Quaternion.h"

#include <algorithm>
#include <cmath>

namespace thengine {

Quaternion Quaternion::fromAxisAngle(const Vector3& axis, float radians) {
    const Vector3 n = axis.normalized();
    const float half = radians * 0.5f;
    const float s = std::sin(half);
    return Quaternion(std::cos(half), n.x * s, n.y * s, n.z * s).normalized();
}

Quaternion Quaternion::normalized() const {
    const float lenSq = w * w + x * x + y * y + z * z;
    if (lenSq <= 1.0e-12f) {
        return identity();
    }
    const float inv = 1.0f / std::sqrt(lenSq);
    return Quaternion(w * inv, x * inv, y * inv, z * inv);
}

Quaternion Quaternion::operator*(const Quaternion& o) const {
    return Quaternion(
        w * o.w - x * o.x - y * o.y - z * o.z,
        w * o.x + x * o.w + y * o.z - z * o.y,
        w * o.y - x * o.z + y * o.w + z * o.x,
        w * o.z + x * o.y - y * o.x + z * o.w
    );
}

Vector3 Quaternion::rotate(const Vector3& v) const {
    const Vector3 qv(x, y, z);
    const Vector3 t = qv.cross(v) * 2.0f;
    return v + (t * w) + qv.cross(t);
}

Matrix4 Quaternion::toMatrix4() const {
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    Matrix4 mat;
    mat.m[0] = 1.0f - 2.0f * (yy + zz);
    mat.m[1] = 2.0f * (xy + wz);
    mat.m[2] = 2.0f * (xz - wy);
    mat.m[3] = 0.0f;

    mat.m[4] = 2.0f * (xy - wz);
    mat.m[5] = 1.0f - 2.0f * (xx + zz);
    mat.m[6] = 2.0f * (yz + wx);
    mat.m[7] = 0.0f;

    mat.m[8] = 2.0f * (xz + wy);
    mat.m[9] = 2.0f * (yz - wx);
    mat.m[10] = 1.0f - 2.0f * (xx + yy);
    mat.m[11] = 0.0f;

    mat.m[12] = 0.0f;
    mat.m[13] = 0.0f;
    mat.m[14] = 0.0f;
    mat.m[15] = 1.0f;
    return mat;
}

Matrix4x4 Quaternion::toMatrix4x4() const {
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    Matrix4x4 mat;
    mat.m[0] = 1.0f - 2.0f * (yy + zz);
    mat.m[1] = 2.0f * (xy + wz);
    mat.m[2] = 2.0f * (xz - wy);
    mat.m[3] = 0.0f;

    mat.m[4] = 2.0f * (xy - wz);
    mat.m[5] = 1.0f - 2.0f * (xx + zz);
    mat.m[6] = 2.0f * (yz + wx);
    mat.m[7] = 0.0f;

    mat.m[8] = 2.0f * (xz + wy);
    mat.m[9] = 2.0f * (yz - wx);
    mat.m[10] = 1.0f - 2.0f * (xx + yy);
    mat.m[11] = 0.0f;

    mat.m[12] = 0.0f;
    mat.m[13] = 0.0f;
    mat.m[14] = 0.0f;
    mat.m[15] = 1.0f;
    return mat;
}

Quaternion Quaternion::slerp(const Quaternion& a, const Quaternion& b, float t) {
    const float clampedT = std::clamp(t, 0.0f, 1.0f);
    Quaternion q0 = a.normalized();
    Quaternion q1 = b.normalized();

    float dot = q0.w * q1.w + q0.x * q1.x + q0.y * q1.y + q0.z * q1.z;
    if (dot < 0.0f) {
        dot = -dot;
        q1 = Quaternion(-q1.w, -q1.x, -q1.y, -q1.z);
    }

    if (dot > 0.9995f) {
        return Quaternion(
            q0.w + clampedT * (q1.w - q0.w),
            q0.x + clampedT * (q1.x - q0.x),
            q0.y + clampedT * (q1.y - q0.y),
            q0.z + clampedT * (q1.z - q0.z)
        ).normalized();
    }

    const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
    const float sinTheta0 = std::sin(theta0);
    const float theta = theta0 * clampedT;
    const float s0 = std::sin(theta0 - theta) / sinTheta0;
    const float s1 = std::sin(theta) / sinTheta0;

    return Quaternion(
        s0 * q0.w + s1 * q1.w,
        s0 * q0.x + s1 * q1.x,
        s0 * q0.y + s1 * q1.y,
        s0 * q0.z + s1 * q1.z
    ).normalized();
}

Quaternion Quaternion::integrateAngularVelocity(const Vector3& worldAngularVelocity, float dt) const {
    const float speed = worldAngularVelocity.length();
    const float angle = speed * dt;
    if (angle <= 1.0e-7f) {
        return normalized();
    }
    const Vector3 axis = worldAngularVelocity * (1.0f / speed);
    const Quaternion dq = fromAxisAngle(axis, angle);
    return (dq * (*this)).normalized();
}

Quaternion Quaternion::integrateLocalAngularVelocity(const Vector3& localAngularVelocity, float dt) const {
    const float speed = localAngularVelocity.length();
    const float angle = speed * dt;
    if (angle <= 1.0e-7f) {
        return normalized();
    }
    const Vector3 axis = localAngularVelocity * (1.0f / speed);
    const Quaternion dq = fromAxisAngle(axis, angle);
    return ((*this) * dq).normalized();
}

} // namespace thengine
