#include "thengine/graphics3d/ParticleSystem3D.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics/Texture.h"
#include "thengine/math/Math.h"

#include <algorithm>
#include <cmath>

namespace thengine::g3d {

namespace {

Vector3 safeNormalize(const Vector3& v, const Vector3& fallback) noexcept {
    const float lenSq = v.lengthSquared();
    if (lenSq < 1.0e-12f) {
        return fallback;
    }
    return v * (1.0f / std::sqrt(lenSq));
}

uint8_t lerpU8(uint8_t a, uint8_t b, float t) noexcept {
    const float u = std::clamp(t, 0.0f, 1.0f);
    return static_cast<uint8_t>(std::lround(static_cast<float>(a) +
                                            (static_cast<float>(b) - static_cast<float>(a)) * u));
}

Color lerpColor(const Color& a, const Color& b, float t) noexcept {
    return Color(lerpU8(a.r, b.r, t), lerpU8(a.g, b.g, t), lerpU8(a.b, b.b, t), lerpU8(a.a, b.a, t));
}

float smoothstep01(float edge0, float edge1, float x) noexcept {
    if (edge1 <= edge0) {
        return x >= edge1 ? 1.0f : 0.0f;
    }
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void applyLifetimeFade(Particle3D& p) noexcept {
    if (p.maxAge <= 1.0e-6f) {
        return;
    }
    const float life = std::clamp(p.age / p.maxAge, 0.0f, 1.0f);

    // RGB fades over full TTL; alpha holds until alphaFadeStart then eases to colorEnd.a
    const Color rgb = lerpColor(p.colorStart, p.colorEnd, life);
    const float alphaT = smoothstep01(p.alphaFadeStart, 1.0f, life);
    const uint8_t alpha = lerpU8(p.colorStart.a, p.colorEnd.a, alphaT);
    p.color = Color(rgb.r, rgb.g, rgb.b, alpha);

    const float sizeT = life;
    p.size = p.sizeStart + (p.sizeEnd - p.sizeStart) * sizeT;
}

} // namespace

void ParticleEffect3D::reset() noexcept {
    m_active = false;
    m_emitting = false;
    m_cameraRelative = false;
    m_position = Vector3(0.0f, 0.0f, 0.0f);
    m_orientation = Quaternion::identity();
    m_worldVelocity = Vector3(0.0f, 0.0f, 0.0f);
    m_orientMode = ParticleOrientMode3D::BillboardCamera;
    m_mesh.reset();
    m_pipeline.reset();
    m_texture.reset();
    m_material = Material3D{};
    clearEmitters();
}

void ParticleEffect3D::setVisual(const std::shared_ptr<Mesh3D>& mesh,
                                 const std::shared_ptr<Pipeline3D>& pipeline,
                                 const Material3D& material,
                                 const std::shared_ptr<Texture>& texture) noexcept {
    m_mesh = mesh;
    m_pipeline = pipeline;
    m_material = material;
    m_texture = texture;
}

ParticleEmitter3D* ParticleEffect3D::addEmitter(const ParticleEmitterDesc3D& desc) noexcept {
    if (m_emitterCount >= kMaxEmitters) {
        return nullptr;
    }
    ParticleEmitter3D& slot = m_emitters[m_emitterCount++];
    slot.desc = desc;
    slot.reset();
    return &slot;
}

void ParticleEffect3D::clearEmitters() noexcept {
    for (size_t i = 0; i < m_emitterCount; ++i) {
        m_emitters[i].reset();
        m_emitters[i].desc = ParticleEmitterDesc3D{};
    }
    m_emitterCount = 0u;
}

ParticleSystem3D::ParticleSystem3D(size_t maxParticles) {
    m_particles.resize(std::max<size_t>(1u, maxParticles));
    clear();
}

void ParticleSystem3D::clear() noexcept {
    for (Particle3D& p : m_particles) {
        p.active = false;
        p.age = 0.0f;
    }
    m_activeCount = 0u;
    for (ParticleEffect3D& fx : m_effects) {
        fx.reset();
    }
    m_rng = 0xC0FFEEu;
}

ParticleEffect3D* ParticleSystem3D::acquireEffect() noexcept {
    for (ParticleEffect3D& fx : m_effects) {
        if (!fx.isActive()) {
            fx.reset();
            fx.setActive(true);
            return &fx;
        }
    }
    return nullptr;
}

void ParticleSystem3D::releaseEffect(ParticleEffect3D* effect) noexcept {
    if (!effect) {
        return;
    }
    effect->reset();
}

void ParticleSystem3D::shiftEffectParticles(const ParticleEffect3D* effect,
                                            const Vector3& delta) noexcept {
    if (!effect) {
        return;
    }
    const ptrdiff_t idx = effect - m_effects.data();
    if (idx < 0 || static_cast<size_t>(idx) >= kMaxEffects) {
        return;
    }
    const uint16_t ei = static_cast<uint16_t>(idx);
    for (size_t i = 0u; i < m_activeCount; ++i) {
        Particle3D& p = m_particles[i];
        if (p.effectIndex == ei) {
            p.position = p.position + delta;
        }
    }
}

void ParticleSystem3D::clearEffectParticles(const ParticleEffect3D* effect) noexcept {
    if (!effect) {
        return;
    }
    const ptrdiff_t idx = effect - m_effects.data();
    if (idx < 0 || static_cast<size_t>(idx) >= kMaxEffects) {
        return;
    }
    const uint16_t ei = static_cast<uint16_t>(idx);
    size_t i = 0u;
    while (i < m_activeCount) {
        if (m_particles[i].effectIndex == ei) {
            --m_activeCount;
            if (i < m_activeCount) {
                m_particles[i] = m_particles[m_activeCount];
            }
            m_particles[m_activeCount].active = false;
        } else {
            ++i;
        }
    }
}

float ParticleSystem3D::nextFloat() noexcept {
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return static_cast<float>(m_rng & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

float ParticleSystem3D::nextRange(float lo, float hi) noexcept {
    return lo + (hi - lo) * nextFloat();
}

size_t ParticleSystem3D::findInactiveParticle() const noexcept {
    return (m_activeCount < m_particles.size()) ? m_activeCount : m_particles.size();
}

void ParticleSystem3D::emitOne(ParticleEffect3D& effect,
                               const ParticleEmitterDesc3D& desc,
                               uint16_t effectIndex) noexcept {
    const size_t slot = findInactiveParticle();
    if (slot >= m_particles.size()) {
        return;
    }

    const Quaternion ori = effect.orientation();
    const Vector3 localDir = safeNormalize(desc.localDirection, Vector3(0.0f, 0.0f, 1.0f));

    // Build a local basis around emit direction for conical spread
    Vector3 tangent = localDir.cross(Vector3(0.0f, 1.0f, 0.0f));
    if (tangent.lengthSquared() < 1.0e-8f) {
        tangent = localDir.cross(Vector3(1.0f, 0.0f, 0.0f));
    }
    tangent = safeNormalize(tangent, Vector3(1.0f, 0.0f, 0.0f));
    const Vector3 bitangent = safeNormalize(localDir.cross(tangent), Vector3(0.0f, 0.0f, 1.0f));

    const float spread = desc.directionSpreadRad;
    const Vector3 jitteredLocal = safeNormalize(
        localDir + tangent * nextRange(-spread, spread) + bitangent * nextRange(-spread, spread),
        localDir);

    const Vector3 worldPos = effect.position() + ori.rotate(desc.localPosition);
    const Vector3 worldDir = ori.rotate(jitteredLocal);
    const float speed = nextRange(desc.speedMin, desc.speedMax);

    Particle3D& p = m_particles[slot];
    p.position = worldPos;
    p.velocity = worldDir * speed;
    if (desc.inheritEffectVelocity) {
        p.velocity = p.velocity + effect.worldVelocity();
    }
    p.age = 0.0f;
    p.maxAge = std::max(1.0e-4f, nextRange(desc.lifeMin, desc.lifeMax)); // TTL
    p.sizeStart = nextRange(desc.sizeMin, desc.sizeMax);
    p.sizeEnd = p.sizeStart * std::clamp(desc.sizeEndScale, 0.0f, 2.0f);
    p.size = p.sizeStart;
    p.colorStart = desc.colorStart;
    p.colorEnd = desc.colorEnd;
    p.color = desc.colorStart;
    p.alphaFadeStart = std::clamp(desc.alphaFadeStart, 0.0f, 1.0f);
    p.effectIndex = effectIndex;
    p.active = true;
    ++m_activeCount;
}

void ParticleSystem3D::update(float dt, ForceAtFn forceAt, const void* forceCtx) noexcept {
    if (dt <= 0.0f) {
        return;
    }

    for (size_t ei = 0; ei < kMaxEffects; ++ei) {
        ParticleEffect3D& fx = m_effects[ei];
        if (!fx.isActive() || !fx.isEmitting()) {
            for (size_t i = 0; i < fx.emitterCount(); ++i) {
                fx.emitter(i).setAccumulator(0.0f);
            }
            continue;
        }

        for (size_t i = 0; i < fx.emitterCount(); ++i) {
            ParticleEmitter3D& emitter = fx.emitter(i);
            const ParticleEmitterDesc3D& desc = emitter.desc;
            if (!desc.enabled || desc.emitRate <= 0.0f) {
                continue;
            }
            emitter.m_accum += desc.emitRate * dt;
            while (emitter.m_accum >= 1.0f && m_activeCount < m_particles.size()) {
                emitter.m_accum -= 1.0f;
                emitOne(fx, desc, static_cast<uint16_t>(ei));
            }
            if (m_activeCount >= m_particles.size()) {
                emitter.m_accum = std::min(emitter.m_accum, 1.0f);
            }
        }
    }

    size_t i = 0u;
    while (i < m_activeCount) {
        Particle3D& p = m_particles[i];
        if (forceAt && p.effectIndex < kMaxEffects && !m_effects[p.effectIndex].isCameraRelative()) {
            p.velocity = p.velocity + forceAt(forceCtx, p.position) * dt;
        }
        p.position = p.position + p.velocity * dt;
        p.age += dt;

        if (p.age >= p.maxAge || p.maxAge <= 1.0e-6f) {
            --m_activeCount;
            if (i < m_activeCount) {
                m_particles[i] = m_particles[m_activeCount];
            }
            m_particles[m_activeCount].active = false;
            continue;
        }

        applyLifetimeFade(p);
        ++i;
    }
}

MeshInstance3D makeParticleInstance(const Particle3D& particle,
                                    const ParticleEffect3D& effect,
                                    const Quaternion& cameraOrientation,
                                    const Vector3& cameraPosition) noexcept {
    Quaternion orient = effect.orientation();
    switch (effect.orientMode()) {
        case ParticleOrientMode3D::BillboardCamera:
            orient = cameraOrientation.normalized();
            break;
        case ParticleOrientMode3D::AlignVelocity: {
            const Vector3 dir = safeNormalize(particle.velocity, Vector3(0.0f, 0.0f, 1.0f));
            const float yaw = std::atan2(dir.x, dir.z);
            const float pitch = -std::asin(std::clamp(dir.y, -1.0f, 1.0f));
            const Quaternion qYaw = Quaternion::fromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), yaw);
            const Quaternion qPitch =
                Quaternion::fromAxisAngle(Vector3(1.0f, 0.0f, 0.0f), pitch);
            orient = (qYaw * qPitch).normalized();
            break;
        }
        case ParticleOrientMode3D::WorldFixed:
            break;
    }

    float half = std::max(particle.size, 1.0e-4f);
    const float dx = particle.position.x - cameraPosition.x;
    const float dy = particle.position.y - cameraPosition.y;
    const float dz = particle.position.z - cameraPosition.z;
    const float viewDist = std::sqrt(std::max(dx * dx + dy * dy + dz * dz, 1.0e-8f));
    // Hard NDC size clamp (~0.045): never let a thruster billboard subtend half the frame.
    constexpr float kMaxQuadNdc = 0.045f;
    constexpr float kApproxTanHalfFovY = 0.577f; // ~60° FOV fallback
    const float maxHalf = kMaxQuadNdc * viewDist * kApproxTanHalfFovY;
    half = std::min(half, std::max(maxHalf, 1.0e-4f));

    float nearFade = 1.0f;
    if (viewDist < 18.0f) {
        nearFade = std::clamp((viewDist - 4.0f) / 14.0f, 0.0f, 1.0f);
    }

    MeshInstance3D inst;
    inst.model = Matrix4x4::createTranslation(particle.position.x, particle.position.y,
                                              particle.position.z) *
                 orient.toMatrix4x4() * Matrix4x4::createScale(half, half, half);

    // Fold effect material tint into instance color (shader: inColor * mat.baseColor).
    const Material3D& mat = effect.material();
    const int a =
        static_cast<int>(static_cast<float>((static_cast<int>(mat.baseColor.a) *
                                             static_cast<int>(particle.color.a)) /
                                            255) *
                         nearFade);
    inst.color = Color(
        static_cast<uint8_t>((static_cast<int>(mat.baseColor.r) * static_cast<int>(particle.color.r)) /
                             255),
        static_cast<uint8_t>((static_cast<int>(mat.baseColor.g) * static_cast<int>(particle.color.g)) /
                             255),
        static_cast<uint8_t>((static_cast<int>(mat.baseColor.b) * static_cast<int>(particle.color.b)) /
                             255),
        static_cast<uint8_t>(std::clamp(a, 0, 255)));
    return inst;
}

void ParticleSystem3D::flushBatch(MeshRenderer3D& renderer,
                                  const ParticleEffect3D& effect,
                                  InstanceBatch3D& batch) noexcept {
    if (batch.empty() || !effect.mesh() || !effect.pipeline()) {
        batch.clear();
        return;
    }
    // Material RGB stays white; tint lives in instance color. Keep emissive/shininess.
    Material3D mat = effect.material();
    mat.baseColor = Color(255, 255, 255, 255);
    renderer.drawMeshInstanced(*effect.mesh(), batch.data(), batch.size(), mat, effect.pipeline(),
                               effect.isCameraRelative());
    batch.clear();
}

uint32_t ParticleSystem3D::packEffectInstances(
    uint16_t effectIndex,
    const Quaternion& cameraOrientation,
    InstanceBatch3D& batch,
    const Frustum3D* frustum,
    const Vector3& cameraPosition,
    bool frustumCull,
    uint32_t& outFlushCount,
    void (*onFlush)(void* ctx, const MeshInstance3D* data, uint32_t count),
    void* flushCtx) const noexcept {
    outFlushCount = 0;
    uint32_t packed = 0;
    if (effectIndex >= kMaxEffects) {
        return 0;
    }
    const ParticleEffect3D& fx = m_effects[effectIndex];
    if (!fx.isActive()) {
        return 0;
    }

    const Quaternion camOri = cameraOrientation.normalized();
    auto flush = [&]() {
        if (batch.empty()) {
            return;
        }
        ++outFlushCount;
        if (onFlush) {
            onFlush(flushCtx, batch.data(), batch.size());
        }
        packed += batch.size();
        batch.clear();
    };

    for (size_t pi = 0u; pi < m_activeCount; ++pi) {
        const Particle3D& p = m_particles[pi];
        if (p.effectIndex != effectIndex) {
            continue;
        }
        if (frustumCull && frustum) {
            const Vector3 rel(p.position.x - cameraPosition.x, p.position.y - cameraPosition.y,
                              p.position.z - cameraPosition.z);
            if (!frustum->intersectsSphere(rel, std::max(p.size, 1.0e-4f))) {
                continue;
            }
        }

        const MeshInstance3D inst = makeParticleInstance(p, fx, camOri, cameraPosition);
        if (inst.color.a < 2) {
            continue;
        }
        if (!batch.tryPush(inst)) {
            flush();
            (void)batch.tryPush(inst);
        }
    }
    if (!batch.empty()) {
        flush();
    }
    return packed;
}

void ParticleSystem3D::draw(MeshRenderer3D& renderer, const Quaternion& cameraOrientation) {
    if (m_activeCount == 0u) {
        return;
    }
    const Quaternion camOri = cameraOrientation.normalized();
    const bool cull = renderer.isFrustumCullingEnabled();
    const Frustum3D& frustum = renderer.frustum();
    const Vector3& camPos = renderer.cameraPosition();

    for (uint16_t ei = 0; ei < static_cast<uint16_t>(kMaxEffects); ++ei) {
        const ParticleEffect3D& fx = m_effects[ei];
        if (!fx.isActive() || !fx.mesh() || !fx.pipeline()) {
            continue;
        }

        const Vector3 effCamPos = fx.isCameraRelative() ? Vector3(0.0f, 0.0f, 0.0f) : camPos;
        m_drawBatch.clear();
        for (size_t pi = 0u; pi < m_activeCount; ++pi) {
            const Particle3D& p = m_particles[pi];
            if (p.effectIndex != ei) {
                continue;
            }
            if (cull) {
                const Vector3 rel(p.position.x - effCamPos.x, p.position.y - effCamPos.y,
                                  p.position.z - effCamPos.z);
                if (!frustum.intersectsSphere(rel, std::max(p.size, 1.0e-4f))) {
                    continue;
                }
            }

            const MeshInstance3D inst = makeParticleInstance(p, fx, camOri, effCamPos);
            if (inst.color.a < 2) {
                continue;
            }
            if (!m_drawBatch.tryPush(inst)) {
                flushBatch(renderer, fx, m_drawBatch);
                (void)m_drawBatch.tryPush(inst);
            }
        }
        flushBatch(renderer, fx, m_drawBatch);
    }
}

} // namespace thengine::g3d
