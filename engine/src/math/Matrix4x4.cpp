#include "thengine/math/Matrix4x4.h"
#include <cmath>
#include <cstring>

namespace thengine {

Matrix4x4::Matrix4x4() {
    m[0] = 1.0f; m[1] = 0.0f; m[2] = 0.0f; m[3] = 0.0f;
    m[4] = 0.0f; m[5] = 1.0f; m[6] = 0.0f; m[7] = 0.0f;
    m[8] = 0.0f; m[9] = 0.0f; m[10] = 1.0f; m[11] = 0.0f;
    m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f; m[15] = 1.0f;
}

Matrix4x4 Matrix4x4::identity() {
    return Matrix4x4();
}

Matrix4x4 Matrix4x4::createTranslation(float x, float y, float z) {
    Matrix4x4 result;
    result.m[12] = x;
    result.m[13] = y;
    result.m[14] = z;
    return result;
}

Matrix4x4 Matrix4x4::createScale(float x, float y, float z) {
    Matrix4x4 result;
    result.m[0] = x;
    result.m[5] = y;
    result.m[10] = z;
    return result;
}

Matrix4x4 Matrix4x4::createRotationX(float radians) {
    Matrix4x4 result;
    float c = std::cos(radians);
    float s = std::sin(radians);
    result.m[5] = c;   result.m[6] = s;
    result.m[9] = -s;  result.m[10] = c;
    return result;
}

Matrix4x4 Matrix4x4::createRotationY(float radians) {
    Matrix4x4 result;
    float c = std::cos(radians);
    float s = std::sin(radians);
    result.m[0] = c;   result.m[2] = -s;
    result.m[8] = s;   result.m[10] = c;
    return result;
}

Matrix4x4 Matrix4x4::createRotationZ(float radians) {
    Matrix4x4 result;
    float c = std::cos(radians);
    float s = std::sin(radians);
    result.m[0] = c;   result.m[1] = s;
    result.m[4] = -s;  result.m[5] = c;
    return result;
}

Matrix4x4 Matrix4x4::createOrthographic(float width, float height, float nearPlane, float farPlane) {
    Matrix4x4 result;
    result.m[0] = 2.0f / width;
    result.m[5] = 2.0f / height;
    result.m[10] = -2.0f / (farPlane - nearPlane);
    result.m[12] = 0.0f;
    result.m[13] = 0.0f;
    result.m[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    result.m[15] = 1.0f;
    return result;
}

Matrix4x4 Matrix4x4::createPerspective(float fovRadians, float aspect, float nearPlane, float farPlane) {
    Matrix4x4 result;
    float tanHalfFov = std::tan(fovRadians / 2.0f);
    result.m[0] = 1.0f / (aspect * tanHalfFov);
    result.m[5] = 1.0f / tanHalfFov;
    result.m[10] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    result.m[11] = -1.0f;
    result.m[14] = -(2.0f * farPlane * nearPlane) / (farPlane - nearPlane);
    result.m[15] = 0.0f;
    return result;
}

Matrix4x4 Matrix4x4::createPerspectiveZeroToOne(float fovYRadians, float aspect, float nearZ, float farZ) {
    Matrix4x4 result;
    std::memset(result.m, 0, sizeof(result.m));
    const float tanHalfFov = std::tan(fovYRadians * 0.5f);
    const float f = (tanHalfFov > 1.0e-6f) ? (1.0f / tanHalfFov) : 1.0f;
    const float safeAspect = (aspect > 1.0e-6f) ? aspect : 1.0f;
    const float depthRange = farZ - nearZ;
    const float safeDepthRange = (std::abs(depthRange) > 1.0e-6f) ? depthRange : 1.0f;

    result.m[0] = f / safeAspect;
    result.m[5] = f;
    result.m[10] = -farZ / safeDepthRange;
    result.m[11] = -1.0f;
    result.m[14] = -(farZ * nearZ) / safeDepthRange;
    result.m[15] = 0.0f;
    return result;
}

Matrix4x4 Matrix4x4::createPerspectiveReversedZ(float fovYRadians, float aspect, float nearZ, float farZ) {
    Matrix4x4 result;
    std::memset(result.m, 0, sizeof(result.m));
    const float tanHalfFov = std::tan(fovYRadians * 0.5f);
    const float f = (tanHalfFov > 1.0e-6f) ? (1.0f / tanHalfFov) : 1.0f;
    const float safeAspect = (aspect > 1.0e-6f) ? aspect : 1.0f;
    const float depthRange = farZ - nearZ;
    const float safeDepthRange = (std::abs(depthRange) > 1.0e-6f) ? depthRange : 1.0f;

    result.m[0] = f / safeAspect;
    result.m[5] = f;
    result.m[10] = nearZ / safeDepthRange;
    result.m[11] = -1.0f;
    result.m[14] = (farZ * nearZ) / safeDepthRange;
    result.m[15] = 0.0f;
    return result;
}

Matrix4x4 Matrix4x4::createPerspectiveInfiniteReversedZ(float fovYRadians, float aspect, float nearZ) {
    Matrix4x4 result;
    std::memset(result.m, 0, sizeof(result.m));
    const float tanHalfFov = std::tan(fovYRadians * 0.5f);
    const float f = (tanHalfFov > 1.0e-6f) ? (1.0f / tanHalfFov) : 1.0f;
    const float safeAspect = (aspect > 1.0e-6f) ? aspect : 1.0f;
    const float safeNear = (nearZ > 1.0e-6f) ? nearZ : 1.0e-3f;

    result.m[0] = f / safeAspect;
    result.m[5] = f;
    result.m[10] = 0.0f;
    result.m[11] = -1.0f;
    result.m[14] = safeNear;
    result.m[15] = 0.0f;
    return result;
}

Matrix4x4 Matrix4x4::computeNormalMatrix(const Matrix4x4& model) {
    const float a00 = model.m[0], a01 = model.m[4], a02 = model.m[8];
    const float a10 = model.m[1], a11 = model.m[5], a12 = model.m[9];
    const float a20 = model.m[2], a21 = model.m[6], a22 = model.m[10];

    // Fast path for rigid (R) and uniformly scaled orthogonal (s * Q, Q in O(3)) transforms:
    // (s * Q)^(-T) = (1 / s) * Q = (1 / s^2) * (s * Q) — avoids 3x3 cofactor inversion.
    const float s0Sq = a00 * a00 + a10 * a10 + a20 * a20;
    const float s1Sq = a01 * a01 + a11 * a11 + a21 * a21;
    const float s2Sq = a02 * a02 + a12 * a12 + a22 * a22;
    if (s0Sq > 1.0e-12f) {
        const float tol = 1.0e-4f * s0Sq;
        if (std::abs(s0Sq - s1Sq) <= tol && std::abs(s0Sq - s2Sq) <= tol) {
            const float d01 = a00 * a01 + a10 * a11 + a20 * a21;
            const float d02 = a00 * a02 + a10 * a12 + a20 * a22;
            const float d12 = a01 * a02 + a11 * a12 + a21 * a22;
            if (std::abs(d01) <= tol && std::abs(d02) <= tol && std::abs(d12) <= tol) {
                const float invScaleSq =
                    (std::abs(s0Sq - 1.0f) <= 1.0e-5f) ? 1.0f : (1.0f / s0Sq);
                Matrix4x4 fast;
                fast.m[0] = a00 * invScaleSq; fast.m[4] = a01 * invScaleSq; fast.m[8]  = a02 * invScaleSq; fast.m[12] = 0.0f;
                fast.m[1] = a10 * invScaleSq; fast.m[5] = a11 * invScaleSq; fast.m[9]  = a12 * invScaleSq; fast.m[13] = 0.0f;
                fast.m[2] = a20 * invScaleSq; fast.m[6] = a21 * invScaleSq; fast.m[10] = a22 * invScaleSq; fast.m[14] = 0.0f;
                fast.m[3] = 0.0f;             fast.m[7] = 0.0f;             fast.m[11] = 0.0f;             fast.m[15] = 1.0f;
                return fast;
            }
        }
    }

    const float c00 = a11 * a22 - a12 * a21;
    const float c01 = -(a10 * a22 - a12 * a20);
    const float c02 = a10 * a21 - a11 * a20;

    const float c10 = -(a01 * a22 - a02 * a21);
    const float c11 = a00 * a22 - a02 * a20;
    const float c12 = -(a00 * a21 - a01 * a20);

    const float c20 = a01 * a12 - a02 * a11;
    const float c21 = -(a00 * a12 - a02 * a10);
    const float c22 = a00 * a11 - a01 * a10;

    const float det = a00 * c00 + a01 * c01 + a02 * c02;
    if (std::abs(det) <= 1.0e-12f) {
        return Matrix4x4::identity();
    }
    const float invDet = 1.0f / det;

    // Cofactor matrix divided by det is the transpose of the inverse -> column-major fill
    Matrix4x4 result;
    result.m[0] = c00 * invDet; result.m[4] = c01 * invDet; result.m[8]  = c02 * invDet; result.m[12] = 0.0f;
    result.m[1] = c10 * invDet; result.m[5] = c11 * invDet; result.m[9]  = c12 * invDet; result.m[13] = 0.0f;
    result.m[2] = c20 * invDet; result.m[6] = c21 * invDet; result.m[10] = c22 * invDet; result.m[14] = 0.0f;
    result.m[3] = 0.0f;         result.m[7] = 0.0f;         result.m[11] = 0.0f;         result.m[15] = 1.0f;
    return result;
}

Vector3 Matrix4x4::transformPoint(const Vector3& p) const {
    return Vector3(
        m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
        m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
        m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
    );
}

Vector3 Matrix4x4::transformDirection(const Vector3& v) const {
    return Vector3(
        m[0] * v.x + m[4] * v.y + m[8] * v.z,
        m[1] * v.x + m[5] * v.y + m[9] * v.z,
        m[2] * v.x + m[6] * v.y + m[10] * v.z
    );
}

Matrix4x4 Matrix4x4::createLookAt(const Vector3& eye, const Vector3& target, const Vector3& up) {
    Vector3 zAxis = (eye - target).normalized();
    Vector3 xAxis = up.cross(zAxis).normalized();
    Vector3 yAxis = zAxis.cross(xAxis);

    Matrix4x4 result;
    result.m[0] = xAxis.x;
    result.m[4] = xAxis.y;
    result.m[8] = xAxis.z;
    result.m[12] = -xAxis.dot(eye);

    result.m[1] = yAxis.x;
    result.m[5] = yAxis.y;
    result.m[9] = yAxis.z;
    result.m[13] = -yAxis.dot(eye);

    result.m[2] = zAxis.x;
    result.m[6] = zAxis.y;
    result.m[10] = zAxis.z;
    result.m[14] = -zAxis.dot(eye);

    result.m[3] = 0.0f;
    result.m[7] = 0.0f;
    result.m[11] = 0.0f;
    result.m[15] = 1.0f;
    return result;
}

Matrix4x4 Matrix4x4::operator*(const Matrix4x4& other) const {
    Matrix4x4 result;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int i = 0; i < 4; ++i) {
                sum += m[row + i * 4] * other.m[i + col * 4];
            }
            result.m[row + col * 4] = sum;
        }
    }
    return result;
}

} // namespace thengine
