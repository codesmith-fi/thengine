#pragma once

#include "thengine/graphics/LightTypes.h"
#include "thengine/graphics3d/Camera3D.h"
#include "thengine/graphics3d/Frustum3D.h"
#include "thengine/graphics3d/InstanceBatch3D.h"
#include "thengine/graphics3d/Light3D.h"
#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Color.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace thengine {
class Renderer;
class Shader;
class Texture;
}

namespace thengine::g3d {

class Mesh3D;

enum class CullMode3D {
    Back,
    Front,
    None
};

enum class PrimitiveTopology3D {
    TriangleList,
    LineList
};

enum class DepthCompareOp3D {
    Greater,        // Default for Reversed-Z opaque geometry
    GreaterOrEqual, // Skybox at far plane (z = 0.0) in Reversed-Z
    Less,
    LessOrEqual,
    Always
};

struct PipelineOptions3D {
    PrimitiveTopology3D topology = PrimitiveTopology3D::TriangleList;
    CullMode3D cullMode = CullMode3D::Back;
    bool depthTest = true;
    bool depthWrite = true;
    DepthCompareOp3D depthCompareOp = DepthCompareOp3D::Greater;
    BlendMode blendMode = BlendMode::None;
    bool hasVertexInput = true; // Set false for vertexless fullscreen passes (e.g. skybox)
    /** Second vertex buffer slot with MeshInstanceGPU (per-instance step). */
    bool instanced = false;
};

/** Opaque handle to a GPU 3D graphics pipeline (RAII). */
class Pipeline3D {
    friend class MeshRenderer3D;

public:
    ~Pipeline3D();

    Pipeline3D(const Pipeline3D&) = delete;
    Pipeline3D& operator=(const Pipeline3D&) = delete;
    Pipeline3D(Pipeline3D&&) = delete;
    Pipeline3D& operator=(Pipeline3D&&) = delete;

    [[nodiscard]] bool isValid() const noexcept;

private:
    struct Impl;
    explicit Pipeline3D(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> m_impl;
};

/**
 * Multi-spectral directional/positional stellar lighting for the 3D render pass.
 * Backward-compatible with basic 8-bit `color`/`ambientColor` callers while supporting
 * linear floating-point HDR spectra, physical stellar source radius, binary companion
 * star illumination, and hemispheric cosmic sky-bounce without consuming LightFrame3D slots.
 */
struct StarLight3D {
    Vector3 position{0.0f, 0.0f, 0.0f};
    Color color{255, 250, 235, 255};
    float intensity = 1.0f;
    Color ambientColor{28, 36, 56, 255};
    float ambientIntensity = 0.2f;

    // Optional high-precision linear spectral overrides (when useLinearColors == true)
    bool useLinearColors = false;
    Vector3 linearColor{1.0f, 0.98f, 0.92f};
    Vector3 linearAmbientColor{0.11f, 0.14f, 0.22f};
    float sourceRadius = 0.0f;    // Physical star radius for angular-diameter terminator softening
    float temperatureNorm = 0.5f; // [0 = cool M-giant/dwarf .. 1 = hot O-giant]

    // Optional binary companion star (evaluated natively in SceneFragmentUBO)
    bool hasSecondary = false;
    Vector3 secondaryPosition{0.0f, 0.0f, 0.0f};
    Vector3 secondaryLinearColor{1.0f, 0.85f, 0.65f};
    float secondaryIntensity = 0.0f;
    float secondarySourceRadius = 0.0f;

    // Optional hemispheric cosmic / sky-rim bounce (unit direction light travels)
    Vector3 skyBounceDirection{0.0f, -1.0f, 0.0f};
    Vector3 skyBounceColor{0.35f, 0.52f, 0.85f};
    float skyBounceIntensity = 0.0f;
};

/** Per-draw surface material parameters for the default lit 3D shader. */
struct Material3D {
    Color baseColor{255, 255, 255, 255};
    float emissive = 0.0f;       // > 0 for stars / engine glow
    float specular = 0.35f;      // Blinn-Phong specular strength
    float shininess = 32.0f;     // Specular exponent
    float time = 0.0f;           // Animation time passed to shader
};

/**
 * Isolated GPU-accelerated 3D mesh renderer built on SDL3 GPU.
 * Follows docs/3DEngineArchitecture.md:
 * - Reversed-Z depth buffer (D32_FLOAT, clear 0.0, GREATER)
 * - Camera-relative rendering (camera at origin, objects/lights offset by -cameraPos)
 * - Zero-allocation pre-reserved draw queue sorted by (pipeline, mesh, front-to-back)
 * - Cached pipeline + vertex/index buffer binds
 * - Scene (slot 0) vs. Object/Material (slot 1) uniform split + CPU normal matrix
 * - CPU frustum culling using Mesh3D::boundingRadius()
 */
class MeshRenderer3D {
public:
    explicit MeshRenderer3D(Renderer& renderer, size_t initialQueueCapacity = 256);
    ~MeshRenderer3D();

    MeshRenderer3D(const MeshRenderer3D&) = delete;
    MeshRenderer3D& operator=(const MeshRenderer3D&) = delete;

    [[nodiscard]] bool isReady() const noexcept;

    /** Create a custom 3D pipeline compatible with Vertex3D and the active depth format. */
    [[nodiscard]] std::shared_ptr<Pipeline3D> createPipeline(
        const std::shared_ptr<Shader>& vertexShader,
        const std::shared_ptr<Shader>& fragmentShader,
        const PipelineOptions3D& options = {});

    void setStarLight(const StarLight3D& light) noexcept { m_light = light; }
    [[nodiscard]] const StarLight3D& starLight() const noexcept { return m_light; }

    /** Clear dynamic Global/Point/Cone lights for this frame (no heap). */
    void clearLights() noexcept { m_lights.clear(); }
    /** Queue a dynamic light (false if at kMaxLights3D capacity). */
    bool addLight(const Light3D& light) noexcept { return m_lights.add(light); }
    [[nodiscard]] const LightFrame3D& lights() const noexcept { return m_lights; }

    void setSceneTime(float seconds) noexcept { m_sceneTime = seconds; }
    [[nodiscard]] float sceneTime() const noexcept { return m_sceneTime; }

    void setFrustumCullingEnabled(bool enabled) noexcept { m_frustumCullingEnabled = enabled; }
    [[nodiscard]] bool isFrustumCullingEnabled() const noexcept { return m_frustumCullingEnabled; }

    /** Active frustum after begin() — View culls into InstanceBatch3D with this. */
    [[nodiscard]] const Frustum3D& frustum() const noexcept { return m_frustum; }
    [[nodiscard]] const Vector3& cameraPosition() const noexcept { return m_camera.position; }

    /**
     * Begin collecting 3D draws for this frame (clears pre-allocated queue,
     * computes camera-relative Reversed-Z ViewProj and frustum planes).
     */
    bool begin(const Camera3D& camera, bool clearColor = true, bool clearDepth = true);

    /**
     * Queue an indexed Mesh3D for rendering. Caller must keep mesh, customPipeline,
     * and texture alive until end() completes. Custom uniform payloads (extraFragUniform,
     * extraVertUniform) are snapshotted inline into a pre-reserved Zero-Alloc arena at
     * submission time, so stack-local UBO structs are safe.
     * When extraVertUniform is non-null with extraVertSlot == 1, it replaces the
     * default ObjectVertexUBO on vertex slot 1 (used by GPU particle/starfield shaders).
     */
    void drawMesh(const Mesh3D& mesh,
                  const Matrix4x4& modelMatrix,
                  const Material3D& material = {},
                  const std::shared_ptr<Pipeline3D>& customPipeline = nullptr,
                  const void* extraFragUniform = nullptr,
                  size_t extraFragUniformSize = 0,
                  uint32_t extraFragSlot = 2,
                  const void* extraVertUniform = nullptr,
                  size_t extraVertUniformSize = 0,
                  uint32_t extraVertSlot = 1,
                  bool skipFrustumCull = false,
                  const Texture* texture = nullptr);

    /**
     * Queue an indexed Mesh3D whose `relativeModelMatrix` translation is ALREADY expressed
     * in camera-relative space (e.g. computed via double-precision `(objPosD - camPosD)`
     * before casting to float32 to prevent ULP jitter at planetary/solar-system scales).
     * When `cullRadiusOverride >= 0.0f`, uses that radius for sphere frustum culling instead
     * of `mesh.boundingRadius() * maxAxisScale(relativeModelMatrix)`.
     */
    void drawMeshCameraRelative(const Mesh3D& mesh,
                                const Matrix4x4& relativeModelMatrix,
                                const Material3D& material = {},
                                const std::shared_ptr<Pipeline3D>& customPipeline = nullptr,
                                const void* extraFragUniform = nullptr,
                                size_t extraFragUniformSize = 0,
                                uint32_t extraFragSlot = 2,
                                const void* extraVertUniform = nullptr,
                                size_t extraVertUniformSize = 0,
                                uint32_t extraVertSlot = 1,
                                bool skipFrustumCull = false,
                                const Texture* texture = nullptr,
                                float cullRadiusOverride = -1.0f);

    /**
     * Queue one GPU-instanced draw for a packed batch (View culls + packs first).
     * Copies up to kMaxMeshInstances3D records into a pre-reserved staging ring
     * (Zero-Alloc). Issues a single DrawIndexedPrimitives(numInstances) at end().
     * Requires an instanced pipeline (PipelineOptions3D::instanced = true).
     */
    void drawMeshInstanced(const Mesh3D& mesh,
                           const MeshInstance3D* instances,
                           uint32_t count,
                           const Material3D& material = {},
                           const std::shared_ptr<Pipeline3D>& customPipeline = nullptr,
                           bool cameraRelative = false,
                           const void* extraVertUniform = nullptr,
                           size_t extraVertUniformSize = 0,
                           uint32_t extraVertSlot = 1);

    /**
     * Queue a vertexless fullscreen triangle (3 vertices from gl_VertexIndex, e.g. skybox).
     * Opaque fullscreen passes sort after opaque geometry; blended fullscreen overlays
     * sort deterministically after all 3D world-space geometry in submission order.
     * Uniform payloads are snapshotted inline into the Zero-Alloc uniform arena.
     */
    void drawFullscreen(const std::shared_ptr<Pipeline3D>& pipeline,
                        const void* vertUniform = nullptr,
                        size_t vertUniformSize = 0,
                        uint32_t vertSlot = 1,
                        const void* fragUniform = nullptr,
                        size_t fragUniformSize = 0,
                        uint32_t fragSlot = 1);

    /**
     * Sort queued draws, execute the Reversed-Z color+depth GPU render pass with
     * deduplicated pipeline/texture/uniform state, and mark Renderer's clear flag so
     * subsequent 2D SpriteBatch/UI draws composite cleanly on top.
     */
    void end();

    [[nodiscard]] size_t lastDrawCount() const noexcept { return m_lastDrawCount; }
    [[nodiscard]] size_t lastCulledCount() const noexcept { return m_lastCulledCount; }
    [[nodiscard]] size_t lastPipelineSwitches() const noexcept { return m_lastPipelineSwitches; }
    [[nodiscard]] size_t lastTextureBinds() const noexcept { return m_lastTextureBinds; }
    [[nodiscard]] size_t lastUniformPushes() const noexcept { return m_lastUniformPushes; }

private:
    struct Impl;

    struct DrawCommand {
        const Pipeline3D* pipeline = nullptr;
        const Mesh3D* mesh = nullptr;
        Matrix4x4 relativeModel = Matrix4x4::identity();
        Matrix4x4 normalMatrix = Matrix4x4::identity();
        Material3D material;
        float distanceSq = 0.0f;
        uint8_t renderStage = 0; // 0=Opaque, 1=Skybox, 2=Alpha3D, 3=Additive3D, 4=FullscreenOverlay
        uint32_t submitOrder = 0;
        const void* extraFragUniform = nullptr;
        size_t extraFragUniformSize = 0;
        uint32_t extraFragSlot = 2;
        const void* extraVertUniform = nullptr;
        size_t extraVertUniformSize = 0;
        uint32_t extraVertSlot = 1;
        const Texture* texture = nullptr; // optional fragment sampler 0 (alpha/texture meshes)
        uint32_t instanceCount = 0; // 0 = non-instanced; >0 = GPU instanced draw
        uint32_t instanceStagingOffset = 0; // index into m_instanceStaging
    };

    [[nodiscard]] const void* stageUniformData(const void* src, size_t size) noexcept;

    static constexpr size_t kInstanceRingFrames = 3;

    Renderer& m_renderer;
    std::unique_ptr<Impl> m_impl;
    std::shared_ptr<Pipeline3D> m_defaultPipeline;
    std::vector<DrawCommand> m_drawQueue;
    /** Pre-reserved CPU staging for custom per-draw UBO payloads (Zero-Alloc). */
    std::vector<uint8_t> m_uniformStaging;
    size_t m_uniformStagingUsed = 0;
    uint32_t m_submitSequence = 0;
    /** Pre-reserved CPU staging for instanced draws (no per-frame heap growth). */
    std::vector<MeshInstanceGPU> m_instanceStaging;
    uint32_t m_instanceStagingUsed = 0;
    size_t m_instanceRingFrame = 0;

    Camera3D m_camera;
    Matrix4x4 m_viewProjRel = Matrix4x4::identity();
    Frustum3D m_frustum;
    StarLight3D m_light;
    LightFrame3D m_lights;
    float m_sceneTime = 0.0f;
    bool m_clearColor = true;
    bool m_clearDepth = true;
    bool m_frustumCullingEnabled = true;
    bool m_isBegun = false;

    size_t m_lastDrawCount = 0;
    size_t m_lastCulledCount = 0;
    size_t m_lastPipelineSwitches = 0;
    size_t m_lastTextureBinds = 0;
    size_t m_lastUniformPushes = 0;
};

} // namespace thengine::g3d
