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
    for (auto& p : m_particles) {
        if (p.isAlive) {
            p.position.x += p.velocity.x * deltaTime;
            p.position.y += p.velocity.y * deltaTime;
            p.lifetime -= deltaTime;
            if (p.lifetime <= 0.0f) {
                p.isAlive = false;
            }
        }
    }
}

void ParticleSystem::render(SpriteBatch& spriteBatch, std::shared_ptr<Texture> particleTexture) {
    if (!particleTexture) return;

    for (const auto& p : m_particles) {
        if (p.isAlive) {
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
}

void ParticleSystem::emit(const Vector2& position, const Vector2& velocity, const Color& color, float scale, float lifetime, float renderOffsetX, float renderOffsetY, float height) {
    size_t count = m_particles.size();
    for (size_t i = 0; i < count; ++i) {
        size_t idx = (m_poolIndex + i) % count;
        if (!m_particles[idx].isAlive) {
            m_particles[idx].position = position;
            m_particles[idx].velocity = velocity;
            m_particles[idx].color = color;
            m_particles[idx].scale = scale;
            m_particles[idx].lifetime = lifetime;
            m_particles[idx].maxLifetime = lifetime;
            m_particles[idx].isAlive = true;
            m_particles[idx].renderOffsetX = renderOffsetX;
            m_particles[idx].renderOffsetY = renderOffsetY;
            m_particles[idx].height = height;

            m_poolIndex = (idx + 1) % count;
            return;
        }
    }
}

void ParticleSystem::clear() {
    for (auto& p : m_particles) {
        p.isAlive = false;
    }
    m_poolIndex = 0;
}

size_t ParticleSystem::getActiveParticleCount() const {
    size_t count = 0;
    for (const auto& p : m_particles) {
        if (p.isAlive) {
            count++;
        }
    }
    return count;
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

void ParticleSystem::render3D(Renderer3D& renderer, std::shared_ptr<Texture> particleTexture, std::function<bool(float x, float y)> isVisiblePred) {
    if (!particleTexture) return;

    for (const auto& p : m_particles) {
        if (p.isAlive) {
            if (isVisiblePred && !isVisiblePred(p.position.x, p.position.y)) {
                continue;
            }
            Vector3 pos(p.position.x, p.height, p.position.y);
            Vector2 size(p.scale, p.scale);
            renderer.drawBillboard(pos, size, particleTexture, p.color, p.renderOffsetX, p.renderOffsetY);
        }
    }
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace thengine
