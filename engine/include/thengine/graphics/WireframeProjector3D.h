#pragma once

#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"

#include <vector>

namespace thengine {

class VectorBatch;

/**
 * Generic 3D-to-2D perspective wireframe projector for VectorBatch.
 * Uses right-handed camera space (+X right, +Y up, +Z forward) with
 * near-plane clipping and optional depth-based alpha/brightness attenuation.
 */
class WireframeProjector3D {
public:
    void setCamera(const Vector3& position, const Quaternion& orientation);
    void setPerspective(float fovYRadians, float nearZ, float farZ,
                        float viewportWidth, float viewportHeight);

    [[nodiscard]] const Vector3& cameraPosition() const noexcept { return m_camPos; }
    [[nodiscard]] const Quaternion& cameraOrientation() const noexcept { return m_camOri; }
    [[nodiscard]] float nearZ() const noexcept { return m_nearZ; }
    [[nodiscard]] float farZ() const noexcept { return m_farZ; }

    [[nodiscard]] Vector3 worldToCamera(const Vector3& worldPos) const;

    [[nodiscard]] bool projectPoint(const Vector3& worldPos, Vector2& outScreen,
                                    float* outDepth = nullptr) const;

    [[nodiscard]] bool clipAndProjectSegment(const Vector3& aWorld,
                                             const Vector3& bWorld,
                                             Vector2& outA, Vector2& outB,
                                             float* outAvgDepth = nullptr) const;

    void drawLine3D(VectorBatch& batch, const Vector3& aWorld,
                    const Vector3& bWorld, float thickness, Color color,
                    bool depthFade = true) const;

    void drawPolyline3D(VectorBatch& batch, const std::vector<Vector3>& points,
                        float thickness, Color color, bool closed = false,
                        bool depthFade = true) const;

    void drawFilledPolygon3D(VectorBatch& batch,
                             const std::vector<Vector3>& worldPts,
                             const Color& fillColor) const;

    void drawShadedPolygon3D(VectorBatch& batch,
                             const std::vector<Vector3>& worldPts,
                             const Color& baseColor,
                             float headlightRange = 36.0f) const;

    void drawWireBox3D(VectorBatch& batch, const Vector3& center,
                       const Quaternion& rotation, const Vector3& halfExtents,
                       float thickness, Color color,
                       bool depthFade = true) const;

    void drawWireOctahedron3D(VectorBatch& batch, const Vector3& center,
                              const Quaternion& rotation, float radius,
                              float thickness, Color color,
                              bool depthFade = true) const;

private:
    [[nodiscard]] Vector2 camToScreen(const Vector3& camPos) const;
    [[nodiscard]] Color applyDepthFade(Color base, float depth) const;

    Vector3 m_camPos{0.0f, 0.0f, 0.0f};
    Quaternion m_camOri = Quaternion::identity();
    Quaternion m_camConj = Quaternion::identity();

    float m_fovY = 1.22173f; // ~70 deg
    float m_nearZ = 0.15f;
    float m_farZ = 180.0f;
    float m_viewW = 1280.0f;
    float m_viewH = 720.0f;
    float m_focal = 514.0f;
};

} // namespace thengine
