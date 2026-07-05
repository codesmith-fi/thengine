#pragma once
#include "thengine/primitives/Vector2.h"
#include "thengine/primitives/Color.h"
#include <vector>
#include <memory>

namespace thengine {

class ParticleSystem;

class ParticleEmitter {
public:
    ParticleEmitter();
    virtual ~ParticleEmitter() = default;

    void update(float deltaTime, ParticleSystem& particleSystem);

    // Config setters
    void setPosition(const Vector2& pos) { m_position = pos; }
    const Vector2& getPosition() const { return m_position; }

    void setEmissionRate(float rate) { m_emissionRate = rate; }
    void setLifespanRange(float minLife, float maxLife) { m_minLifespan = minLife; m_maxLifespan = maxLife; }
    void setVelocityRange(const Vector2& minVel, const Vector2& maxVel) { m_minVelocity = minVel; m_maxVelocity = maxVel; }
    void setColorRange(const Color& minCol, const Color& maxCol) { m_minColor = minCol; m_maxColor = maxCol; }
    void setScaleRange(float minScale, float maxScale) { m_minScale = minScale; m_maxScale = maxScale; }
    void setEmitterLifetime(float lifetime) { m_emitterLifetime = lifetime; m_isTimed = true; }
    void setOneShot(int burstCount);

    bool isFinished() const;
    bool isActive() const { return m_isActive; }
    void setActive(bool active) { m_isActive = active; }

    void setRenderOffset(float x, float y) { m_renderOffsetX = x; m_renderOffsetY = y; }
    float getRenderOffsetX() const { return m_renderOffsetX; }
    float getRenderOffsetY() const { return m_renderOffsetY; }

    void setHeight(float h) { m_height = h; }
    float getHeight() const { return m_height; }

    // Polymorphic duplication support (virtual copy constructor idiom)
    virtual std::unique_ptr<ParticleEmitter> clone() const = 0;

protected:
    virtual void getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) = 0;

    float randomFloat(float min, float max) const;
    Color randomColor(const Color& min, const Color& max) const;
    Vector2 randomVelocity() const;

    Vector2 m_position = {0.0f, 0.0f};
    float m_renderOffsetX = 0.0f;
    float m_renderOffsetY = 0.0f;
    float m_height = 12.0f;

    // Shared spawn ranges
    Vector2 m_minVelocity = {-50.0f, -50.0f};
    Vector2 m_maxVelocity = {50.0f, 50.0f};
    Color m_minColor = {255, 255, 255, 255};
    Color m_maxColor = {255, 255, 255, 255};
    float m_minLifespan = 0.5f;
    float m_maxLifespan = 1.5f;
    float m_minScale = 1.0f;
    float m_maxScale = 3.0f;

private:
    float m_emissionRate = 0.0f;
    float m_accumulator = 0.0f;

    float m_emitterLifetime = 0.0f;
    float m_timeElapsed = 0.0f;
    bool m_isTimed = false;
    bool m_isActive = true;

    bool m_isOneShot = false;
    int m_burstCount = 0;
    bool m_hasBurst = false;
};

// --- Subclasses ---

class PointEmitter : public ParticleEmitter {
public:
    PointEmitter() = default;
    ~PointEmitter() override = default;

    std::unique_ptr<ParticleEmitter> clone() const override {
        return std::make_unique<PointEmitter>(*this);
    }

protected:
    void getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) override;
};

class CircleEmitter : public ParticleEmitter {
public:
    enum class DirectionMode {
        Inward,
        Outward,
        Random
    };

    CircleEmitter(float radius = 50.0f, DirectionMode mode = DirectionMode::Outward);
    ~CircleEmitter() override = default;

    std::unique_ptr<ParticleEmitter> clone() const override {
        return std::make_unique<CircleEmitter>(*this);
    }

    void setRadius(float r) { m_radius = r; }
    void setDirectionMode(DirectionMode mode) { m_mode = mode; }
    void setSpeedRange(float minSpeed, float maxSpeed) { m_minSpeed = minSpeed; m_maxSpeed = maxSpeed; }

protected:
    void getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) override;

private:
    float m_radius;
    DirectionMode m_mode;
    float m_minSpeed = 50.0f;
    float m_maxSpeed = 150.0f;
};

class LineEmitter : public ParticleEmitter {
public:
    enum class DirectionMode {
        Random,
        Up,
        Down,
        Normal
    };

    LineEmitter(const Vector2& start = {0.0f, 0.0f}, const Vector2& end = {100.0f, 0.0f}, DirectionMode mode = DirectionMode::Normal);
    ~LineEmitter() override = default;

    std::unique_ptr<ParticleEmitter> clone() const override {
        return std::make_unique<LineEmitter>(*this);
    }

    void setLineSegment(const Vector2& start, const Vector2& end) { m_start = start; m_end = end; }
    void setDirectionMode(DirectionMode mode) { m_mode = mode; }
    void setSpeedRange(float minSpeed, float maxSpeed) { m_minSpeed = minSpeed; m_maxSpeed = maxSpeed; }

protected:
    void getSpawnPositionAndVelocity(Vector2& outPosition, Vector2& outVelocity) override;

private:
    Vector2 m_start;
    Vector2 m_end;
    DirectionMode m_mode;
    float m_minSpeed = 50.0f;
    float m_maxSpeed = 150.0f;
};

} // namespace thengine
