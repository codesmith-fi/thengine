#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(disable : 4996)
#endif

#include "thengine/view/Camera3D.h"

namespace thengine {

void Camera3D::setOrthographic(float width, float height, float nearPlane, float farPlane) {
    m_width = width;
    m_height = height;
    m_near = nearPlane;
    m_far = farPlane;
    m_isOrthographic = true;
}

void Camera3D::setPerspective(float fovRadians, float aspect, float nearPlane, float farPlane) {
    m_fov = fovRadians;
    m_aspect = aspect;
    m_near = nearPlane;
    m_far = farPlane;
    m_isOrthographic = false;
}

Matrix4x4 Camera3D::getViewMatrix() const {
    return Matrix4x4::createLookAt(position, target, up);
}

Matrix4x4 Camera3D::getProjectionMatrix() const {
    if (m_isOrthographic) {
        return Matrix4x4::createOrthographic(m_width, m_height, m_near, m_far);
    } else {
        return Matrix4x4::createPerspective(m_fov, m_aspect, m_near, m_far);
    }
}

} // namespace thengine
