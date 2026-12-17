#pragma once
#include "thengine/math/Vector3.h"

namespace thengine {

struct Matrix4x4 {
    float m[16];

    Matrix4x4();

    static Matrix4x4 identity();
    static Matrix4x4 createTranslation(float x, float y, float z);
    static Matrix4x4 createScale(float x, float y, float z);
    static Matrix4x4 createRotationX(float radians);
    static Matrix4x4 createRotationY(float radians);
    static Matrix4x4 createRotationZ(float radians);
    static Matrix4x4 createOrthographic(float width, float height, float nearPlane, float farPlane);
    static Matrix4x4 createPerspective(float fovRadians, float aspect, float nearPlane, float farPlane);
    /**
     * Right-handed (-Z forward, +Y up, +X right) perspective projection for
     * SDL3 GPU (Vulkan/D3D12/Metal) with clip-space depth in [0, 1].
     */
    static Matrix4x4 createPerspectiveZeroToOne(float fovYRadians, float aspect, float nearZ, float farZ);
    /**
     * Right-handed (-Z forward, +Y up, +X right) Reversed-Z perspective projection
     * for SDL3 GPU D32_FLOAT: maps -nearZ -> 1.0 and -farZ -> 0.0 for uniform
     * floating-point depth precision across star-system distances.
     */
    static Matrix4x4 createPerspectiveReversedZ(float fovYRadians, float aspect, float nearZ, float farZ);
    /**
     * Right-handed (-Z forward, +Y up, +X right) Infinite Far-Plane Reversed-Z
     * perspective projection for SDL3 GPU D32_FLOAT: maps -nearZ -> 1.0 and
     * -infinity -> 0.0 (z_ndc = nearZ / -z_view). Eliminates far-plane clipping for
     * astronomical / solar-system scales while maximizing D32_FLOAT mantissa precision.
     */
    static Matrix4x4 createPerspectiveInfiniteReversedZ(float fovYRadians, float aspect, float nearZ);
    /**
     * Compute the upper-left 3x3 inverse-transpose normal matrix on the CPU
     * (stored in a std140-safe 4x4 matrix) to avoid per-vertex inverse() in shaders.
     * Uses an O(1) orthogonal/uniform-scale fast path before falling back to cofactors.
     */
    static Matrix4x4 computeNormalMatrix(const Matrix4x4& model);
    static Matrix4x4 createLookAt(const Vector3& eye, const Vector3& target, const Vector3& up);

    Vector3 transformPoint(const Vector3& p) const;
    Vector3 transformDirection(const Vector3& v) const;

    Matrix4x4 operator*(const Matrix4x4& other) const;
};

} // namespace thengine
