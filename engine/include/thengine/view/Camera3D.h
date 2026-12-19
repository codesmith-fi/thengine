#pragma once
#include "thengine/math/Vector3.h"
#include "thengine/math/Matrix4x4.h"

namespace thengine {

class [[deprecated("Use thengine::g3d::Camera3D instead")]] Camera3D {
public:
    Vector3 position = {10.0f, 10.0f, 10.0f};
    Vector3 target = {0.0f, 0.0f, 0.0f};
    Vector3 up = {0.0f, 1.0f, 0.0f};

    Camera3D() = default;

    void setOrthographic(float width, float height, float nearPlane, float farPlane);
    void setPerspective(float fovRadians, float aspect, float nearPlane, float farPlane);

    Matrix4x4 getViewMatrix() const;
    Matrix4x4 getProjectionMatrix() const;

    bool isOrthographic() const { return m_isOrthographic; }

private:
    float m_width = 800.0f;
    float m_height = 600.0f;
    float m_fov = 0.785398f; // 45 degrees
    float m_aspect = 1.333f;
    float m_near = 0.1f;
    float m_far = 1000.0f;
    bool m_isOrthographic = true;
};

} // namespace thengine
