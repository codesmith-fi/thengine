#include "World.h"

#include <algorithm>
#include <cmath>

namespace linkotahti {

float Vec::length() const { return std::sqrt(x * x + y * y); }

Vec Vec::normalized() const {
    const float l = length();
    return l > 0.0001f ? Vec{x / l, y / l} : Vec{};
}

namespace {

float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }

void keepInside(Vec& pos, Vec& vel, float radius, float bounce) {
    if (pos.x < radius) { pos.x = radius; vel.x = std::abs(vel.x) * bounce; }
    if (pos.x > kWidth - radius) { pos.x = kWidth - radius; vel.x = -std::abs(vel.x) * bounce; }
    if (pos.y < radius) { pos.y = radius; vel.y = std::abs(vel.y) * bounce; }
    if (pos.y > kHeight - radius) { pos.y = kHeight - radius; vel.y = -std::abs(vel.y) * bounce; }
}

} // namespace

void World::reset(unsigned seed) {
    m_rng.seed(seed);
    ship = {kWidth / 2, kHeight / 2};
    orb = ship + Vec{0.0f, kRopeLength};
    shipVel = orbVel = {};
    enemies.clear();
    events.clear();
    score = wave = combo = 0;
    lives = 3;
    comboTime = safeTime = 0.0f;
    reeling = over = false;
    m_nextWave = 1.0f;
}

void World::update(float dt, const Input& input) {
    events.clear();
    if (over) {
        return;
    }
    if (reeling && !input.reel && orbVel.length() > kLethalSpeed) {
        events.push_back({EventType::Fling, orb});
    }
    reeling = input.reel;

    // Small fixed steps keep the rope stable and the fast orb from skipping enemies.
    dt = std::min(dt, 0.05f);
    const int steps = std::max(1, static_cast<int>(std::ceil(dt * 240.0f)));
    for (int i = 0; i < steps && !over; ++i) {
        step(dt / static_cast<float>(steps), input);
    }
}

void World::step(float dt, const Input& input) {
    Vec move = input.move;
    if (move.length() > 1.0f) {
        move = move.normalized();
    }
    shipVel += move * (2600.0f * dt);
    shipVel = shipVel * std::exp(-6.0f * dt);
    ship += shipVel * dt;
    keepInside(ship, shipVel, kShipRadius, 0.3f);

    // Elastic rope: pulls only when stretched. Reeling shortens and stiffens it.
    const float length = input.reel ? kReeledLength : kRopeLength;
    const float stiffness = input.reel ? 90.0f : 34.0f;
    const Vec toShip = ship - orb;
    const float dist = toShip.length();
    if (dist > length) {
        const Vec dir = toShip.normalized();
        const float along = dot(orbVel - shipVel, dir);
        orbVel += dir * (((dist - length) * stiffness - along * 1.6f) * dt);
    }
    orbVel = orbVel * std::exp(-0.45f * dt);
    const float speed = orbVel.length();
    if (speed > 1700.0f) {
        orbVel = orbVel * (1700.0f / speed);
    }
    orb += orbVel * dt;
    keepInside(orb, orbVel, kOrbRadius, 0.7f);

    safeTime = std::max(0.0f, safeTime - dt);
    comboTime = std::max(0.0f, comboTime - dt);
    if (comboTime == 0.0f) {
        combo = 0;
    }

    for (Enemy& e : enemies) {
        if (e.spawnTime > 0.0f) {
            e.spawnTime -= dt;
            continue;
        }
        moveEnemy(e, dt);
        e.hurtTime = std::max(0.0f, e.hurtTime - dt);

        const Vec fromOrb = e.pos - orb;
        if (fromOrb.length() < e.radius() + kOrbRadius) {
            const Vec dir = fromOrb.normalized();
            const float hit = (orbVel - e.vel).length();
            const float needed = e.kind == Kind::Shell ? kShellSpeed : kLethalSpeed;
            e.pos = orb + dir * (e.radius() + kOrbRadius);
            if (e.hurtTime == 0.0f && hit >= needed) {
                --e.hp;
                e.hurtTime = 0.25f;
                e.vel = dir * 500.0f;
                e.phase = 0;
                if (e.hp <= 0) {
                    combo = std::min(combo + 1, 10);
                    comboTime = 2.2f;
                    const int base = e.kind == Kind::Shell ? 300 : e.kind == Kind::Dasher ? 200 : 100;
                    score += base * combo;
                    events.push_back({EventType::Kill, e.pos, base * combo, e.kind});
                } else {
                    orbVel = orbVel * 0.6f;
                    events.push_back({EventType::Clank, e.pos, 0, e.kind});
                }
            } else if (e.hurtTime == 0.0f) {
                // Too slow to hurt: both just bounce.
                e.vel = dir * 260.0f;
                orbVel = orbVel * 0.85f;
                e.hurtTime = 0.2f;
                if (hit > 150.0f) {
                    events.push_back({EventType::Clank, e.pos, 0, e.kind});
                }
            }
        }

        if (e.hp > 0 && safeTime == 0.0f && e.hurtTime == 0.0f &&
            (e.pos - ship).length() < e.radius() + kShipRadius) {
            --lives;
            safeTime = 1.8f;
            combo = 0;
            events.push_back({EventType::Hurt, ship});
            for (Enemy& other : enemies) {
                const Vec away = other.pos - ship;
                if (away.length() < 260.0f) {
                    other.vel = away.normalized() * 700.0f;
                    other.phase = 0;
                }
            }
            if (lives <= 0) {
                over = true;
                events.push_back({EventType::GameOver, ship});
                return;
            }
        }
    }
    std::erase_if(enemies, [](const Enemy& e) { return e.hp <= 0; });

    if (enemies.empty()) {
        m_nextWave -= dt;
        if (m_nextWave <= 0.0f) {
            startWave();
        }
    }
}

void World::moveEnemy(Enemy& e, float dt) {
    const Vec toShip = ship - e.pos;
    const Vec dir = toShip.normalized();
    const float quicker = std::min(static_cast<float>(wave) * 7.0f, 90.0f);
    float cruise = e.kind == Kind::Shell ? 55.0f + quicker * 0.5f : 80.0f + quicker;

    if (e.kind == Kind::Dasher) {
        e.stateTime -= dt;
        if (e.phase == 0 && toShip.length() < 380.0f && e.stateTime <= 0.0f && e.vel.length() < 200.0f) {
            e.phase = 1;
            e.stateTime = 0.7f;
        } else if (e.phase == 1 && e.stateTime <= 0.0f) {
            e.phase = 2;
            e.stateTime = 0.55f;
            e.vel = dir * 620.0f;
            events.push_back({EventType::Dash, e.pos});
        } else if (e.phase == 2 && e.stateTime <= 0.0f) {
            e.phase = 0;
            e.stateTime = 1.4f;
        }
    }

    if (e.phase == 1) {
        e.vel = e.vel * std::exp(-8.0f * dt); // stands still and aims
    } else if (e.phase == 0) {
        // Ease towards the cruise velocity, so knockbacks die out.
        const float ease = 1.0f - std::exp(-3.0f * dt);
        e.vel += (dir * cruise - e.vel) * ease;
    }
    e.pos += e.vel * dt;
    keepInside(e.pos, e.vel, e.radius(), 0.8f);
}

void World::startWave() {
    ++wave;
    m_nextWave = 1.5f;
    if (wave > 1 && wave % 3 == 1) {
        lives = std::min(lives + 1, kMaxLives);
    }
    events.push_back({EventType::WaveStart, ship, wave});

    std::uniform_real_distribution<float> px(60.0f, kWidth - 60.0f), py(60.0f, kHeight - 60.0f);
    std::uniform_real_distribution<float> delay(0.9f, 1.8f);
    const int count = std::min(3 + wave + wave / 3, 20);
    for (int i = 0; i < count; ++i) {
        Enemy e;
        e.id = ++m_nextId;
        if (wave >= 4 && i % 5 == 4) {
            e.kind = Kind::Shell;
            e.hp = 2;
        } else if (wave >= 2 && i % 4 == 1) {
            e.kind = Kind::Dasher;
        }
        do {
            e.pos = {px(m_rng), py(m_rng)};
        } while ((e.pos - ship).length() < 320.0f);
        e.spawnTime = delay(m_rng);
        enemies.push_back(e);
    }
}

} // namespace linkotahti
