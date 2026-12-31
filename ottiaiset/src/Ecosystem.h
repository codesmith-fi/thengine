// A world of water and land with plants and critters in it. There is no fitness
// function: a critter that keeps itself fed, breathing and uneaten long enough
// leaves young with slightly different genes. Plain C++, no engine.
#pragma once

#include "Body.h"
#include "Genome.h"

#include <optional>
#include <vector>

namespace ottiaiset {

struct Vec {
    float x = 0.0f, y = 0.0f;
};

inline constexpr float kWorldWidth = 3040.0f, kWorldHeight = 1680.0f;
inline constexpr float kTick = 1.0f / 30.0f; // seconds of world time per step

// Heights on a grid; below zero is under water.
class Terrain {
public:
    static constexpr float kCell = 20.0f;
    static constexpr int kColumns = static_cast<int>(kWorldWidth / kCell);
    static constexpr int kRows = static_cast<int>(kWorldHeight / kCell);

    void generate(Rng& rng);
    [[nodiscard]] float corner(int x, int y) const { return m_height[static_cast<std::size_t>(y * (kColumns + 1) + x)]; }
    [[nodiscard]] float height(Vec p) const;
    // First intersection with the visible terrain or water surface.
    [[nodiscard]] std::optional<Vec> surfaceHit(Vec origin, float height, Vec direction, float dy, float near, float far) const;
    [[nodiscard]] bool water(Vec p) const { return height(p) < 0.0f; }
    // Unit direction of the shortest way to water (or to land); zero when there.
    [[nodiscard]] Vec toward(Vec p, bool toWater) const;

private:
    void buildRoutes(bool toWater, std::vector<Vec>& route) const;
    std::vector<float> m_height;
    std::vector<Vec> m_toWater, m_toLand; // one per cell
};

enum class Mood : std::uint8_t { Wander, Feed, Hunt, Flee, Gasp };

struct Critter {
    Genome genes{};
    Body body; // built from the genes at birth
    Vec pos;
    float heading = 0.0f;
    float speed = 0.0f;   // now, world units per second
    float energy = 0.0f;
    float oxygen = 1.0f;  // runs out in the wrong element
    float age = 0.0f;
    float stride = 0.0f;  // leg and tail phase, for drawing
    float digest = 0.0f;  // seconds before it can bite again
    float think = 0.0f;   // seconds before it looks around again
    Vec target;
    int targetPlant = -1;
    Mood mood = Mood::Wander;
    std::uint32_t id = 0;
    std::uint32_t parentA = 0, parentB = 0; // 0 for absent parent
    double assistedReadyAt = 0.0;
    bool assisted = false;
    bool inheritanceKnown = false;
    std::uint32_t fromB = 0, mutations = 0;
    int generation = 0;
    int children = 0;
    bool dead = false;

    [[nodiscard]] float radius() const { return 4.0f + 11.0f * genes[kSize]; }
    // Cuts one full step cycle per two steps: stride grows by pi per step.
    [[nodiscard]] float stepLength() const { return body.step * radius(); }
    [[nodiscard]] float maxEnergy() const { return 50.0f + 60.0f * genes[kSize] * genes[kSize] + 50.0f * genes[kSize]; }
};

// Immutable birth records survive death. A fixed ring bounds memory even in
// unattended worlds; collections copy the available two-generation tree.
struct BirthRecord {
    std::uint32_t id = 0, parentA = 0, parentB = 0;
    int generation = 0;
    Genome genes{};
    bool inheritanceKnown = false, assisted = false;
    std::uint32_t fromB = 0, mutations = 0;
};
inline BirthRecord birthRecord(const Critter& c) {
    return {c.id,c.parentA,c.parentB,c.generation,c.genes,c.inheritanceKnown,c.assisted,c.fromB,c.mutations};
}
using Ancestors = std::array<BirthRecord,6>;
struct Plant {
    Vec pos;
    float wilts = 0.0f; // world time when it dies uneaten
    bool alive = false;
    bool supplemental = false;
};

struct Deaths {
    int starved = 0, suffocated = 0, eaten = 0, old = 0;
};

// One point of the history.
struct Sample {
    float time = 0.0f;
    int population = 0, inWater = 0, hunters = 0, generation = 0;
    Genome mean{};
};

enum class BreedStatus { Success, MissingParents, SameParent, PopulationFull, TooYoung, LowEnergy, LowOxygen, CoolingDown };
struct BreedResult {
    BreedStatus status;
    std::uint32_t childId = 0;
};

class Ecosystem {
public:
    static constexpr int kMaxCritters = 1500; // room, not a target; food sets the size
    static constexpr int kMaxPlants = 3200; // natural plants
    static constexpr int kMaxFood = 96; // separate, bounded supplemental food slots
    static constexpr int kFoodPortion = 12;
    static constexpr std::size_t kHistory = 600;
    static constexpr float kSampleEvery = 5.0f;

    Ecosystem();
    void reset(std::uint64_t seed, int founders = 260);
    void step(); // advances the world by kTick
    // Adds edible plants near a tap, without displacing natural plants.
    int sprinkleFood(Vec centre);
    // Optional assisted cross, independent of natural breeding and bounded by resources.
    static constexpr double kAssistedCooldown = 5.0;
    [[nodiscard]] BreedResult breedFavorites(std::uint32_t a, std::uint32_t b);

    [[nodiscard]] const Terrain& terrain() const { return m_terrain; }
    [[nodiscard]] const std::vector<Critter>& critters() const { return m_critters; }
    [[nodiscard]] const std::vector<Plant>& plants() const { return m_plants; }
    [[nodiscard]] const Deaths& deaths() const { return m_deaths; }
    [[nodiscard]] double time() const { return m_time; }
    [[nodiscard]] int births() const { return m_births; }
    // Index of the critter with this id, or -1.
    [[nodiscard]] int find(std::uint32_t id) const;
    [[nodiscard]] Sample sample() const;
    static constexpr std::size_t kBirthArchive = 32768;
    [[nodiscard]] BirthRecord ancestor(std::uint32_t id) const;
    [[nodiscard]] Ancestors ancestors(const Critter& c) const;
    // Oldest first.
    [[nodiscard]] std::size_t historySize() const { return m_historyCount; }
    [[nodiscard]] const Sample& history(std::size_t i) const {
        return m_history[(m_historyStart + i) % kHistory];
    }

private:
    static constexpr float kBucket = 80.0f;
    static constexpr int kBucketColumns = static_cast<int>(kWorldWidth / kBucket);
    static constexpr int kBucketRows = static_cast<int>(kWorldHeight / kBucket);

    // Items by grid square, rebuilt without allocating.
    struct Buckets {
        std::vector<int> head, next;
        void clear() { std::fill(head.begin(), head.end(), -1); }
        void add(int item, Vec p);
    };
    template <class F> static void visit(const Buckets& b, Vec p, float reach, F&& f);

    void look(Critter& c, int self);
    void move(Critter& c);
    void eat(Critter& c, int self);
    void breed(std::size_t index);
    void grow(int count);
    void record();

    Rng m_rng, m_assistedRng;
    Terrain m_terrain;
    std::vector<Critter> m_critters, m_young;
    std::vector<Plant> m_plants;
    std::vector<int> m_freePlants;
    Buckets m_critterGrid, m_plantGrid;
    std::vector<Sample> m_history;
    std::vector<BirthRecord> m_archive;
    void archive(const Critter& c);
    std::size_t m_historyStart = 0, m_historyCount = 0;
    Deaths m_deaths;
    double m_time = 0.0;
    float m_growth = 0.0f, m_sinceSample = 0.0f;
    std::uint32_t m_nextId = 1;
    int m_births = 0;
};

} // namespace ottiaiset
