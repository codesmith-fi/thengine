#include "thengine/graphics/WireframeProjector3D.h"
#include "thengine/graphics/VectorBatch.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace thengine {

void WireframeProjector3D::setCamera(const Vector3& position,
                                     const Quaternion& orientation) {
    m_camPos = position;
    m_camOri = orientation.normalized();
    m_camConj = m_camOri.conjugate();
}

void WireframeProjector3D::setPerspective(float fovYRadians, float nearZ,
                                          float farZ, float viewportWidth,
                                          float viewportHeight) {
    m_fovY = std::clamp(fovYRadians, 0.15f, 2.8f);
    m_nearZ = std::max(0.01f, nearZ);
    m_farZ = std::max(m_nearZ + 1.0f, farZ);
    m_viewW = std::max(1.0f, viewportWidth);
    m_viewH = std::max(1.0f, viewportHeight);
    m_focal = (m_viewH * 0.5f) / std::tan(m_fovY * 0.5f);
}

Vector3 WireframeProjector3D::worldToCamera(const Vector3& worldPos) const {
    return m_camConj.rotate(worldPos - m_camPos);
}

Vector2 WireframeProjector3D::camToScreen(const Vector3& camPos) const {
    const float invZ = m_focal / std::max(m_nearZ, camPos.z);
    return Vector2(m_viewW * 0.5f + camPos.x * invZ,
                   m_viewH * 0.5f - camPos.y * invZ);
}

Color WireframeProjector3D::applyDepthFade(Color base, float depth) const {
    const float range = std::max(10.0f, m_farZ * 0.48f);
    const float r = std::max(0.0f, depth - m_nearZ) / range;
    const float atten = 1.0f / (1.0f + r * r * 2.4f);
    return Color(
        static_cast<uint8_t>(std::clamp(base.r * (0.18f + 0.82f * atten), 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(base.g * (0.18f + 0.82f * atten), 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(base.b * (0.18f + 0.82f * atten), 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(base.a * atten, 0.0f, 255.0f)));
}

bool WireframeProjector3D::projectPoint(const Vector3& worldPos,
                                        Vector2& outScreen,
                                        float* outDepth) const {
    const Vector3 cam = worldToCamera(worldPos);
    if (cam.z < m_nearZ || cam.z > m_farZ) {
        return false;
    }
    outScreen = camToScreen(cam);
    if (outDepth) {
        *outDepth = cam.z;
    }
    return true;
}

bool WireframeProjector3D::clipAndProjectSegment(const Vector3& aWorld,
                                                 const Vector3& bWorld,
                                                 Vector2& outA, Vector2& outB,
                                                 float* outAvgDepth) const {
    Vector3 a = worldToCamera(aWorld);
    Vector3 b = worldToCamera(bWorld);

    if (a.z < m_nearZ && b.z < m_nearZ) {
        return false;
    }
    if (a.z > m_farZ && b.z > m_farZ) {
        return false;
    }

    if (a.z < m_nearZ) {
        const float t = (m_nearZ - a.z) / (b.z - a.z);
        a = a + (b - a) * t;
        a.z = m_nearZ;
    } else if (b.z < m_nearZ) {
        const float t = (m_nearZ - b.z) / (a.z - b.z);
        b = b + (a - b) * t;
        b.z = m_nearZ;
    }

    outA = camToScreen(a);
    outB = camToScreen(b);
    if (outAvgDepth) {
        *outAvgDepth = 0.5f * (a.z + b.z);
    }
    return true;
}

void WireframeProjector3D::drawLine3D(VectorBatch& batch,
                                      const Vector3& aWorld,
                                      const Vector3& bWorld, float thickness,
                                      Color color, bool depthFade) const {
    Vector2 sa, sb;
    float depth = 0.0f;
    if (!clipAndProjectSegment(aWorld, bWorld, sa, sb, &depth)) {
        return;
    }
    const Color c = depthFade ? applyDepthFade(color, depth) : color;
    batch.drawLine(sa, sb, thickness, c);
}

void WireframeProjector3D::drawPolyline3D(VectorBatch& batch,
                                          const std::vector<Vector3>& points,
                                          float thickness, Color color,
                                          bool closed, bool depthFade) const {
    if (points.size() < 2) {
        return;
    }
    const size_t count = closed ? points.size() : (points.size() - 1);
    for (size_t i = 0; i < count; ++i) {
        const Vector3& a = points[i];
        const Vector3& b = points[(i + 1) % points.size()];
        drawLine3D(batch, a, b, thickness, color, depthFade);
    }
}

void WireframeProjector3D::drawFilledPolygon3D(
    VectorBatch& batch, const std::vector<Vector3>& worldPts,
    const Color& fillColor) const {
    if (worldPts.size() < 3) {
        return;
    }

    // Transform to camera space and clip against near plane (z >= m_nearZ)
    // and far plane check (skip only if all vertices are beyond farZ).
    constexpr size_t kStackMaxVerts = 32;
    if (worldPts.size() + 2 <= kStackMaxVerts) {
        std::array<Vector3, kStackMaxVerts> camPts{};
        bool anyInsideFar = false;
        const size_t n = worldPts.size();
        for (size_t i = 0; i < n; ++i) {
            const Vector3 cp = worldToCamera(worldPts[i]);
            if (cp.z <= m_farZ) {
                anyInsideFar = true;
            }
            camPts[i] = cp;
        }
        if (!anyInsideFar) {
            return;
        }

        std::array<Vector3, kStackMaxVerts> clipped{};
        size_t clippedCount = 0;
        for (size_t i = 0; i < n; ++i) {
            const Vector3& a = camPts[i];
            const Vector3& b = camPts[(i + 1) % n];
            const bool aIn = (a.z >= m_nearZ);
            const bool bIn = (b.z >= m_nearZ);

            if (aIn && bIn) {
                if (clippedCount < kStackMaxVerts) clipped[clippedCount++] = b;
            } else if (aIn && !bIn) {
                const float dz = b.z - a.z;
                const float t = (std::abs(dz) > 1.0e-6f) ? ((m_nearZ - a.z) / dz) : 0.0f;
                Vector3 inter = a + (b - a) * std::clamp(t, 0.0f, 1.0f);
                inter.z = m_nearZ;
                if (clippedCount < kStackMaxVerts) clipped[clippedCount++] = inter;
            } else if (!aIn && bIn) {
                const float dz = b.z - a.z;
                const float t = (std::abs(dz) > 1.0e-6f) ? ((m_nearZ - a.z) / dz) : 0.0f;
                Vector3 inter = a + (b - a) * std::clamp(t, 0.0f, 1.0f);
                inter.z = m_nearZ;
                if (clippedCount < kStackMaxVerts) clipped[clippedCount++] = inter;
                if (clippedCount < kStackMaxVerts) clipped[clippedCount++] = b;
            }
        }

        if (clippedCount < 3) {
            return;
        }

        std::array<Vector2, kStackMaxVerts> screenPts{};
        for (size_t i = 0; i < clippedCount; ++i) {
            screenPts[i] = camToScreen(clipped[i]);
        }
        batch.fillPolygon(screenPts.data(), clippedCount, fillColor);
        return;
    }

    std::vector<Vector3> clipped;
    clipped.reserve(worldPts.size() + 2);

    bool anyInsideFar = false;
    std::vector<Vector3> camPts;
    camPts.reserve(worldPts.size());
    for (const auto& wp : worldPts) {
        const Vector3 cp = worldToCamera(wp);
        if (cp.z <= m_farZ) {
            anyInsideFar = true;
        }
        camPts.push_back(cp);
    }
    if (!anyInsideFar) {
        return;
    }

    const size_t n = camPts.size();
    for (size_t i = 0; i < n; ++i) {
        const Vector3& a = camPts[i];
        const Vector3& b = camPts[(i + 1) % n];
        const bool aIn = (a.z >= m_nearZ);
        const bool bIn = (b.z >= m_nearZ);

        if (aIn && bIn) {
            clipped.push_back(b);
        } else if (aIn && !bIn) {
            const float dz = b.z - a.z;
            const float t = (std::abs(dz) > 1.0e-6f) ? ((m_nearZ - a.z) / dz) : 0.0f;
            Vector3 inter = a + (b - a) * std::clamp(t, 0.0f, 1.0f);
            inter.z = m_nearZ;
            clipped.push_back(inter);
        } else if (!aIn && bIn) {
            const float dz = b.z - a.z;
            const float t = (std::abs(dz) > 1.0e-6f) ? ((m_nearZ - a.z) / dz) : 0.0f;
            Vector3 inter = a + (b - a) * std::clamp(t, 0.0f, 1.0f);
            inter.z = m_nearZ;
            clipped.push_back(inter);
            clipped.push_back(b);
        }
    }

    if (clipped.size() < 3) {
        return;
    }

    std::vector<Vector2> screenPts;
    screenPts.reserve(clipped.size());
    for (const auto& cp : clipped) {
        screenPts.push_back(camToScreen(cp));
    }
    batch.fillPolygon(screenPts, fillColor);
}

void WireframeProjector3D::drawShadedPolygon3D(
    VectorBatch& batch, const std::vector<Vector3>& worldPts,
    const Color& baseColor, float headlightRange) const {
    if (worldPts.size() < 3) {
        return;
    }

    Vector3 centroid(0.0f, 0.0f, 0.0f);
    for (const auto& wp : worldPts) {
        centroid += wp;
    }
    centroid *= (1.0f / static_cast<float>(worldPts.size()));

    const Vector3 e1 = worldPts[1] - worldPts[0];
    const Vector3 e2 = worldPts[2] - worldPts[0];
    const Vector3 crossN = e1.cross(e2);
    const float nLenSq = crossN.lengthSquared();
    float facing = 0.55f;
    if (nLenSq > 1.0e-6f) {
        const Vector3 normal = crossN * (1.0f / std::sqrt(nLenSq));
        const Vector3 toCam = (m_camPos - centroid).normalized();
        facing = std::clamp(std::abs(normal.dot(toCam)), 0.15f, 1.0f);
    }

    const Vector3 camCentroid = worldToCamera(centroid);
    const float viewZ = std::max(0.0f, camCentroid.z);
    const float r = viewZ / std::max(1.0f, headlightRange);
    const float depthAtten = 1.0f / (1.0f + r * r * 2.4f);
    const float intensity = std::clamp(facing * depthAtten, 0.0f, 1.0f);

    const Color shaded(
        static_cast<uint8_t>(std::clamp(baseColor.r * intensity, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(baseColor.g * intensity, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(baseColor.b * intensity, 0.0f, 255.0f)),
        255);

    drawFilledPolygon3D(batch, worldPts, shaded);
}

void WireframeProjector3D::drawWireBox3D(VectorBatch& batch,
                                         const Vector3& center,
                                         const Quaternion& rotation,
                                         const Vector3& halfExtents,
                                         float thickness, Color color,
                                         bool depthFade) const {
    const std::array<Vector3, 8> local = {
        Vector3(-halfExtents.x, -halfExtents.y, -halfExtents.z),
        Vector3( halfExtents.x, -halfExtents.y, -halfExtents.z),
        Vector3( halfExtents.x,  halfExtents.y, -halfExtents.z),
        Vector3(-halfExtents.x,  halfExtents.y, -halfExtents.z),
        Vector3(-halfExtents.x, -halfExtents.y,  halfExtents.z),
        Vector3( halfExtents.x, -halfExtents.y,  halfExtents.z),
        Vector3( halfExtents.x,  halfExtents.y,  halfExtents.z),
        Vector3(-halfExtents.x,  halfExtents.y,  halfExtents.z),
    };
    std::array<Vector3, 8> world;
    for (size_t i = 0; i < 8; ++i) {
        world[i] = center + rotation.rotate(local[i]);
    }
    static constexpr std::array<std::pair<int, int>, 12> kEdges = {{
        {0, 1}, {1, 2}, {2, 3}, {3, 0},
        {4, 5}, {5, 6}, {6, 7}, {7, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7},
    }};
    for (const auto& e : kEdges) {
        drawLine3D(batch, world[e.first], world[e.second], thickness, color, depthFade);
    }
}

void WireframeProjector3D::drawWireOctahedron3D(VectorBatch& batch,
                                                const Vector3& center,
                                                const Quaternion& rotation,
                                                float radius, float thickness,
                                                Color color,
                                                bool depthFade) const {
    const std::array<Vector3, 6> local = {
        Vector3(0.0f,  radius, 0.0f),
        Vector3(0.0f, -radius, 0.0f),
        Vector3( radius, 0.0f, 0.0f),
        Vector3(-radius, 0.0f, 0.0f),
        Vector3(0.0f, 0.0f,  radius),
        Vector3(0.0f, 0.0f, -radius),
    };
    std::array<Vector3, 6> world;
    for (size_t i = 0; i < 6; ++i) {
        world[i] = center + rotation.rotate(local[i]);
    }
    static constexpr std::array<std::pair<int, int>, 12> kEdges = {{
        {0, 2}, {0, 3}, {0, 4}, {0, 5},
        {1, 2}, {1, 3}, {1, 4}, {1, 5},
        {2, 4}, {4, 3}, {3, 5}, {5, 2},
    }};
    for (const auto& e : kEdges) {
        drawLine3D(batch, world[e.first], world[e.second], thickness, color, depthFade);
    }
}

} // namespace thengine
