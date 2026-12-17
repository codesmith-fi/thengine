#pragma once

#include "thengine/primitives/Vector2.h"
#include "thengine/math/Matrix4.h"
#include <algorithm>
#include <cstdint>

namespace thengine {

struct Camera2D {
private:
    Vector2 m_position = { 0.0f, 0.0f };
    float m_rotation = 0.0f;
    float m_zoom = 1.0f;

    /** Screen-shake trauma in [0, 1]; squared when sampling offset. */
    float m_trauma = 0.0f;
    float m_traumaDecay = 1.65f;
    float m_maxShake = 32.0f;
    Vector2 m_shakeOffset = { 0.0f, 0.0f };
    uint32_t m_shakeRng = 0xC0FFEEu;

    mutable bool m_isDirty = true;
    mutable Matrix4 m_cachedTransform;
    mutable float m_lastScreenWidth = 0.0f;
    mutable float m_lastScreenHeight = 0.0f;

    [[nodiscard]] float nextShakeRand() noexcept {
        m_shakeRng = m_shakeRng * 1664525u + 1013904223u;
        return (static_cast<float>((m_shakeRng >> 8) & 0x00FFFFFFu) /
                16777215.0f) *
                   2.0f -
               1.0f;
    }

    [[nodiscard]] Vector2 effectivePosition() const noexcept {
        return Vector2(m_position.x + m_shakeOffset.x,
                       m_position.y + m_shakeOffset.y);
    }

public:
    void setPosition(const Vector2& pos) { m_position = pos; m_isDirty = true; }
    const Vector2& getPosition() const { return m_position; }
    
    void setRotation(float rot) { m_rotation = rot; m_isDirty = true; }
    float getRotation() const { return m_rotation; }
    
    void setZoom(float z) { m_zoom = z; m_isDirty = true; }
    float getZoom() const { return m_zoom; }

    /** Accumulate camera trauma (clamped to [0, 1]). */
    void addTrauma(float amount) noexcept {
        m_trauma = std::clamp(m_trauma + amount, 0.0f, 1.0f);
        m_isDirty = true;
    }

    [[nodiscard]] float getTrauma() const noexcept { return m_trauma; }

    void setTraumaDecay(float perSecond) noexcept {
        m_traumaDecay = std::max(0.0f, perSecond);
    }

    void setMaxShake(float worldUnits) noexcept {
        m_maxShake = std::max(0.0f, worldUnits);
    }

    /**
     * Decay trauma and resample the shake offset for this frame.
     * Call once per update after follow/position logic.
     */
    void updateTrauma(float deltaTime) noexcept {
        m_trauma = std::max(0.0f, m_trauma - m_traumaDecay * deltaTime);
        if (m_trauma > 1.0e-4f) {
            const float shake = m_trauma * m_trauma;
            m_shakeOffset.x = nextShakeRand() * m_maxShake * shake;
            m_shakeOffset.y = nextShakeRand() * m_maxShake * shake;
        } else {
            m_trauma = 0.0f;
            m_shakeOffset.x = 0.0f;
            m_shakeOffset.y = 0.0f;
        }
        m_isDirty = true;
    }

    [[nodiscard]] const Vector2 &getShakeOffset() const noexcept {
        return m_shakeOffset;
    }

    /**
     * Convert a screen-space pixel position to world coordinates.
     * Inverse of getTransform(screenWidth, screenHeight) for 2D points.
     */
    [[nodiscard]] Vector2 screenToWorld(float screenX, float screenY,
                                        float screenWidth,
                                        float screenHeight) const {
        // Undo viewport centering.
        float x = screenX - screenWidth * 0.5f;
        float y = screenY - screenHeight * 0.5f;

        // Undo camera rotation.
        const float c = std::cos(-m_rotation);
        const float s = std::sin(-m_rotation);
        const float rx = x * c - y * s;
        const float ry = x * s + y * c;

        // Undo zoom. Use shaken position so aim matches the rendered view.
        const float invZoom = (std::abs(m_zoom) > 1e-6f) ? (1.0f / m_zoom) : 1.0f;
        const Vector2 eye = effectivePosition();
        return Vector2(rx * invZoom + eye.x, ry * invZoom + eye.y);
    }

    /** Inverse of screenToWorld — for world-space HUD labels on the main view. */
    [[nodiscard]] Vector2 worldToScreen(float worldX, float worldY,
                                        float screenWidth,
                                        float screenHeight) const {
        const Vector2 eye = effectivePosition();
        const float z = (std::abs(m_zoom) > 1e-6f) ? m_zoom : 1.0f;
        const float dx = (worldX - eye.x) * z;
        const float dy = (worldY - eye.y) * z;
        const float c = std::cos(m_rotation);
        const float s = std::sin(m_rotation);
        const float x = dx * c - dy * s;
        const float y = dx * s + dy * c;
        return Vector2(x + screenWidth * 0.5f, y + screenHeight * 0.5f);
    }

    [[nodiscard]] Vector2 worldToScreen(const Vector2 &worldPos,
                                        float screenWidth,
                                        float screenHeight) const {
        return worldToScreen(worldPos.x, worldPos.y, screenWidth, screenHeight);
    }

    [[nodiscard]] Vector2 worldToScreen(const Vector2 &worldPos) const {
        return worldToScreen(worldPos.x, worldPos.y,
                             m_lastScreenWidth > 0.0f ? m_lastScreenWidth : 1280.0f,
                             m_lastScreenHeight > 0.0f ? m_lastScreenHeight : 720.0f);
    }

    Matrix4 getTransform(float screenWidth, float screenHeight) const {
        if (screenWidth != m_lastScreenWidth || screenHeight != m_lastScreenHeight) {
            m_isDirty = true;
            m_lastScreenWidth = screenWidth;
            m_lastScreenHeight = screenHeight;
        }

        if (m_isDirty) {
            const Vector2 eye = effectivePosition();
            // Translate world coordinates by negative (shaken) camera position
            Matrix4 translation = Matrix4::createTranslation(-eye.x, -eye.y);
            
            // Scale/zoom and rotate
            Matrix4 scale = Matrix4::createScale(m_zoom, m_zoom);
            Matrix4 rotationMat = Matrix4::createRotationZ(m_rotation);
            
            // Offset center of screen viewport back
            Matrix4 viewportCenter = Matrix4::createTranslation(screenWidth * 0.5f, screenHeight * 0.5f);

            // Transform is applied right-to-left: translation -> scale -> rotation -> viewportCenter
            m_cachedTransform = viewportCenter * rotationMat * scale * translation;
            m_isDirty = false;
        }
        return m_cachedTransform;
    }

    [[nodiscard]] bool isVisible(const Vector2& worldPos,
                                 const Vector2& size,
                                 float rotationVal,
                                 const Vector2& origin,
                                 const Matrix4& viewMat,
                                 float screenWidth,
                                 float screenHeight) const noexcept {
        float w = size.x;
        float h = size.y;
        float ox = origin.x * w;
        float oy = origin.y * h;

        float c = std::cos(rotationVal);
        float s = std::sin(rotationVal);

        auto transformLocalToWorld = [&](float lx, float ly) noexcept {
            float rx = lx * c - ly * s;
            float ry = lx * s + ly * c;
            return Vector2(worldPos.x + rx, worldPos.y + ry);
        };

        Vector2 p0 = transformLocalToWorld(-ox, -oy);
        Vector2 p1 = transformLocalToWorld(w - ox, -oy);
        Vector2 p2 = transformLocalToWorld(-ox, h - oy);
        Vector2 p3 = transformLocalToWorld(w - ox, h - oy);

        // Transform the four corners into view space using the passed viewMat
        auto transformWorldToView = [&](const Vector2& pt) noexcept {
            float x = pt.x * viewMat.m[0] + pt.y * viewMat.m[4] + viewMat.m[12];
            float y = pt.x * viewMat.m[1] + pt.y * viewMat.m[5] + viewMat.m[13];
            return Vector2(x, y);
        };

        Vector2 v0 = transformWorldToView(p0);
        Vector2 v1 = transformWorldToView(p1);
        Vector2 v2 = transformWorldToView(p2);
        Vector2 v3 = transformWorldToView(p3);

        // Find the bounding box of the transformed corners in view space
        float minX = std::min({v0.x, v1.x, v2.x, v3.x});
        float maxX = std::max({v0.x, v1.x, v2.x, v3.x});
        float minY = std::min({v0.y, v1.y, v2.y, v3.y});
        float maxY = std::max({v0.y, v1.y, v2.y, v3.y});

        // Check if the view-space bounding box intersects the viewport bounds [0, screenWidth] x [0, screenHeight]
        return !(maxX < 0.0f || minX > screenWidth || maxY < 0.0f || minY > screenHeight);
    }
};

} // namespace thengine
