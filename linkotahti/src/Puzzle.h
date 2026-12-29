#pragma once
// Puzzle mode rules on the engine's 2D physics. No rendering or input here.
#include "thengine/physics/ParticleFluid2D.h"
#include "thengine/physics/PhysicsBody2D.h"
#include "thengine/physics/SoftBody2D.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"

#include <vector>

namespace linkotahti {

namespace puzzle {

using thengine::Rectangle;
using thengine::Vector2;

constexpr float kWidth = 1280.0f;
constexpr float kHeight = 720.0f;
constexpr float kGravity = 600.0f;
constexpr float kStarRadius = 18.0f;
constexpr float kTargetRadius = 34.0f;
constexpr float kPostRadius = 22.0f;
constexpr float kMinSpeed = 300.0f;   // launch speed at power 0
constexpr float kMaxSpeed = 1300.0f;  // launch speed at power 1
constexpr float kLitTime = 5.0f;      // how long a thrown star can trigger things
constexpr float kRecallDelay = 0.5f;  // a double click does not call the star straight back
constexpr float kPreviewTime = 2.2f;  // how far ahead the aim line looks
constexpr float kStep = 1.0f / 240.0f;
constexpr int kRopeNodes = 40;
constexpr int kLevelCount = 5;
constexpr float kGooRadius = 16.0f;
constexpr float kGooReach = 100.0f;   // a goo ball grabs anything this close (gap between rims)
constexpr float kBubbleRadius = 22.0f;
constexpr float kBumperSpeed = 1100.0f; // a jelly bumper throws the star away at least this fast

enum class TargetKind { Switch, Valve, Float, Goo }; // Goo: lit by a goo ball, not the star

struct Target {
    TargetKind kind = TargetKind::Switch;
    Vector2 pos;
    int order = 0; // switches with an order must be hit 1, 2, 3; 0 = any time
    bool active = false;
    bool armed = true; // Float: only after the water has lifted it
};

struct Jelly {
    thengine::SoftBody2D body;
    Vector2 home;
    float radius = 40.0f;
    bool popped = false;
};

// A goo ball stuck to the world: it wobbles around the spot where it took hold,
// and the rope and the star treat it as one more post.
struct Goo {
    Vector2 pos, vel, home;
    std::vector<Vector2> links; // the spots it holds on to
};

// DreamBlast-style: three or more touching balls of one colour burst when the
// thrown star hits one of them. They also dam water.
struct Bubble {
    Vector2 pos;
    int colour = 0;
    bool popped = false;
};

// A jelly bumper: the star springs off it at speed. It wobbles but never moves.
struct Bumper {
    Vector2 pos;
    float radius = 40.0f;
    thengine::SoftBody2D body;
};

enum class EventType { Launch, Hit, Wrong, Valve, Pop, Bounce, Splash, Stick, Boing, Solved };

struct Event {
    EventType type;
    Vector2 pos;
};

struct Throw {
    float angle = 0.0f; // radians, +y is down
    float power = 0.5f; // 0..1
    bool goo = false;   // throw a goo ball instead of the star
};

// What a throw would do: where the star goes and which targets it would light.
struct Preview {
    std::vector<Vector2> path; // one point for each 1/60 s
    std::vector<int> lights;   // indices into targets
    bool sticks = false;       // a goo ball would take hold at the end of the path
    std::vector<int> pops;     // indices into bubbles
};

class Puzzle {
public:
    explicit Puzzle(int level = 0) { load(level); }

    void load(int level);
    void update(float dt);
    void launch(Throw t);
    void recall();
    [[nodiscard]] bool canRecall() const { return flying && litTime <= kLitTime - kRecallDelay; }
    // Plays the throw on a copy of the level. Water is left out, so a path through it is a guess.
    [[nodiscard]] Preview preview(Throw t) const;

    [[nodiscard]] static const char* name(int level);
    [[nodiscard]] static const char* hint(int level);
    [[nodiscard]] static int par(int level);
    // A known way through the level: the tests replay it, and --autoplay-puzzle does too.
    [[nodiscard]] static std::vector<Throw> solution(int level);
    [[nodiscard]] bool solved() const;
    [[nodiscard]] int progress() const; // targets done + jellies popped

    int level = 0;
    int throws = 0;
    Vector2 ship;
    thengine::PhysicsBody2D star;
    float litTime = 0.0f;
    bool flying = false;
    float ropeLength = 700.0f;
    std::vector<Vector2> rope; // from the ship to the star

    std::vector<Vector2> posts;
    std::vector<Rectangle> walls;
    std::vector<Target> targets;
    std::vector<Jelly> jellies;
    std::vector<Goo> goo;
    std::vector<Bubble> bubbles;
    std::vector<Bumper> bumpers;
    int gooLeft = 0;              // goo balls still to throw
    bool gooFlying = false;       // the thing in the air is a goo ball
    thengine::ParticleFluid2D water;
    thengine::PhysicsBody2D buoy; // carries the Float target
    Vector2 tap;                  // where the valve pours from
    std::vector<Event> events;    // of the latest update

private:
    void step(float dt);
    void stepRope(float dt);
    void stepGoo(float dt);
    void burstAt(int index);
    void stepWater(float dt);
    void bounceStar(Vector2 normal, float depth, float restitution);

    std::vector<Vector2> m_ropeOld;
    std::vector<thengine::FluidObstacle> m_obstacles;
    std::vector<Rectangle> m_frame;
    float m_accumulator = 0.0f;
    float m_waterClock = 0.0f;
    float m_pourLeft = 0.0f;
    float m_railX = 0.0f;       // where the float rides
    float m_armHeight = 0.0f;   // the float counts once it is above this
    float m_gooTime = 0.0f;
    Goo m_hold; // the last spot where the flying goo ball had something in reach
    bool m_keepAwake = false;
    bool m_hasBuoy = false;
    bool m_inWater = false;
    bool m_solvedSent = false;
};

} // namespace puzzle
} // namespace linkotahti
