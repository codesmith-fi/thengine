#pragma once

#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"

namespace thengine::g3d {

/**
 * Gimbal-lock-free quaternion 3D camera.
 * Right-handed coordinate convention: +X right, +Y up, -Z forward.
 * Produces SDL3 GPU [0, 1] clip-space depth projection matrices.
 */
class Camera3D {
public:
    Vector3 position{0.0f, 0.0f, 5.0f};
    Quaternion orientation = Quaternion::identity();

    Camera3D() = default;

    void setPerspective(float fovYRadians, float aspect, float nearZ, float farZ);
    void setAspect(float aspect);
    /**
     * Opt into Infinite Far-Plane Reversed-Z projection (z_ndc = nearZ / -z_view).
     * When enabled, getProjectionMatrixReversedZ() and MeshRenderer3D::begin() use an
     * infinite far plane so astronomical bodies never clip at farZ while retaining
     * full D32_FLOAT precision. Defaults to false for backward compatibility.
     */
    void setInfiniteFarPlane(bool enabled) noexcept { m_infiniteFarPlane = enabled; }
    [[nodiscard]] bool isInfiniteFarPlane() const noexcept { return m_infiniteFarPlane; }

    /** Orient the camera from current position toward target without altering position. */
    void lookAt(const Vector3& target, const Vector3& worldUp = Vector3(0.0f, 1.0f, 0.0f));

    /** Basis vectors in world space (+X right, +Y up, -Z forward). */
    [[nodiscard]] Vector3 right() const;
    [[nodiscard]] Vector3 up() const;
    [[nodiscard]] Vector3 forward() const;

    [[nodiscard]] Matrix4x4 getViewMatrix() const;
    /** Pure rotation view matrix (camera at origin) for camera-relative rendering. */
    [[nodiscard]] Matrix4x4 getCameraRelativeViewMatrix() const;
    [[nodiscard]] Matrix4x4 getProjectionMatrixZeroToOne() const;
    /** Reversed-Z projection (near -> 1.0, far -> 0.0; infinite far when isInfiniteFarPlane()). */
    [[nodiscard]] Matrix4x4 getProjectionMatrixReversedZ() const;
    /** Explicit Infinite Reversed-Z projection (near -> 1.0, infinity -> 0.0). */
    [[nodiscard]] Matrix4x4 getProjectionMatrixInfiniteReversedZ() const;
    [[nodiscard]] Matrix4x4 getViewProjectionMatrix() const;
    [[nodiscard]] Matrix4x4 getCameraRelativeViewProjectionReversedZ() const;

    /**
     * Camera-relative world-to-NDC projection (avoids float32 world*view cancellation at
     * large orbital coordinates). Returns false if worldPoint is behind near clip.
     * outNdcX, outNdcY are in [-1, 1] for visible points; outViewDepth is -z_view (> 0).
     */
    [[nodiscard]] bool projectWorldToNdc(const Vector3& worldPoint,
                                         float& outNdcX,
                                         float& outNdcY,
                                         float& outViewDepth) const noexcept;

    /** Project an already camera-relative point (computed in double precision) to NDC [-1, 1]. */
    [[nodiscard]] bool projectRelativeToNdc(const Vector3& relPoint,
                                            float& outNdcX,
                                            float& outNdcY,
                                            float& outViewDepth) const noexcept;

    [[nodiscard]] float fovY() const noexcept { return m_fovY; }
    [[nodiscard]] float aspect() const noexcept { return m_aspect; }
    [[nodiscard]] float nearZ() const noexcept { return m_nearZ; }
    [[nodiscard]] float farZ() const noexcept { return m_farZ; }

private:
    float m_fovY = 1.04719755f; // 60 degrees
    float m_aspect = 16.0f / 9.0f;
    float m_nearZ = 0.1f;
    float m_farZ = 10000.0f;
    bool m_infiniteFarPlane = false;
};

} // namespace thengine::g3d
