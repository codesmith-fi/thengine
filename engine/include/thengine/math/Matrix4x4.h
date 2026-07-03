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
    static Matrix4x4 createLookAt(const Vector3& eye, const Vector3& target, const Vector3& up);

    Matrix4x4 operator*(const Matrix4x4& other) const;
};

} // namespace thengine
