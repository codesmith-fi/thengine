#pragma once
#include <vector>
#include <memory>
#include "thengine/graphics/ParticleEmitter.h"

namespace thengine {

class ParticleSystem;

class ParticleEffect {
public:
    ParticleEffect() = default;
    virtual ~ParticleEffect() = default;

    ParticleEffect(const ParticleEffect& other);
    ParticleEffect& operator=(const ParticleEffect& other);
    ParticleEffect(ParticleEffect&& other) noexcept = default;
    ParticleEffect& operator=(ParticleEffect&& other) noexcept = default;

    void update(float deltaTime, ParticleSystem& particleSystem);
    
    void addEmitter(const ParticleEmitter& emitter) { m_emitters.push_back(emitter.clone()); }
    const std::vector<std::unique_ptr<ParticleEmitter>>& getEmitters() const { return m_emitters; }
    
    void setPosition(const Vector2& pos);
    
    void setRenderOffset(float x, float y) {
        for (auto& emitter : m_emitters) {
            if (emitter) {
                emitter->setRenderOffset(x, y);
            }
        }
    }
 
    void setHeight(float h) {
        for (auto& emitter : m_emitters) {
            if (emitter) {
                emitter->setHeight(h);
            }
        }
    }

    bool isFinished() const;

private:
    std::vector<std::unique_ptr<ParticleEmitter>> m_emitters;
};

} // namespace thengine
