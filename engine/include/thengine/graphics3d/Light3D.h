#pragma once

#include "thengine/graphics3d/Frustum3D.h"
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Color.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace thengine::g3d {

/** Generic 3D light kinds for MeshRenderer3D scene lighting (Zero-Alloc). */
enum class LightType3D : uint8_t {
    Global = 0, // directional (sun / star)
    Point = 1,  // omnidirectional with range falloff
    Cone = 2    // spotlight with inner/outer cone angles
};

inline constexpr std::size_t kMaxLights3D = 8;

/**
 * Fixed, POD light descriptor. View/Controller fill these each frame;
 * MeshRenderer3D packs them into a fixed Scene UBO (no heap).
 */
struct Light3D {
    LightType3D type = LightType3D::Point;
    bool enabled = true;
    /** When true, `position` is already camera-relative (avoids AU-scale float32 ULP loss). */
    bool cameraRelative = false;
    Vector3 position{0.0f, 0.0f, 0.0f};   // Point / Cone origin (world or camera-relative)
    Vector3 direction{0.0f, 0.0f, -1.0f}; // Global & Cone forward (world, unit)
    Color color{255, 255, 255, 255};
    float intensity = 1.0f;
    float range = 50.0f;           // Point / Cone useful distance
    float attenuation = 1.0f;      // falloff sharpness (>= 0)
    float innerConeAngleRad = 0.20f;
    float outerConeAngleRad = 0.55f;
};

/** Fixed-capacity light list for one render frame. */
struct LightFrame3D {
    std::array<Light3D, kMaxLights3D> lights{};
    uint8_t count = 0;

    void clear() noexcept { count = 0; }

    [[nodiscard]] bool full() const noexcept { return count >= kMaxLights3D; }

    /** Returns false when the frame is already at capacity (no heap growth). */
    bool add(const Light3D &light) noexcept {
        if (full() || !light.enabled) {
            return false;
        }
        lights[count++] = light;
        return true;
    }
};

[[nodiscard]] inline Light3D makeGlobalLight(const Vector3 &direction, const Color &color,
                                             float intensity) noexcept {
    Light3D L;
    L.type = LightType3D::Global;
    L.direction = direction.normalized();
    L.color = color;
    L.intensity = intensity;
    L.range = 0.0f;
    return L;
}

[[nodiscard]] inline Light3D makePointLight(const Vector3 &position, const Color &color,
                                            float intensity, float range,
                                            float attenuation = 1.0f) noexcept {
    Light3D L;
    L.type = LightType3D::Point;
    L.position = position;
    L.color = color;
    L.intensity = intensity;
    L.range = range;
    L.attenuation = attenuation;
    return L;
}

[[nodiscard]] inline Light3D makeConeLight(const Vector3 &position, const Vector3 &direction,
                                           const Color &color, float intensity, float range,
                                           float innerAngleRad, float outerAngleRad,
                                           float attenuation = 1.0f) noexcept {
    Light3D L;
    L.type = LightType3D::Cone;
    L.position = position;
    L.direction = direction.normalized();
    L.color = color;
    L.intensity = intensity;
    L.range = range;
    L.attenuation = attenuation;
    L.innerConeAngleRad = innerAngleRad;
    L.outerConeAngleRad = outerAngleRad > innerAngleRad ? outerAngleRad : (innerAngleRad + 0.05f);
    return L;
}

/** Distance attenuation in [0,1] for Point/Cone (Zero-Alloc, deterministic). */
[[nodiscard]] inline float lightDistanceAttenuation(float distance, float range,
                                                    float attenuation) noexcept {
    if (range <= 1.0e-4f) {
        return 0.0f;
    }
    const float t = distance / range;
    if (t >= 1.0f) {
        return 0.0f;
    }
    const float fall = 1.0f - t;
    const float exp = attenuation < 0.0f ? 0.0f : attenuation;
    // pow via exp2 for stability; keep simple polynomial for Zero-Alloc CPU tests
    float a = fall * fall;
    if (exp > 1.0f) {
        a *= fall;
    }
    if (exp > 2.0f) {
        a *= fall;
    }
    return a;
}

/**
 * True if the light can affect anything in the current view:
 * Global always; Point/Cone when their range sphere intersects the frustum
 * (camera-relative). Used by View to budget kMaxLights3D without silent waste.
 */
[[nodiscard]] inline bool lightVolumeVisible(const Light3D &light, const Vector3 &cameraPos,
                                             const Frustum3D &frustum) noexcept {
    if (!light.enabled) {
        return false;
    }
    if (light.type == LightType3D::Global) {
        return true;
    }
    const Vector3 rel = light.cameraRelative
                            ? light.position
                            : Vector3(light.position.x - cameraPos.x,
                                      light.position.y - cameraPos.y,
                                      light.position.z - cameraPos.z);
    const float radius = light.range > 0.5f ? light.range : 0.5f;
    return frustum.intersectsSphere(rel, radius);
}

/** Add light only when visible and capacity remains (Zero-Alloc; no heap). */
inline bool tryAddVisibleLight(LightFrame3D &frame, const Light3D &light,
                               const Vector3 &cameraPos, const Frustum3D &frustum) noexcept {
    if (!lightVolumeVisible(light, cameraPos, frustum)) {
        return false;
    }
    return frame.add(light);
}

/** Spotlight cone factor in [0,1] from angle between -dir and light→fragment. */
[[nodiscard]] inline float lightConeFactor(float cosTheta, float innerAngleRad,
                                           float outerAngleRad) noexcept {
    const float cosInner = std::cos(innerAngleRad);
    const float cosOuter = std::cos(outerAngleRad);
    if (cosTheta >= cosInner) {
        return 1.0f;
    }
    if (cosTheta <= cosOuter) {
        return 0.0f;
    }
    const float denom = cosInner - cosOuter;
    if (std::fabs(denom) < 1.0e-6f) {
        return 0.0f;
    }
    const float x = (cosTheta - cosOuter) / denom;
    return x * x * (3.0f - 2.0f * x);
}

} // namespace thengine::g3d
