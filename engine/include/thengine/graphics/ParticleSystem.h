#pragma once
#include <vector>
#include <memory>
#include <functional>
#include "thengine/graphics/Particle.h"

namespace thengine {

class SpriteBatch;
class Texture;
class Renderer3D;

class ParticleSystem {
public:
    explicit ParticleSystem(size_t maxParticles = 10000);
    ~ParticleSystem() = default;

    // Tick active particles
    void update(float deltaTime);

    // Batch draw active particles using spriteBatch
    void render(SpriteBatch& spriteBatch, std::shared_ptr<Texture> particleTexture = nullptr);
    [[deprecated("Use thengine::g3d::ParticleSystem3D instead")]]
    void render3D(Renderer3D& renderer, std::shared_ptr<Texture> particleTexture = nullptr, std::function<bool(float x, float y)> isVisiblePred = nullptr);

    // Spawn a particle into the pool
    void emit(const Vector2& position, const Vector2& velocity, const Color& color, float scale, float lifetime, float renderOffsetX = 0.0f, float renderOffsetY = 0.0f, float height = 12.0f);

    // Clear all active particles
    void clear();

    size_t getActiveParticleCount() const;
    size_t getMaxParticles() const { return m_particles.size(); }

private:
    std::vector<Particle> m_particles;
    size_t m_poolIndex;
};

} // namespace thengine
