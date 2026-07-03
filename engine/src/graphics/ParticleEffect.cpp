#include "thengine/graphics/ParticleEffect.h"
#include "thengine/graphics/ParticleSystem.h"

namespace thengine {

ParticleEffect::ParticleEffect(const ParticleEffect& other) {
    for (const auto& emitter : other.m_emitters) {
        if (emitter) {
            m_emitters.push_back(emitter->clone());
        }
    }
}

ParticleEffect& ParticleEffect::operator=(const ParticleEffect& other) {
    if (this != &other) {
        m_emitters.clear();
        for (const auto& emitter : other.m_emitters) {
            if (emitter) {
                m_emitters.push_back(emitter->clone());
            }
        }
    }
    return *this;
}

void ParticleEffect::update(float deltaTime, ParticleSystem& particleSystem) {
    for (auto& emitter : m_emitters) {
        if (emitter) {
            emitter->update(deltaTime, particleSystem);
        }
    }
}

void ParticleEffect::setPosition(const Vector2& pos) {
    for (auto& emitter : m_emitters) {
        if (emitter) {
            emitter->setPosition(pos);
        }
    }
}

bool ParticleEffect::isFinished() const {
    for (const auto& emitter : m_emitters) {
        if (emitter && !emitter->isFinished()) {
            return false;
        }
    }
    return true;
}

} // namespace thengine
