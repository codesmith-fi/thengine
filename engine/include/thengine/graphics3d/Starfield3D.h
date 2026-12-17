#pragma once

#include "thengine/math/Vector3.h"

#include <cstdint>
#include <memory>

namespace thengine {
class Renderer;
}

namespace thengine::g3d {

class Mesh3D;
class MeshRenderer3D;
class Pipeline3D;

struct StarfieldConfig3D {
    uint32_t particleCount = 1500;
    float boxSize = 180.0f;
    float streakFactor = 0.085f;
    float minStreakLength = 0.22f;
    float maxStreakLength = 9.5f;
    float nearFadeDistance = 4.0f;
    float edgeFadeRatio = 0.18f;
    uint32_t seed = 0x5A17D057u;
};

/**
 * GPU-driven 3D space dust / starfield volume with velocity-aligned speed streaks.
 * Static vertex/index buffer uploaded once at initialization; zero per-frame allocations
 * and zero CPU particle updates. Depth-tested (Reversed-Z) with depthWrite = false and
 * additive blending so streaks properly pass behind opaque planets, stations, and ships.
 */
class Starfield3D {
public:
    Starfield3D(Renderer& renderer,
                MeshRenderer3D& meshRenderer,
                const StarfieldConfig3D& config = {});
    ~Starfield3D() = default;

    Starfield3D(const Starfield3D&) = delete;
    Starfield3D& operator=(const Starfield3D&) = delete;

    [[nodiscard]] bool isReady() const noexcept;

    /** Submit the entire 1500-particle starfield in a single GPU LINELIST draw call. */
    void draw(MeshRenderer3D& meshRenderer,
              const Vector3& cameraWorldPos,
              const Vector3& shipVelocity) noexcept;

private:
    // std140 layout matching assets/shaders/3d/spacedust.vert (set = 1, binding = 1)
    struct SpaceDustUBO {
        float cameraPosBoxSize[4];
        float velocityStreak[4];
        float streakLimits[4];
    };

    StarfieldConfig3D m_config;
    SpaceDustUBO m_ubo{};
    std::shared_ptr<Mesh3D> m_mesh;
    std::shared_ptr<Pipeline3D> m_pipeline;
};

} // namespace thengine::g3d
