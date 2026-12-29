#include "Puzzle.h"

#include "thengine/physics/Collision2D.h"

#include <algorithm>
#include <cmath>

namespace linkotahti::puzzle {

using thengine::Collision2D;
using thengine::PhysicsBody2D;
using thengine::SoftBody2D;

namespace {

constexpr float kWaterStep = 1.0f / 60.0f;
constexpr float kRopeRadius = 3.0f;
constexpr int kPourParticles = 600;
constexpr float kPourSeconds = 3.0f;
const thengine::Color kWaterColor{30, 100, 220, 170};

float dot(Vector2 a, Vector2 b) { return a.x * b.x + a.y * b.y; }

Jelly makeJelly(Vector2 pos, float radius) {
    Jelly j;
    j.body = SoftBody2D::createRegularPolygon(10, pos, radius, 0.12f, 70.0f, 1.6f);
    j.body.nodeRadius = 9.0f;
    j.body.restitution = 0.9f;
    j.body.nodes().back().setMass(0.0f); // the hub holds it in place
    j.home = pos;
    j.radius = radius;
    return j;
}

Bumper makeBumper(Vector2 pos, float radius) {
    Bumper b;
    b.pos = pos;
    b.radius = radius;
    b.body = SoftBody2D::createRegularPolygon(12, pos, radius, 0.12f, 90.0f, 1.2f);
    b.body.nodes().back().setMass(0.0f);
    return b;
}

} // namespace

const char* Puzzle::name(int level) {
    static const char* const names[kLevelCount] = {"Tolpat", "Nostovesi", "Hyytelövahdit", "Limasilta", "Pallopato"};
    return names[level];
}

const char* Puzzle::hint(int level) {
    static const char* const hints[kLevelCount] = {
        "Sytytä kytkimet järjestyksessä. Köysi kiertyy tolppien ympäri.",
        "Avaa hana, anna veden nostaa kellukytkin ja osu siihen.",
        "Puhkaise hyytelöt ja sytytä kytkimet.",
        "G = lima. Lima venyy tolpasta niin pitkälle kuin yltää. Ketjuta limakytkimeen.",
        "Osu samanvärisiin palloihin: pato aukeaa ja vesi nostaa kellun. Hyytelö: boing!",
    };
    return hints[level];
}

int Puzzle::par(int level) {
    static const int pars[kLevelCount] = {3, 3, 3, 5, 5};
    return pars[level];
}

std::vector<Throw> Puzzle::solution(int level) {
    switch (level) {
    case 0: return {{5.2360f, 0.625f}};
    case 1: return {{5.2360f, 0.875f}, {0.8727f, 0.875f}};
    case 2: return {{0.9599f, 1.000f}, {1.1345f, 1.000f}};
    case 3: return {{5.4454f, 0.750f}, {5.3756f, 0.500f, true}, {5.4454f, 0.9167f, true}};
    default: return {{5.7945f, 0.9167f}, {5.0265f, 0.8333f}, {5.9341f, 0.5833f}};
    }
}

void Puzzle::load(int index) {
    level = std::clamp(index, 0, kLevelCount - 1);
    throws = 0;
    posts.clear();
    walls.clear();
    targets.clear();
    jellies.clear();
    events.clear();
    goo.clear();
    bubbles.clear();
    bumpers.clear();
    gooLeft = 0;
    gooFlying = m_keepAwake = false;
    m_gooTime = 0.0f;
    m_railX = 1025.0f;
    m_armHeight = 570.0f;
    water.clear();
    water.gravity = kGravity;
    water.particleRadius = 5.0f;
    water.maxParticles = 700;
    water.velocityDamping = 0.995f;
    m_accumulator = m_waterClock = m_pourLeft = 0.0f;
    m_hasBuoy = m_inWater = m_solvedSent = false;
    m_frame = {{-40, -40, kWidth + 80, 40}, {-40, kHeight, kWidth + 80, 40},
               {-40, 0, 40, kHeight}, {kWidth, 0, 40, kHeight}};
    buoy = PhysicsBody2D({-1000, -1000}, 1.0f);
    tap = {};

    if (level == 0) {
        ship = {230, 470};
        ropeLength = 1020.0f;
        posts = {{520, 300}, {860, 400}};
        walls = {{660, 470, 30, 250}};
        targets = {{TargetKind::Switch, {500, 110}, 1},
                   {TargetKind::Switch, {880, 190}, 2},
                   {TargetKind::Switch, {1080, 520}, 3}};
    } else if (level == 1) {
        ship = {250, 450};
        ropeLength = 880.0f;
        posts = {{460, 250}};
        walls = {{900, 420, 30, 300}, {1120, 420, 30, 300}};
        targets = {{TargetKind::Valve, {620, 130}},
                   {TargetKind::Float, {1025, 690}, 0, false, false},
                   {TargetKind::Switch, {640, 610}}};
        buoy = PhysicsBody2D({1025, 690}, 1.0f);
        buoy.area = 3.14159f * 30.0f * 30.0f;
        m_hasBuoy = true;
        tap = {1025, 40};
    } else if (level == 2) {
        ship = {240, 420};
        ropeLength = 1020.0f;
        posts = {{480, 230}, {760, 470}};
        walls = {{560, 610, 30, 110}, {900, 610, 30, 110}};
        targets = {{TargetKind::Switch, {730, 110}}, {TargetKind::Switch, {1160, 420}}};
        jellies = {makeJelly({640, 300}, 46), makeJelly({1000, 220}, 52)};
        // A pool between the low walls.
        for (int i = 0; i < 280; ++i) {
            water.spawnBurst({600.0f + (i % 28) * 10.5f, 710.0f - (i / 28) * 10.0f}, 1, kWaterColor, 1.0f);
        }
    } else if (level == 3) {
        ship = {230, 500};
        ropeLength = 900.0f;
        posts = {{520, 350}, {900, 460}};
        walls = {{640, 520, 30, 200}};
        targets = {{TargetKind::Goo, {700, 130}}, {TargetKind::Switch, {1120, 250}}};
        gooLeft = 8;
        bumpers = {makeBumper({1000, 640}, 46)};
    } else {
        ship = {340, 520};
        ropeLength = 960.0f;
        posts = {{520, 300}};
        walls = {{850, 30, 30, 250}, {1144, 30, 30, 250}, {850, 560, 30, 160}, {1144, 560, 30, 160}};
        targets = {{TargetKind::Switch, {620, 120}}, {TargetKind::Float, {1012, 690}, 0, false, false}};
        static const int colours[2][6] = {{0, 0, 1, 1, 2, 2}, {0, 0, 1, 1, 2, 2}};
        for (int row = 0; row < 2; ++row) {
            for (int i = 0; i < 6; ++i) {
                bubbles.push_back({{880.0f + 22.0f + 44.0f * i, 252.0f + 44.0f * row}, colours[row][i]});
            }
        }
        bumpers = {makeBumper({560, 650}, 46), makeBumper({760, 90}, 34)};
        m_railX = 1012.0f;
        m_armHeight = 630.0f;
        buoy = PhysicsBody2D({m_railX, 690}, 1.0f);
        buoy.area = 3.14159f * 30.0f * 30.0f;
        m_hasBuoy = true;
        m_keepAwake = true;
        for (int i = 0; i < 520; ++i) {
            water.spawnBurst({886.0f + (i % 26) * 10.0f, 205.0f - (i / 26) * 9.0f}, 1, kWaterColor, 1.0f);
        }
    }

    rope.assign(kRopeNodes, ship);
    m_ropeOld = rope;
    recall();
    events.clear();
}

void Puzzle::recall() {
    // A goo ball that never took hold comes back for another go.
    if (flying && gooFlying) ++gooLeft;
    flying = false;
    gooFlying = false;
    litTime = 0.0f;
    star = PhysicsBody2D(ship, 1.0f);
    star.linearDamping = 0.15f;
    star.restitution = 0.8f;
    std::fill(rope.begin(), rope.end(), ship);
    m_ropeOld = rope;
}

void Puzzle::launch(Throw t) {
    recall();
    const float speed = kMinSpeed + std::clamp(t.power, 0.0f, 1.0f) * (kMaxSpeed - kMinSpeed);
    star.velocity = {std::cos(t.angle) * speed, std::sin(t.angle) * speed};
    flying = true;
    ++throws;
    if (t.goo && gooLeft > 0) {
        --gooLeft;
        gooFlying = true;
        m_gooTime = 0.0f;
        m_hold = {};
    } else {
        litTime = kLitTime;
    }
    events.push_back({EventType::Launch, ship});
}

Preview Puzzle::preview(Throw t) const {
    Puzzle copy = *this;
    copy.water.clear();
    copy.events.clear();
    copy.m_pourLeft = 0.0f;
    copy.m_accumulator = 0.0f;
    copy.launch(t);
    Preview result;
    result.path.push_back(copy.star.position);
    for (int frame = 0; frame < static_cast<int>(kPreviewTime * 60.0f) && copy.flying; ++frame) {
        copy.update(1.0f / 60.0f);
        if (copy.goo.size() > goo.size()) {
            result.sticks = true;
            result.path.push_back(copy.goo.back().home);
        }
        if (copy.flying) result.path.push_back(copy.star.position);
    }
    for (std::size_t i = 0; i < targets.size(); ++i) {
        if (!targets[i].active && copy.targets[i].active) result.lights.push_back(static_cast<int>(i));
    }
    for (std::size_t i = 0; i < bubbles.size(); ++i) {
        if (!bubbles[i].popped && copy.bubbles[i].popped) result.pops.push_back(static_cast<int>(i));
    }
    return result;
}

bool Puzzle::solved() const {
    return std::all_of(targets.begin(), targets.end(), [](const Target& t) { return t.active; }) &&
           std::all_of(jellies.begin(), jellies.end(), [](const Jelly& j) { return j.popped; });
}

int Puzzle::progress() const {
    int n = 0;
    for (const Target& t : targets) n += t.active ? 1 : 0;
    for (const Jelly& j : jellies) n += j.popped ? 1 : 0;
    return n;
}

void Puzzle::update(float dt) {
    events.clear();
    m_accumulator += std::min(dt, 0.05f);
    while (m_accumulator >= kStep) {
        m_accumulator -= kStep;
        step(kStep);
    }
}

void Puzzle::bounceStar(Vector2 normal, float depth, float restitution) {
    PhysicsBody2D still;
    still.setMass(0.0f);
    still.restitution = restitution;
    still.staticFriction = still.dynamicFriction = 0.05f;
    still.position = star.position - normal * kStarRadius;
    const float into = -dot(star.velocity, normal);
    Collision2D::resolveCollision(still, star, normal, depth);
    if (into > 200.0f) events.push_back({EventType::Bounce, star.position});
}

void Puzzle::step(float dt) {
    if (flying) {
        star.velocity.y += kGravity * dt;
        star.integrate(dt);

        Vector2 normal;
        float depth = 0.0f;
        for (const Vector2& p : posts) {
            if (Collision2D::checkCircleCircle(p, kPostRadius, star.position, kStarRadius, normal, depth))
                bounceStar(normal, depth, 0.8f);
        }
        for (Goo& g : goo) {
            if (Collision2D::checkCircleCircle(g.pos, kGooRadius, star.position, kStarRadius, normal, depth)) {
                g.vel += normal * (std::min(dot(star.velocity, normal), 0.0f) * 0.5f);
                bounceStar(normal, depth, 0.8f);
            }
        }
        for (Bumper& b : bumpers) {
            if (!Collision2D::checkCircleCircle(b.pos, b.radius, star.position, kStarRadius, normal, depth)) continue;
            star.position += normal * depth;
            const float into = dot(star.velocity, normal);
            if (into >= 0.0f) continue;
            // Mirror the velocity off the surface, then fling it.
            const Vector2 out = star.velocity - normal * (2.0f * into);
            star.velocity = out.normalized() * std::max(out.length() * 1.15f, kBumperSpeed);
            b.body.explodeFrom(star.position, 260.0f);
            events.push_back({EventType::Boing, b.pos});
        }
        for (std::size_t i = 0; i < bubbles.size(); ++i) {
            if (bubbles[i].popped ||
                !Collision2D::checkCircleCircle(bubbles[i].pos, kBubbleRadius, star.position, kStarRadius, normal, depth))
                continue;
            bounceStar(normal, depth, 0.8f);
            if (litTime > 0.0f) burstAt(static_cast<int>(i));
        }
        for (const Rectangle& w : walls) {
            if (Collision2D::checkCircleAABB(star.position, kStarRadius, w, normal, depth))
                bounceStar(normal, depth, 0.7f);
        }
        for (const Rectangle& w : m_frame) {
            if (Collision2D::checkCircleAABB(star.position, kStarRadius, w, normal, depth))
                bounceStar(normal, depth, 0.7f);
        }
    }

    for (Jelly& j : jellies) {
        if (j.popped) continue;
        const float before = star.velocity.length();
        const Vector2 velocity = star.velocity;
        j.body.update(dt);
        if (!flying) continue;
        j.body.collideCircle(star, kStarRadius);
        const bool touched = (star.velocity - velocity).length() > 1.0f;
        if (touched && litTime > 0.0f && before > 350.0f) {
            j.popped = true;
            events.push_back({EventType::Pop, j.body.centerOfMass()});
        }
    }

    for (Bumper& b : bumpers) b.body.update(dt);
    stepGoo(dt);
    stepRope(dt);

    if (litTime > 0.0f) {
        litTime = std::max(0.0f, litTime - dt);
        for (Target& t : targets) {
            if (t.active || !t.armed || t.kind == TargetKind::Goo ||
                (t.pos - star.position).length() > kTargetRadius + kStarRadius) {
                continue;
            }
            bool inTurn = true;
            for (const Target& other : targets) {
                if (other.order > 0 && other.order < t.order && !other.active) inTurn = false;
            }
            if (!inTurn) {
                // Reported once per pass: only while the star is moving in.
                if (dot(star.velocity, t.pos - star.position) > 0.0f &&
                    (t.pos - star.position).length() > kTargetRadius + kStarRadius - 8.0f)
                    events.push_back({EventType::Wrong, t.pos});
                continue;
            }
            t.active = true;
            events.push_back({EventType::Hit, t.pos});
            if (t.kind == TargetKind::Valve) {
                m_pourLeft = kPourSeconds;
                events.push_back({EventType::Valve, tap});
            }
        }
    }

    m_waterClock += dt;
    if (m_waterClock >= kWaterStep) {
        m_waterClock -= kWaterStep;
        stepWater(kWaterStep);
    }

    if (!m_solvedSent && solved()) {
        m_solvedSent = true;
        events.push_back({EventType::Solved, star.position});
    }
}

// The rope is a chain between the ship and the star that the posts and walls push
// around. The star may be no farther from the last thing the rope touches than
// the rope that is left.
void Puzzle::stepRope(float dt) {
    if (!flying || gooFlying) return;
    const int last = kRopeNodes - 1;

    float used = 0.0f;
    Vector2 pivot = ship;
    Vector2 normal;
    float depth = 0.0f;
    const auto pushOut = [&](Vector2& p) {
        bool hit = false;
        for (const Vector2& post : posts) {
            if (Collision2D::checkCircleCircle(post, kPostRadius, p, kRopeRadius, normal, depth)) {
                p += normal * depth;
                hit = true;
            }
        }
        for (const Bumper& b : bumpers) {
            if (Collision2D::checkCircleCircle(b.pos, b.radius, p, kRopeRadius, normal, depth)) {
                p += normal * depth;
                hit = true;
            }
        }
        for (const Goo& g : goo) {
            if (Collision2D::checkCircleCircle(g.pos, kGooRadius, p, kRopeRadius, normal, depth)) {
                p += normal * depth;
                hit = true;
            }
        }
        for (const Bubble& b : bubbles) {
            if (!b.popped && Collision2D::checkCircleCircle(b.pos, kBubbleRadius, p, kRopeRadius, normal, depth)) {
                p += normal * depth;
                hit = true;
            }
        }
        for (const Rectangle& w : walls) {
            if (Collision2D::checkCircleAABB(p, kRopeRadius, w, normal, depth)) {
                p += normal * depth;
                hit = true;
            }
        }
        return hit;
    };
    const auto touching = [&](Vector2 p) {
        for (const Vector2& post : posts) {
            if ((p - post).length() < kPostRadius + kRopeRadius + 1.5f) return true;
        }
        for (const Bumper& b : bumpers) {
            if ((p - b.pos).length() < b.radius + kRopeRadius + 1.5f) return true;
        }
        for (const Goo& g : goo) {
            if ((p - g.pos).length() < kGooRadius + kRopeRadius + 1.5f) return true;
        }
        for (const Bubble& b : bubbles) {
            if (!b.popped && (p - b.pos).length() < kBubbleRadius + kRopeRadius + 1.5f) return true;
        }
        for (const Rectangle& w : walls) {
            if (Collision2D::checkCircleAABB(p, kRopeRadius + 1.5f, w, normal, depth)) return true;
        }
        return false;
    };

    for (int i = 1; i < last; ++i) {
        if (touching(rope[i])) {
            used += (rope[i] - pivot).length();
            pivot = rope[i];
        }
    }
    const float left = std::max(ropeLength - used, 20.0f);
    const Vector2 out = star.position - pivot;
    const float dist = out.length();
    if (dist > left) {
        const Vector2 dir = out / dist;
        star.position = pivot + dir * left;
        const float away = dot(star.velocity, dir);
        if (away > 0.0f) star.velocity -= dir * away;
    }

    // Only as much rope is paid out as the path needs, so it does not sag much.
    const float path = std::min(used + (star.position - pivot).length(), ropeLength);
    const float segment = path * 1.01f / static_cast<float>(last);

    for (int i = 1; i < last; ++i) {
        const Vector2 p = rope[i];
        rope[i] += (p - m_ropeOld[i]) * 0.9f + Vector2(0.0f, kGravity * dt * dt);
        m_ropeOld[i] = p;
    }
    rope[0] = ship;
    rope[last] = star.position;
    for (int iteration = 0; iteration < 10; ++iteration) {
        for (int k = 0; k < last; ++k) {
            const int i = iteration % 2 == 0 ? k : last - 1 - k;
            const Vector2 d = rope[i + 1] - rope[i];
            const float len = d.length();
            if (len <= segment || len < 0.001f) continue;
            const Vector2 fix = d * ((len - segment) / len);
            const float a = i == 0 ? 0.0f : i + 1 == last ? 1.0f : 0.5f;
            rope[i] += fix * a;
            rope[i + 1] -= fix * (1.0f - a);
        }
        for (int i = 1; i < last; ++i) pushOut(rope[i]);
    }

    if (litTime <= 0.0f && star.velocity.length() < 60.0f) recall();
}

void Puzzle::stepGoo(float dt) {
    for (Goo& g : goo) {
        g.vel += ((g.home - g.pos) * 140.0f - g.vel * 5.0f) * dt;
        g.pos += g.vel * dt;
    }
    if (!flying || !gooFlying) return;
    m_gooTime += dt;

    std::vector<Vector2> links;
    for (const Vector2& p : posts) {
        if ((p - star.position).length() < kPostRadius + kGooRadius + kGooReach) links.push_back(p);
    }
    for (const Goo& g : goo) {
        if ((g.home - star.position).length() < 2.0f * kGooRadius + kGooReach) links.push_back(g.home);
    }
    // It stretches as far as it can: it takes hold where it would lose the last thing in reach.
    const bool slipping = links.empty() && !m_hold.links.empty();
    if (!links.empty()) m_hold = {star.position, star.velocity * 0.3f, star.position, links};
    if (slipping || (m_gooTime > 3.0f && !links.empty())) {
        goo.push_back(m_hold);
        star.position = m_hold.pos;
        events.push_back({EventType::Stick, m_hold.pos});
        for (Target& t : targets) {
            if (t.kind == TargetKind::Goo && !t.active &&
                (t.pos - m_hold.home).length() < kTargetRadius + kGooRadius + kGooReach) {
                t.active = true;
                events.push_back({EventType::Hit, t.pos});
            }
        }
        gooFlying = false; // taken: nothing to give back
        recall();
    } else if (m_gooTime > 3.0f) {
        recall();
        --throws; // a miss is free
    }
}

void Puzzle::burstAt(int index) {
    std::vector<int> group{index};
    for (std::size_t next = 0; next < group.size(); ++next) {
        const Bubble& from = bubbles[static_cast<std::size_t>(group[next])];
        for (std::size_t i = 0; i < bubbles.size(); ++i) {
            const Bubble& other = bubbles[i];
            if (!other.popped && other.colour == from.colour && (other.pos - from.pos).length() < 2.2f * kBubbleRadius &&
                std::find(group.begin(), group.end(), static_cast<int>(i)) == group.end()) {
                group.push_back(static_cast<int>(i));
            }
        }
    }
    if (group.size() < 3) return;
    for (int i : group) {
        bubbles[static_cast<std::size_t>(i)].popped = true;
        events.push_back({EventType::Pop, bubbles[static_cast<std::size_t>(i)].pos});
    }
}

void Puzzle::stepWater(float dt) {
    if (m_pourLeft > 0.0f) {
        m_pourLeft -= dt;
        const int perStep = static_cast<int>(std::ceil(kPourParticles / (kPourSeconds / kWaterStep)));
        for (int i = 0; i < perStep; ++i) {
            // A golden-ratio scatter: looks loose, pours the same way every time.
            const float scatter = std::fmod(static_cast<float>(water.particles.size()) * 0.618f, 1.0f);
            water.spawnBurst({tap.x - 25.0f + 12.0f * static_cast<float>(i) + 4.0f * (scatter - 0.5f),
                              tap.y},
                             1, kWaterColor, 2.0f, {0.0f, 300.0f});
        }
    }
    if (water.particles.empty()) return;

    m_obstacles.clear();
    for (const Rectangle& w : walls) {
        m_obstacles.push_back({{w.x + w.width / 2, w.y + w.height / 2}, 0.0f, 0.0f, w.width / 2, w.height / 2});
    }
    PhysicsBody2D starProxy = star;
    for (const Bubble& b : bubbles) {
        // Square to the water, so the dam does not leak between the balls.
        if (!b.popped) m_obstacles.push_back({b.pos, 0.0f, 0.0f, kBubbleRadius, kBubbleRadius});
    }
    if (m_keepAwake) {
        // Sleeping drops would hang where the dam was.
        for (auto& drop : water.particles) {
            drop.isSleeping = false;
            drop.sleepTimer = 0.0f;
        }
    }
    if (flying) m_obstacles.push_back({star.position, 0.0f, kStarRadius, 0.0f, 0.0f, &starProxy});
    if (m_hasBuoy) m_obstacles.push_back({buoy.position, 0.0f, 30.0f, 0.0f, 0.0f, &buoy});
    water.update(dt, m_obstacles, m_frame);

    const bool wet = starProxy.submergedParticleCount > 2;
    if (wet) {
        // Water slows the star only where it is the obstacle: elsewhere a few stray
        // drops would bend a throw away from what the aim line showed.
        if (level == 1) star.velocity *= 0.97f;
        if (!m_inWater && star.velocity.length() > 200.0f) events.push_back({EventType::Splash, star.position});
    }
    m_inWater = wet;

    if (m_hasBuoy) {
        buoy.velocity.y += kGravity * dt;
        buoy.applyFluidBuoyancy(dt, kGravity, 3.14159f * 25.0f, 110.0f);
        buoy.velocity *= 0.94f;
        buoy.velocity.x = 0.0f; // it rides a guide rail
        buoy.integrate(dt);
        buoy.position = {m_railX, std::clamp(buoy.position.y, 40.0f, kHeight - 30.0f)};
        if (buoy.position.y >= kHeight - 30.0f) buoy.velocity.y = std::min(buoy.velocity.y, 0.0f);
        for (Target& t : targets) {
            if (t.kind != TargetKind::Float) continue;
            t.pos = buoy.position;
            if (!t.active) t.armed = buoy.position.y < m_armHeight;
        }
    }
}

} // namespace linkotahti::puzzle
