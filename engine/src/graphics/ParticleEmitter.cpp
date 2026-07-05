#include "thengine/graphics/ParticleEmitter.h"
#include "thengine/graphics/ParticleSystem.h"
#include <cstdlib>
#include <cmath>

namespace thengine {

// Base class helper functions
float ParticleEmitter::randomFloat(float min, float max) const {
    if (min >= max) return min;
    float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return min + r * (max - min);
}

Color ParticleEmitter::randomColor(const Color& min, const Color& max) const {
    float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return Color(
        static_cast<std::uint8_t>(min.r + r * (max.r - min.r)),
        static_cast<std::uint8_t>(min.g + r * (max.g - min.g)),
        static_cast<std::uint8_t>(min.b + r * (max.b - min.b)),
        static_cast<std::uint8_t>(min.a + r * (max.a - min.a))
    );
}

Vector2 ParticleEmitter::randomVelocity() const {
    return Vector2(
        randomFloat(m_minVelocity.x, m_maxVelocity.x),
        randomFloat(m_minVelocity.y, m_maxVelocity.y)
    );
}

ParticleEmitter::ParticleEmitter()
    : m_position{0.0f, 0.0f}
    , m_minVelocity{-50.0f, -50.0f}
    , m_maxVelocity{50.0f, 50.0f}
    , m_minColor{255, 255, 255, 255}
    , m_maxColor{255, 255, 255, 255}
    , m_minLifespan(0.5f)
    , m_maxLifespan(1.5f)
    , m_minScale(1.0f)
    , m_maxScale(3.0f)
    , m_emissionRate(0.0f)
    , m_accumulator(0.0f)
    , m_emitterLifetime(0.0f)
    , m_timeElapsed(0.0f)
    , m_isTimed(false)
    , m_isActive(true)
    , m_isOneShot(false)
    , m_burstCount(0)
    , m_hasBurst(false) {
}

void ParticleEmitter::setOneShot(int burstCount) {
    m_isOneShot = true;
    m_burstCount = burstCount;
    m_hasBurst = false;
}

bool ParticleEmitter::isFinished() const {
    if (m_isActive) return false;
    
    if (m_isOneShot) {
        return m_hasBurst;
    }
    
    if (m_isTimed) {
        return m_timeElapsed >= m_emitterLifetime;
    }
    
    return false;
}

void ParticleEmitter::update(float deltaTime, ParticleSystem& particleSystem) {
    if (!m_isActive) return;

    // Handle timer
    if (m_isTimed) {
        m_timeElapsed += deltaTime;
        if (m_timeElapsed >= m_emitterLifetime) {
            m_isActive = false;
            return;
        }
    }

    if (m_isOneShot) {
        if (!m_hasBurst) {
            for (int i = 0; i < m_burstCount; ++i) {
                Vector2 spawnPos, spawnVel;
                getSpawnPositionAndVelocity(spawnPos, spawnVel);
                
                Color color = randomColor(m_minColor, m_maxColor);
                float scale = randomFloat(m_minScale, m_maxScale);
                float lifespan = randomFloat(m_minLifespan, m_maxLifespan);
                particleSystem.emit(spawnPos, spawnVel, color, scale, lifespan, m_renderOffsetX, m_renderOffsetY, m_height);
            }
            m_hasBurst = true;
            if (!m_isTimed) {
                m_isActive = false;
            }
        }
    } else {
        // Continuous emission
        if (m_emissionRate > 0.0f) {
            m_accumulator += deltaTime;
            float timePerParticle = 1.0f / m_emissionRate;
            while (m_accumulator >= timePerParticle) {
                Vector2 spawnPos, spawnVel;
                getSpawnPositionAndVelocity(spawnPos, spawnVel);

                Color color = randomColor(m_minColor, m_maxColor);
                float scale = randomFloat(m_minScale, m_maxScale);
                float lifespan = randomFloat(m_minLifespan, m_maxLifespan);
                particleSystem.emit(spawnPos, spawnVel, color, scale, lifespan, m_renderOffsetX, m_renderOffsetY, m_height);

                m_accumulator -= timePerParticle;
            }
        }
    }
}

// --- Subclass PointEmitter ---

void PointEmitter::getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) {
    outPosition = m_position;
    outVelocity = randomVelocity();
}

// --- Subclass CircleEmitter ---

CircleEmitter::CircleEmitter(float radius, DirectionMode mode)
    : m_radius(radius)
    , m_mode(mode) {
}

void CircleEmitter::getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) {
    float angle = randomFloat(0.0f, 6.2831853f); // 2 * pi
    Vector2 dir(std::cos(angle), std::sin(angle));
    outPosition = m_position + dir * m_radius;

    float speed = randomFloat(m_minSpeed, m_maxSpeed);
    if (m_mode == DirectionMode::Outward) {
        outVelocity = dir * speed;
    } else if (m_mode == DirectionMode::Inward) {
        outVelocity = dir * -speed;
    } else { // Random
        outVelocity = randomVelocity();
    }
}

// --- Subclass LineEmitter ---

LineEmitter::LineEmitter(const Vector2& start, const Vector2& end, DirectionMode mode)
    : m_start(start)
    , m_end(end)
    , m_mode(mode) {
}

void LineEmitter::getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) {
    float t = randomFloat(0.0f, 1.0f);
    outPosition = m_start + (m_end - m_start) * t;

    float speed = randomFloat(m_minSpeed, m_maxSpeed);
    if (m_mode == DirectionMode::Up) {
        outVelocity = Vector2(0.0f, -speed);
    } else if (m_mode == DirectionMode::Down) {
        outVelocity = Vector2(0.0f, speed);
    } else if (m_mode == DirectionMode::Normal) {
        Vector2 lineDir = m_end - m_start;
        float len = lineDir.length();
        if (len > 0.0f) {
            Vector2 normal(-lineDir.y / len, lineDir.x / len);
            if (std::rand() % 2 == 0) {
                normal = normal * -1.0f;
            }
            outVelocity = normal * speed;
        } else {
            outVelocity = randomVelocity();
        }
    } else { // Random
        outVelocity = randomVelocity();
    }
}

} // namespace thengine
