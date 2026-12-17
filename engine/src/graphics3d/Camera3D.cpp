#include "thengine/graphics3d/Camera3D.h"

#include <algorithm>
#include <cmath>

namespace thengine::g3d {

void Camera3D::setPerspective(float fovYRadians, float aspect, float nearZ, float farZ) {
    m_fovY = std::clamp(fovYRadians, 0.05f, 3.0f);
    m_aspect = std::max(0.01f, aspect);
    m_nearZ = std::max(0.001f, nearZ);
    m_farZ = std::max(m_nearZ + 0.1f, farZ);
}

void Camera3D::setAspect(float aspect) {
    m_aspect = std::max(0.01f, aspect);
}

void Camera3D::lookAt(const Vector3& target, const Vector3& worldUp) {
    Vector3 fwd = target - position;
    if (fwd.lengthSquared() <= 1.0e-12f) {
        return;
    }
    fwd = fwd.normalized();
    Vector3 back = -fwd; // +Z axis of camera in right-handed -Z forward convention

    Vector3 upRef = worldUp.lengthSquared() > 1.0e-12f ? worldUp.normalized()
                                                       : Vector3(0.0f, 1.0f, 0.0f);
    if (std::abs(back.dot(upRef)) > 0.9995f) {
        // Fallback up vector when looking straight along worldUp
        upRef = (std::abs(back.x) < 0.9f) ? Vector3(1.0f, 0.0f, 0.0f)
                                          : Vector3(0.0f, 0.0f, 1.0f);
    }

    const Vector3 r = upRef.cross(back).normalized();
    const Vector3 u = back.cross(r).normalized();

    // Convert orthonormal basis [r, u, back] (columns) to unit quaternion (Shepperd's method).
    const float m00 = r.x, m01 = u.x, m02 = back.x;
    const float m10 = r.y, m11 = u.y, m12 = back.y;
    const float m20 = r.z, m21 = u.z, m22 = back.z;
    const float trace = m00 + m11 + m22;

    Quaternion q;
    if (trace > 0.0f) {
        const float s = std::sqrt(trace + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q.w = (m21 - m12) / s;
        q.x = 0.25f * s;
        q.y = (m01 + m10) / s;
        q.z = (m02 + m20) / s;
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q.w = (m02 - m20) / s;
        q.x = (m01 + m10) / s;
        q.y = 0.25f * s;
        q.z = (m12 + m21) / s;
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q.w = (m10 - m01) / s;
        q.x = (m02 + m20) / s;
        q.y = (m12 + m21) / s;
        q.z = 0.25f * s;
    }

    orientation = q.normalized();
}

Vector3 Camera3D::right() const {
    return orientation.normalized().rotate(Vector3(1.0f, 0.0f, 0.0f));
}

Vector3 Camera3D::up() const {
    return orientation.normalized().rotate(Vector3(0.0f, 1.0f, 0.0f));
}

Vector3 Camera3D::forward() const {
    return orientation.normalized().rotate(Vector3(0.0f, 0.0f, -1.0f));
}

Matrix4x4 Camera3D::getViewMatrix() const {
    const Quaternion q = orientation.normalized();
    const Vector3 r = q.rotate(Vector3(1.0f, 0.0f, 0.0f));
    const Vector3 u = q.rotate(Vector3(0.0f, 1.0f, 0.0f));
    const Vector3 back = q.rotate(Vector3(0.0f, 0.0f, 1.0f));

    Matrix4x4 view;
    view.m[0] = r.x;    view.m[4] = r.y;    view.m[8]  = r.z;    view.m[12] = -r.dot(position);
    view.m[1] = u.x;    view.m[5] = u.y;    view.m[9]  = u.z;    view.m[13] = -u.dot(position);
    view.m[2] = back.x; view.m[6] = back.y; view.m[10] = back.z; view.m[14] = -back.dot(position);
    view.m[3] = 0.0f;   view.m[7] = 0.0f;   view.m[11] = 0.0f;   view.m[15] = 1.0f;
    return view;
}

Matrix4x4 Camera3D::getCameraRelativeViewMatrix() const {
    const Quaternion q = orientation.normalized();
    const Vector3 r = q.rotate(Vector3(1.0f, 0.0f, 0.0f));
    const Vector3 u = q.rotate(Vector3(0.0f, 1.0f, 0.0f));
    const Vector3 back = q.rotate(Vector3(0.0f, 0.0f, 1.0f));

    Matrix4x4 view;
    view.m[0] = r.x;    view.m[4] = r.y;    view.m[8]  = r.z;    view.m[12] = 0.0f;
    view.m[1] = u.x;    view.m[5] = u.y;    view.m[9]  = u.z;    view.m[13] = 0.0f;
    view.m[2] = back.x; view.m[6] = back.y; view.m[10] = back.z; view.m[14] = 0.0f;
    view.m[3] = 0.0f;   view.m[7] = 0.0f;   view.m[11] = 0.0f;   view.m[15] = 1.0f;
    return view;
}

Matrix4x4 Camera3D::getProjectionMatrixZeroToOne() const {
    return Matrix4x4::createPerspectiveZeroToOne(m_fovY, m_aspect, m_nearZ, m_farZ);
}

Matrix4x4 Camera3D::getProjectionMatrixReversedZ() const {
    if (m_infiniteFarPlane) {
        return Matrix4x4::createPerspectiveInfiniteReversedZ(m_fovY, m_aspect, m_nearZ);
    }
    return Matrix4x4::createPerspectiveReversedZ(m_fovY, m_aspect, m_nearZ, m_farZ);
}

Matrix4x4 Camera3D::getProjectionMatrixInfiniteReversedZ() const {
    return Matrix4x4::createPerspectiveInfiniteReversedZ(m_fovY, m_aspect, m_nearZ);
}

Matrix4x4 Camera3D::getViewProjectionMatrix() const {
    return getProjectionMatrixZeroToOne() * getViewMatrix();
}

Matrix4x4 Camera3D::getCameraRelativeViewProjectionReversedZ() const {
    return getProjectionMatrixReversedZ() * getCameraRelativeViewMatrix();
}

bool Camera3D::projectWorldToNdc(const Vector3& worldPoint,
                                 float& outNdcX,
                                 float& outNdcY,
                                 float& outViewDepth) const noexcept {
    return projectRelativeToNdc(worldPoint - position, outNdcX, outNdcY, outViewDepth);
}

bool Camera3D::projectRelativeToNdc(const Vector3& rel,
                                    float& outNdcX,
                                    float& outNdcY,
                                    float& outViewDepth) const noexcept {
    const Quaternion q = orientation.normalized();
    const Vector3 r = q.rotate(Vector3(1.0f, 0.0f, 0.0f));
    const Vector3 u = q.rotate(Vector3(0.0f, 1.0f, 0.0f));
    const Vector3 back = q.rotate(Vector3(0.0f, 0.0f, 1.0f));

    const float viewZ = back.dot(rel); // -Z is forward, so visible points have viewZ < 0
    const float depth = -viewZ;
    if (depth <= 1.0e-4f) {
        outNdcX = 0.0f;
        outNdcY = 0.0f;
        outViewDepth = depth;
        return false;
    }
    if (!m_infiniteFarPlane && depth > m_farZ) {
        outNdcX = 0.0f;
        outNdcY = 0.0f;
        outViewDepth = depth;
        return false;
    }

    const float tanHalfFov = std::tan(m_fovY * 0.5f);
    const float f = (tanHalfFov > 1.0e-6f) ? (1.0f / tanHalfFov) : 1.0f;
    const float safeAspect = (m_aspect > 1.0e-6f) ? m_aspect : 1.0f;
    const float invDepth = 1.0f / depth;

    outNdcX = (r.dot(rel) * (f / safeAspect)) * invDepth;
    outNdcY = (u.dot(rel) * f) * invDepth;
    outViewDepth = depth;
    return true;
}

} // namespace thengine::g3d
