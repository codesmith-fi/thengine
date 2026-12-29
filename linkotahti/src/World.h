#pragma once
// The game rules. No engine types here: main.cpp draws and plays what happens.
#include <random>
#include <vector>

namespace linkotahti {

struct Vec {
    float x = 0.0f, y = 0.0f;
    Vec operator+(Vec o) const { return {x + o.x, y + o.y}; }
    Vec operator-(Vec o) const { return {x - o.x, y - o.y}; }
    Vec operator*(float s) const { return {x * s, y * s}; }
    Vec& operator+=(Vec o) { x += o.x; y += o.y; return *this; }
    float length() const;
    Vec normalized() const;
};

constexpr float kWidth = 1280.0f;
constexpr float kHeight = 720.0f;
constexpr float kShipRadius = 15.0f;
constexpr float kOrbRadius = 22.0f;
constexpr float kLethalSpeed = 420.0f; // the orb kills above this
constexpr float kShellSpeed = 700.0f;  // shells need a harder hit
constexpr float kRopeLength = 150.0f;
constexpr float kReeledLength = 62.0f;
constexpr int kMaxLives = 5;

enum class Kind { Drifter, Dasher, Shell };

struct Enemy {
    Kind kind = Kind::Drifter;
    int id = 0; // stays the same while the enemy lives
    Vec pos, vel;
    int hp = 1;
    float spawnTime = 1.0f; // warning ring before it appears
    float hurtTime = 0.0f;  // cannot be hit again while above zero
    float stateTime = 0.0f; // dasher: time left in the current phase
    int phase = 0;          // dasher: 0 approach, 1 aim, 2 dash
    float radius() const { return kind == Kind::Shell ? 30.0f : 19.0f; }
};

struct Input {
    Vec move;           // length 0..1
    bool reel = false;  // held
};

enum class EventType { Kill, Clank, Hurt, WaveStart, Fling, Dash, GameOver };

struct Event {
    EventType type;
    Vec pos;
    int value = 0; // Kill: points. WaveStart: wave number.
    Kind kind = Kind::Drifter;
};

class World {
public:
    explicit World(unsigned seed = 1) { reset(seed); }
    void reset(unsigned seed);
    void update(float dt, const Input& input);

    Vec ship, shipVel, orb, orbVel;
    std::vector<Enemy> enemies;
    std::vector<Event> events; // of the latest update
    int score = 0;
    int wave = 0;
    int lives = 3;
    int combo = 0;
    float comboTime = 0.0f;
    float safeTime = 0.0f; // ship cannot be hurt while above zero
    bool reeling = false;
    bool over = false;

private:
    void step(float dt, const Input& input);
    void startWave();
    void moveEnemy(Enemy& e, float dt);

    std::mt19937 m_rng;
    float m_nextWave = 1.0f;
    int m_nextId = 0;
};

} // namespace linkotahti
