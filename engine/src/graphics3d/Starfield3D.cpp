#include "thengine/graphics3d/Starfield3D.h"
#include "thengine/DebugLogger.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"
#include "thengine/graphics3d/Vertex3D.h"
#include "thengine/math/Matrix4x4.h"

#include <cstdint>
#include <vector>

namespace thengine::g3d {

namespace {

// Deterministic xorshift32 PRNG for reproducible starfield distribution
uint32_t nextRand(uint32_t& state) noexcept {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

float rand01(uint32_t& state) noexcept {
    return static_cast<float>(nextRand(state) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

} // namespace

Starfield3D::Starfield3D(Renderer& renderer,
                         MeshRenderer3D& meshRenderer,
                         const StarfieldConfig3D& config)
    : m_config(config) {
    const uint32_t count = (m_config.particleCount > 0) ? m_config.particleCount : 1500;
    std::vector<Vertex3D> vertices;
    std::vector<uint32_t> indices;
    vertices.reserve(static_cast<size_t>(count) * 2);
    indices.reserve(static_cast<size_t>(count) * 2);

    uint32_t rng = (m_config.seed != 0) ? m_config.seed : 0x5A17D057u;

    for (uint32_t i = 0; i < count; ++i) {
        const Vector3 seedPos(
            rand01(rng) * m_config.boxSize,
            rand01(rng) * m_config.boxSize,
            rand01(rng) * m_config.boxSize
        );
        const float brightness = 0.42f + rand01(rng) * 0.58f;

        // Subtle star tint: mostly crisp blue-white, some pure white, occasional pale gold
        const float tintRoll = rand01(rng);
        float cr = 0.78f, cg = 0.90f, cb = 1.00f;
        if (tintRoll < 0.55f) {
            cr = 0.62f; cg = 0.86f; cb = 1.00f; // cool cyan-blue
        } else if (tintRoll < 0.85f) {
            cr = 0.92f; cg = 0.96f; cb = 1.00f; // crisp white
        } else {
            cr = 1.00f; cg = 0.92f; cb = 0.76f; // warm pale yellow
        }

        const uint32_t base = static_cast<uint32_t>(vertices.size());

        Vertex3D head;
        head.position = seedPos;
        head.normal = Vector3(0.0f, brightness, 1.0f); // isTail = 0.0
        head.localPos = seedPos;
        head.r = cr; head.g = cg; head.b = cb; head.a = 0.95f;

        Vertex3D tail = head;
        tail.normal.x = 1.0f; // isTail = 1.0

        vertices.push_back(head);
        vertices.push_back(tail);
        indices.push_back(base);
        indices.push_back(base + 1);
    }

    m_mesh = Mesh3D::create(renderer, std::move(vertices), std::move(indices));

    auto vert = Shader::loadFromFile(renderer, "assets/shaders/3d/spacedust.vert", 0, 2);
    auto frag = Shader::loadFromFile(renderer, "assets/shaders/3d/spacedust.frag", 0, 0);
    if (vert && frag) {
        PipelineOptions3D opts;
        opts.topology = PrimitiveTopology3D::LineList;
        opts.cullMode = CullMode3D::None;
        opts.depthTest = true;
        opts.depthWrite = false;
        opts.depthCompareOp = DepthCompareOp3D::Greater;
        opts.blendMode = BlendMode::Additive;
        m_pipeline = meshRenderer.createPipeline(vert, frag, opts);
    } else {
        LOG_WARN() << "Starfield3D: failed to load assets/shaders/3d/spacedust.{vert,frag}";
    }
}

bool Starfield3D::isReady() const noexcept {
    return m_mesh && m_mesh->isUploaded() && m_pipeline && m_pipeline->isValid();
}

void Starfield3D::draw(MeshRenderer3D& meshRenderer,
                       const Vector3& cameraWorldPos,
                       const Vector3& shipVelocity) noexcept {
    if (!isReady()) {
        return;
    }

    m_ubo.cameraPosBoxSize[0] = cameraWorldPos.x;
    m_ubo.cameraPosBoxSize[1] = cameraWorldPos.y;
    m_ubo.cameraPosBoxSize[2] = cameraWorldPos.z;
    m_ubo.cameraPosBoxSize[3] = m_config.boxSize;

    m_ubo.velocityStreak[0] = shipVelocity.x;
    m_ubo.velocityStreak[1] = shipVelocity.y;
    m_ubo.velocityStreak[2] = shipVelocity.z;
    m_ubo.velocityStreak[3] = m_config.streakFactor;

    m_ubo.streakLimits[0] = m_config.minStreakLength;
    m_ubo.streakLimits[1] = m_config.maxStreakLength;
    m_ubo.streakLimits[2] = m_config.nearFadeDistance;
    m_ubo.streakLimits[3] = m_config.edgeFadeRatio;

    meshRenderer.drawMesh(*m_mesh,
                          Matrix4x4::identity(),
                          Material3D{},
                          m_pipeline,
                          nullptr, 0, 2,
                          &m_ubo, sizeof(m_ubo), 1,
                          /*skipFrustumCull=*/true);
}

} // namespace thengine::g3d
