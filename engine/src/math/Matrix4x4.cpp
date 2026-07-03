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
