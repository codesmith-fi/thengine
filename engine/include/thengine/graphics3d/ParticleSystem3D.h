#pragma once

#include "thengine/graphics3d/InstanceBatch3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"
#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Color.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace thengine {
class Texture;
}

namespace thengine::g3d {

class Mesh3D;

/** How each particle's mesh is oriented when drawn. */
enum class ParticleOrientMode3D : uint8_t {
    BillboardCamera = 0, // Camera-facing quad/mesh (typical soft sprites)
    AlignVelocity,       // +Z along velocity
    WorldFixed           // Effect orientation only
};

/** Single live particle in the shared Zero-Allocation pool (owned by ParticleSystem3D). */
struct Particle3D {
    Vector3 position{0.0f, 0.0f, 0.0f};
    Vector3 velocity{0.0f, 0.0f, 0.0f};
    Color color{255, 255, 255, 255};     // current (faded) draw color
    Color colorStart{255, 255, 255, 255}; // baked at emit
    Color colorEnd{255, 255, 255, 0};     // baked at emit (typically alpha → 0)
    float age = 0.0f;
    float maxAge = 1.0f;                 // TTL seconds (time-to-live)
    float size = 1.0f;                   // current draw size
    float sizeStart = 1.0f;
    float sizeEnd = 1.0f;
    float alphaFadeStart = 0.0f;         // normalized age [0..1] when alpha fade begins
    uint16_t effectIndex = 0;
    bool active = false;
};

/**
 * Emitter spawn descriptor (where particles come from, how hard, how long, how big).
 * Local space is relative to the owning ParticleEffect3D transform.
 * Emitters only spawn/recycle; the system owns the live particle set.
 */
struct ParticleEmitterDesc3D {
    Vector3 localPosition{0.0f, 0.0f, 0.0f};
    Vector3 localDirection{0.0f, 0.0f, 1.0f}; // unit-ish emit axis in effect local space
    float directionSpreadRad = 0.12f;
    float emitRate = 32.0f; // particles / second while emitting
    float speedMin = 10.0f;
    float speedMax = 20.0f;

    /** Time-to-live range in seconds (particle stays in sim until age >= TTL). */
    float lifeMin = 0.30f;
    float lifeMax = 0.70f;

    float sizeMin = 0.35f;
    float sizeMax = 0.85f;
    /** End size as fraction of spawn size (1 = no shrink, 0 = vanish scale). */
    float sizeEndScale = 0.45f;

    Color colorStart{255, 220, 180, 255};
    Color colorEnd{80, 140, 255, 0}; // alpha 0 → fully transparent at death

    /**
     * Normalized age [0..1] where alpha begins interpolating toward colorEnd.a.
     * 0 = fade over whole life; 0.6 = hold opacity then fade in the last 40%.
     */
    float alphaFadeStart = 0.35f;

    bool inheritEffectVelocity = true;
    bool enabled = true;

    void setTtlSeconds(float minSeconds, float maxSeconds) noexcept {
        lifeMin = minSeconds;
        lifeMax = maxSeconds;
    }
};

/**
 * One emitter inside an effect. Accumulates emission; does not own particles.
 */
class ParticleEmitter3D {
public:
    ParticleEmitterDesc3D desc{};

    void reset() noexcept { m_accum = 0.0f; }
    [[nodiscard]] float accumulator() const noexcept { return m_accum; }
    void setAccumulator(float v) noexcept { m_accum = v; }

private:
    friend class ParticleSystem3D;
    float m_accum = 0.0f;
};

/**
 * Visual + transform grouping of one or more emitters.
 * Mesh + pipeline (+ optional texture) define the polygon look / alpha blend.
 */
class ParticleEffect3D {
public:
    static constexpr size_t kMaxEmitters = 8;

    void reset() noexcept;

    void setActive(bool active) noexcept { m_active = active; }
    [[nodiscard]] bool isActive() const noexcept { return m_active; }

    void setEmitting(bool emitting) noexcept { m_emitting = emitting; }
    [[nodiscard]] bool isEmitting() const noexcept { return m_emitting; }

    void setWorldTransform(const Vector3& position,
                           const Quaternion& orientation) noexcept {
        m_position = position;
        m_orientation = orientation.normalized();
    }
    void setWorldVelocity(const Vector3& velocity) noexcept { m_worldVelocity = velocity; }

    [[nodiscard]] const Vector3& position() const noexcept { return m_position; }
    [[nodiscard]] const Quaternion& orientation() const noexcept { return m_orientation; }
    [[nodiscard]] const Vector3& worldVelocity() const noexcept { return m_worldVelocity; }

    void setOrientMode(ParticleOrientMode3D mode) noexcept { m_orientMode = mode; }
    [[nodiscard]] ParticleOrientMode3D orientMode() const noexcept { return m_orientMode; }

    /** When true, emitter/particle positions live directly in camera-relative space. */
    void setCameraRelative(bool cameraRelative) noexcept { m_cameraRelative = cameraRelative; }
    [[nodiscard]] bool isCameraRelative() const noexcept { return m_cameraRelative; }

    void setVisual(const std::shared_ptr<Mesh3D>& mesh,
                   const std::shared_ptr<Pipeline3D>& pipeline,
                   const Material3D& material = {},
                   const std::shared_ptr<Texture>& texture = nullptr) noexcept;

    [[nodiscard]] const std::shared_ptr<Mesh3D>& mesh() const noexcept { return m_mesh; }
    [[nodiscard]] const std::shared_ptr<Pipeline3D>& pipeline() const noexcept { return m_pipeline; }
    [[nodiscard]] const std::shared_ptr<Texture>& texture() const noexcept { return m_texture; }
    [[nodiscard]] const Material3D& material() const noexcept { return m_material; }

    /** Adds an emitter if capacity remains; returns pointer or nullptr. */
    ParticleEmitter3D* addEmitter(const ParticleEmitterDesc3D& desc) noexcept;
    void clearEmitters() noexcept;

    [[nodiscard]] size_t emitterCount() const noexcept { return m_emitterCount; }
    [[nodiscard]] ParticleEmitter3D& emitter(size_t index) noexcept { return m_emitters[index]; }
    [[nodiscard]] const ParticleEmitter3D& emitter(size_t index) const noexcept {
        return m_emitters[index];
    }

private:
    friend class ParticleSystem3D;

    bool m_active = false;
    bool m_emitting = false;
    bool m_cameraRelative = false;
    Vector3 m_position{0.0f, 0.0f, 0.0f};
    Quaternion m_orientation = Quaternion::identity();
    Vector3 m_worldVelocity{0.0f, 0.0f, 0.0f};
    ParticleOrientMode3D m_orientMode = ParticleOrientMode3D::BillboardCamera;

    std::shared_ptr<Mesh3D> m_mesh;
    std::shared_ptr<Pipeline3D> m_pipeline;
    std::shared_ptr<Texture> m_texture;
    Material3D m_material{};

    std::array<ParticleEmitter3D, kMaxEmitters> m_emitters{};
    size_t m_emitterCount = 0u;
};

/**
 * Build a GPU instance record for one live particle (View/cull pack helper).
 * Size baked into model scale; faded color into MeshInstance3D::color.
 */
[[nodiscard]] MeshInstance3D makeParticleInstance(
    const Particle3D& particle, const ParticleEffect3D& effect,
    const Quaternion& cameraOrientation,
    const Vector3& cameraPosition = Vector3(0.0f, 0.0f, 0.0f)) noexcept;

/**
 * General-purpose 3D particle engine:
 *   ParticleSystem3D
 *     -> ParticleEffect3D (many)
 *          -> ParticleEmitter3D (many)
 *               -> Particle3D (shared fixed pool)
 *
 * Zero heap growth after construction. Optional external force sampler
 * (e.g. gravity) applied per particle during update.
 * Draw path: frustum-cull → pack InstanceBatch3D → drawMeshInstanced (chunked).
 */
class ParticleSystem3D {
public:
    static constexpr size_t kMaxEffects = 16;

    using ForceAtFn = Vector3 (*)(const void* ctx, const Vector3& position) noexcept;

    explicit ParticleSystem3D(size_t maxParticles = 2048);

    void clear() noexcept;

    /** Acquire a free effect slot (nullptr if full). */
    ParticleEffect3D* acquireEffect() noexcept;
    void releaseEffect(ParticleEffect3D* effect) noexcept;
    /** Translate all live particles belonging to `effect` (Zero-Alloc; for camera-relative origin shifts). */
    void shiftEffectParticles(const ParticleEffect3D* effect, const Vector3& delta) noexcept;
    /** Deactivate all live particles belonging to `effect` (e.g. across jumps/teleports). */
    void clearEffectParticles(const ParticleEffect3D* effect) noexcept;

    [[nodiscard]] size_t activeParticleCount() const noexcept { return m_activeCount; }
    [[nodiscard]] size_t particleCapacity() const noexcept { return m_particles.size(); }
    [[nodiscard]] const std::vector<Particle3D>& particles() const noexcept { return m_particles; }

    /**
     * Emit from active+emitting effects, then integrate ALL live particles
     * (they keep simulating after emission stops until TTL expires).
     * When `forceAt` is non-null, `velocity += forceAt(pos) * dt` each step
     * (space gravity / custom field).
     */
    void update(float dt, ForceAtFn forceAt = nullptr, const void* forceCtx = nullptr) noexcept;

    /**
     * Pack live particles into a fixed InstanceBatch3D and issue drawMeshInstanced
     * (one/few draws per effect mesh; flush at kMaxMeshInstances3D). Zero-Alloc.
     * Caller must be inside MeshRenderer3D::begin/end.
     */
    void draw(MeshRenderer3D& renderer, const Quaternion& cameraOrientation);

    /**
     * Test/helper: pack one effect's visible particles into `batch`, flushing via
     * `onFlush` when full. Returns packed instance count (including flushed).
     * No GPU; no heap growth.
     */
    [[nodiscard]] uint32_t packEffectInstances(
        uint16_t effectIndex,
        const Quaternion& cameraOrientation,
        InstanceBatch3D& batch,
        const Frustum3D* frustum,
        const Vector3& cameraPosition,
        bool frustumCull,
        uint32_t& outFlushCount,
        void (*onFlush)(void* ctx, const MeshInstance3D* data, uint32_t count) = nullptr,
        void* flushCtx = nullptr) const noexcept;

private:
    void emitOne(ParticleEffect3D& effect,
                 const ParticleEmitterDesc3D& desc,
                 uint16_t effectIndex) noexcept;
    [[nodiscard]] size_t findInactiveParticle() const noexcept;
    [[nodiscard]] float nextFloat() noexcept;
    [[nodiscard]] float nextRange(float lo, float hi) noexcept;

    void flushBatch(MeshRenderer3D& renderer,
                    const ParticleEffect3D& effect,
                    InstanceBatch3D& batch) noexcept;

    std::vector<Particle3D> m_particles;
    size_t m_activeCount = 0u;
    std::array<ParticleEffect3D, kMaxEffects> m_effects{};
    /** Pre-reserved packer reused every draw (no per-frame heap). */
    InstanceBatch3D m_drawBatch{};
    uint32_t m_rng = 0xC0FFEEu;
};

} // namespace thengine::g3d
