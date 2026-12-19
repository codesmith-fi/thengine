#include "thengine/graphics/ParticleSystem.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/Renderer3D.h"

namespace thengine {

ParticleSystem::ParticleSystem(size_t maxParticles)
    : m_poolIndex(0) {
    m_particles.resize(maxParticles);
}

void ParticleSystem::update(float deltaTime) {
    // Compact active pool in [0, m_poolIndex) via swap-and-pop.
    size_t i = 0;
    while (i < m_poolIndex) {
        auto& p = m_particles[i];
        p.position.x += p.velocity.x * deltaTime;
        p.position.y += p.velocity.y * deltaTime;
        p.lifetime -= deltaTime;
        if (p.lifetime <= 0.0f) {
            --m_poolIndex;
            if (i < m_poolIndex) {
                m_particles[i] = m_particles[m_poolIndex];
            }
            m_particles[m_poolIndex].isAlive = false;
            continue;
        }
        ++i;
    }
}

void ParticleSystem::render(SpriteBatch& spriteBatch, std::shared_ptr<Texture> particleTexture) {
    if (!particleTexture || m_poolIndex == 0) return;

    for (size_t i = 0; i < m_poolIndex; ++i) {
        const auto& p = m_particles[i];
        // Draw using the provided texture centered on the particle's position
        spriteBatch.draw(
            particleTexture,
            p.position,
            Vector2(p.scale, p.scale),
            0.0f,
            Vector2(0.5f, 0.5f), // Center origin
            p.color,
            0.15f // Depth layer: in front of entities
        );
    }
}

void ParticleSystem::emit(const Vector2& position, const Vector2& velocity, const Color& color, float scale, float lifetime, float renderOffsetX, float renderOffsetY, float height) {
    if (m_poolIndex >= m_particles.size()) {
        return;
    }
    auto& p = m_particles[m_poolIndex++];
    p.position = position;
    p.velocity = velocity;
    p.color = color;
    p.scale = scale;
    p.lifetime = lifetime;
    p.maxLifetime = lifetime;
    p.isAlive = true;
    p.renderOffsetX = renderOffsetX;
    p.renderOffsetY = renderOffsetY;
    p.height = height;
}

void ParticleSystem::clear() {
    for (size_t i = 0; i < m_poolIndex; ++i) {
        m_particles[i].isAlive = false;
    }
    m_poolIndex = 0;
}

size_t ParticleSystem::getActiveParticleCount() const {
    return m_poolIndex;
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

void ParticleSystem::render3D(Renderer3D& renderer, std::shared_ptr<Texture> particleTexture, std::function<bool(float x, float y)> isVisiblePred) {
    if (!particleTexture || m_poolIndex == 0) return;

    for (size_t i = 0; i < m_poolIndex; ++i) {
        const auto& p = m_particles[i];
        if (isVisiblePred && !isVisiblePred(p.position.x, p.position.y)) {
            continue;
        }
        Vector3 pos(p.position.x, p.height, p.position.y);
        Vector2 size(p.scale, p.scale);
        renderer.drawBillboard(pos, size, particleTexture, p.color, p.renderOffsetX, p.renderOffsetY);
    }
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace thengine
