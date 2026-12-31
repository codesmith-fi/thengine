#include "Ecosystem.h"

#include <cmath>
#include <deque>

namespace ottiaiset {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kPlantEnergy = 22.0f;
constexpr float kPlantsPerSecond = 50.0f;

float length(Vec v) { return std::sqrt(v.x * v.x + v.y * v.y); }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }

// Oxygen gained (or lost) per second.
float breathing(const Genome& g, bool water) {
    const float fit = water ? g[kGills] : 1.0f - g[kGills];
    return (fit * std::sqrt(fit) - 0.55f) * 0.3f;
}

// A bigger gut gets a little more out of the same plant.
float plantYield(const Genome& g) {
    const float v = 1.0f - g[kDiet];
    return v * std::sqrt(v) * (0.95f + 0.2f * g[kSize]);
}
float meatYield(const Genome& g) { return g[kDiet] * std::sqrt(g[kDiet]); }

bool canEat(const Critter& hunter, const Critter& prey) {
    return hunter.genes[kDiet] > 0.45f && hunter.radius() > prey.radius() * 1.02f &&
           // Close relatives are left alone.
           distance(hunter.genes, prey.genes) > 0.08f;
}

} // namespace

// ---- terrain -----------------------------------------------------------------

void Terrain::generate(Rng& rng) {
    constexpr int kW = kColumns + 1, kH = kRows + 1;
    m_height.assign(static_cast<std::size_t>(kW * kH), 0.0f);
    // Value noise, three sizes of bumps.
    const float scales[3] = {26.0f, 12.0f, 5.0f}, weights[3] = {1.0f, 0.45f, 0.18f};
    for (int o = 0; o < 3; ++o) {
        const int gw = static_cast<int>(kColumns / scales[o]) + 2, gh = static_cast<int>(kRows / scales[o]) + 2;
        std::vector<float> knots(static_cast<std::size_t>(gw * gh));
        for (float& k : knots) k = rng.range(-1.0f, 1.0f);
        for (int y = 0; y < kH; ++y) {
            for (int x = 0; x < kW; ++x) {
                const float fx = x / scales[o], fy = y / scales[o];
                const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
                float tx = fx - ix, ty = fy - iy;
                tx = tx * tx * (3 - 2 * tx);
                ty = ty * ty * (3 - 2 * ty);
                const auto at = [&](int a, int b) { return knots[static_cast<std::size_t>(b * gw + a)]; };
                const float top = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * tx;
                const float bottom = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * tx;
                m_height[static_cast<std::size_t>(y * kW + x)] += (top + (bottom - top) * ty) * weights[o];
            }
        }
    }
    // Shift so that half of the world is water.
    std::vector<float> sorted = m_height;
    std::sort(sorted.begin(), sorted.end());
    const float median = sorted[sorted.size() / 2];
    for (float& h : m_height) h -= median;
    buildRoutes(true, m_toWater);
    buildRoutes(false, m_toLand);
}

// Breadth-first from every cell of the wanted kind.
void Terrain::buildRoutes(bool toWater, std::vector<Vec>& route) const {
    route.assign(static_cast<std::size_t>(kColumns * kRows), Vec{});
    std::vector<char> seen(route.size(), 0);
    std::deque<int> open;
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < kColumns; ++x) {
            if (water({(x + 0.5f) * kCell, (y + 0.5f) * kCell}) != toWater) continue;
            seen[static_cast<std::size_t>(y * kColumns + x)] = 1;
            open.push_back(y * kColumns + x);
        }
    while (!open.empty()) {
        const int cell = open.front();
        open.pop_front();
        const int x = cell % kColumns, y = cell / kColumns;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = x + dx, ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= kColumns || ny >= kRows) continue;
                const auto n = static_cast<std::size_t>(ny * kColumns + nx);
                if (seen[n]) continue;
                seen[n] = 1;
                const float d = std::sqrt(static_cast<float>(dx * dx + dy * dy));
                route[n] = {-dx / d, -dy / d};
                open.push_back(ny * kColumns + nx);
            }
    }
}

float Terrain::height(Vec p) const {
    const float fx = std::clamp(p.x / kCell, 0.0f, kColumns - 0.001f);
    const float fy = std::clamp(p.y / kCell, 0.0f, kRows - 0.001f);
    const int x = static_cast<int>(fx), y = static_cast<int>(fy);
    const float tx = fx - x, ty = fy - y;
    const float top = corner(x, y) + (corner(x + 1, y) - corner(x, y)) * tx;
    const float bottom = corner(x, y + 1) + (corner(x + 1, y + 1) - corner(x, y + 1)) * tx;
    return top + (bottom - top) * ty;
}

std::optional<Vec> Terrain::surfaceHit(Vec origin, float altitude, Vec direction, float dy, float near, float far) const {
    if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(altitude) ||
        !std::isfinite(direction.x) || !std::isfinite(direction.y) || !std::isfinite(dy) ||
        !std::isfinite(near) || !std::isfinite(far) || far <= near || near < 0 || dy >= 0) return {};
    // Clip the ray to the aquarium bounds before sampling the heightfield.
    const auto clip = [&](float p, float d, float size) {
        if (std::abs(d) < 1e-6f) return p >= 0 && p <= size;
        float a = -p / d, b = (size - p) / d;
        if (a > b) std::swap(a, b);
        near = std::max(near, a); far = std::min(far, b);
        return near <= far;
    };
    if (!clip(origin.x, direction.x, kWorldWidth) || !clip(origin.y, direction.y, kWorldHeight)) return {};
    const auto at = [&](float t) { return Vec{origin.x + t * direction.x, origin.y + t * direction.y}; };
    const auto above = [&](float t) { return altitude + t * dy - std::max(0.0f, height(at(t)) * 70.0f); };
    if (above(near) < 0) return {};
    // Quarter-cell steps, then refine the first crossing; one bounded query per tap.
    constexpr int maxSteps = 4096;
    const float stride = kCell * 0.25f / std::max({1.0f, std::abs(direction.x), std::abs(direction.y), std::abs(dy)});
    float a = near;
    for (int i = 0; i < maxSteps && a < far; ++i) {
        float b = std::min(far, a + stride);
        if (above(b) <= 0) {
            for (int j = 0; j < 12; ++j) {
                const float mid = (a + b) * 0.5f;
                if (above(mid) > 0) a = mid; else b = mid;
            }
            return at(b);
        }
        a = b;
    }
    return {};
}

Vec Terrain::toward(Vec p, bool toWater) const {
    const int x = std::clamp(static_cast<int>(p.x / kCell), 0, kColumns - 1);
    const int y = std::clamp(static_cast<int>(p.y / kCell), 0, kRows - 1);
    return (toWater ? m_toWater : m_toLand)[static_cast<std::size_t>(y * kColumns + x)];
}

// ---- world -------------------------------------------------------------------

void Ecosystem::Buckets::add(int item, Vec p) {
    const int x = std::clamp(static_cast<int>(p.x / kBucket), 0, kBucketColumns - 1);
    const int y = std::clamp(static_cast<int>(p.y / kBucket), 0, kBucketRows - 1);
    int& first = head[static_cast<std::size_t>(y * kBucketColumns + x)];
    next[static_cast<std::size_t>(item)] = first;
    first = item;
}

template <class F> void Ecosystem::visit(const Buckets& b, Vec p, float reach, F&& f) {
    const int x0 = std::max(0, static_cast<int>((p.x - reach) / kBucket));
    const int x1 = std::min(kBucketColumns - 1, static_cast<int>((p.x + reach) / kBucket));
    const int y0 = std::max(0, static_cast<int>((p.y - reach) / kBucket));
    const int y1 = std::min(kBucketRows - 1, static_cast<int>((p.y + reach) / kBucket));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            for (int i = b.head[static_cast<std::size_t>(y * kBucketColumns + x)]; i >= 0;
                 i = b.next[static_cast<std::size_t>(i)])
                f(i);
}

Ecosystem::Ecosystem() {
    m_critters.reserve(kMaxCritters);
    m_young.reserve(kMaxCritters);
    m_plants.resize(kMaxPlants + kMaxFood);
    m_freePlants.reserve(kMaxPlants);
    m_history.resize(kHistory);
    m_archive.resize(kBirthArchive);
    m_critterGrid.head.assign(kBucketColumns * kBucketRows, -1);
    m_critterGrid.next.assign(kMaxCritters, -1);
    m_plantGrid.head.assign(kBucketColumns * kBucketRows, -1);
    m_plantGrid.next.assign(kMaxPlants + kMaxFood, -1);
}

void Ecosystem::reset(std::uint64_t seed, int founders) {
    m_rng = Rng(seed);
    m_assistedRng = Rng(seed ^ 0xD6E8FEB86659FD93ull);
    m_terrain.generate(m_rng);
    m_critters.clear();
    m_young.clear();
    m_freePlants.clear();
    for (auto& plant : m_plants) plant = {};
    for (int i = kMaxPlants - 1; i >= 0; --i) {
        m_freePlants.push_back(i);
    }
    m_deaths = {};
    m_time = 0.0;
    m_growth = m_sinceSample = 0.0f;
    m_nextId = 1;
    std::fill(m_archive.begin(), m_archive.end(), BirthRecord{});
    m_births = 0;
    m_historyStart = m_historyCount = 0;
    grow(kMaxPlants / 2);

    // All sorts of founders, each put where it can breathe.
    for (int i = 0; i < std::min(founders, kMaxCritters); ++i) {
        Critter c;
        for (float& g : c.genes) g = m_rng.unit();
        const bool aquatic = i % 2 == 0;
        c.genes[kGills] = aquatic ? m_rng.range(0.75f, 1.0f) : m_rng.range(0.0f, 0.25f);
        c.genes[kFins] = aquatic ? m_rng.range(0.6f, 1.0f) : m_rng.range(0.0f, 0.4f);
        c.genes[kHabitat] = c.genes[kGills];
        c.genes[kDiet] *= c.genes[kDiet]; // mostly plant eaters to begin with
        if (i % 14 < 2) { // and a few born hunters, on both sides
            c.genes[kDiet] = m_rng.range(0.8f, 1.0f);
            c.genes[kSize] = m_rng.range(0.6f, 0.9f);
        }
        for (int tries = 0; tries < 50; ++tries) {
            c.pos = {m_rng.range(20.0f, kWorldWidth - 20.0f), m_rng.range(20.0f, kWorldHeight - 20.0f)};
            if (m_terrain.water(c.pos) == aquatic) break;
        }
        c.heading = m_rng.range(-kPi, kPi);
        c.body = buildBody(c.genes);
        c.energy = c.maxEnergy() * 0.6f;
        c.age = m_rng.range(0.0f, 20.0f);
        c.think = m_rng.range(0.0f, 0.3f);
        c.id = m_nextId++;
        archive(c);
        m_critters.push_back(c);
    }
    record();
}

// New plants: mostly next to old ones, so that there are meadows to find.
void Ecosystem::grow(int count) {
    for (int n = 0; n < count && !m_freePlants.empty(); ++n) {
        Vec p{m_rng.range(4.0f, kWorldWidth - 4.0f), m_rng.range(4.0f, kWorldHeight - 4.0f)};
        if (m_rng.unit() < 0.7f) {
            const Plant& parent = m_plants[m_rng.next() % kMaxPlants];
            if (parent.alive) {
                p = {std::clamp(parent.pos.x + m_rng.normal() * 28.0f, 4.0f, kWorldWidth - 4.0f),
                     std::clamp(parent.pos.y + m_rng.normal() * 28.0f, 4.0f, kWorldHeight - 4.0f)};
            }
        }
        const auto slot = static_cast<std::size_t>(m_freePlants.back());
        m_freePlants.pop_back();
        // Uneaten plants wilt, so that meadows move and grazed ground recovers.
        m_plants[slot] = {p, static_cast<float>(m_time) + m_rng.range(35.0f, 75.0f), true};
    }
}

int Ecosystem::sprinkleFood(Vec centre) {
    if (!std::isfinite(centre.x) || !std::isfinite(centre.y) || centre.x < 0 ||
        centre.y < 0 || centre.x > kWorldWidth || centre.y > kWorldHeight) return 0;
    int added = 0;
    for (int i = kMaxPlants; i < kMaxPlants + kMaxFood && added < kFoodPortion; ++i) {
        auto& plant = m_plants[static_cast<std::size_t>(i)];
        if (plant.alive) continue;
        // A small deterministic spiral: feeding never consumes the evolution RNG.
        const float angle = added * 2.39996323f;
        const float radius = 12.0f * std::sqrt(static_cast<float>(added));
        const Vec p{std::clamp(centre.x + std::cos(angle) * radius, 4.0f, kWorldWidth - 4.0f),
                    std::clamp(centre.y + std::sin(angle) * radius, 4.0f, kWorldHeight - 4.0f)};
        plant = {p, static_cast<float>(m_time) + 35.0f, true, true};
        ++added;
    }
    return added;
}

// Choose what to do until the next look.
void Ecosystem::look(Critter& c, int self) {
    const Genome& g = c.genes;
    const float sight = 30.0f + 190.0f * g[kSense];
    const bool wet = m_terrain.water(c.pos);
    c.targetPlant = -1;

    // Running out of air comes before everything.
    if (breathing(g, wet) < 0.0f && c.oxygen < 0.55f) {
        const Vec way = m_terrain.toward(c.pos, !wet);
        if (way.x != 0.0f || way.y != 0.0f) {
            c.mood = Mood::Gasp;
            c.heading = std::atan2(way.y, way.x);
            return;
        }
    }

    float threatAt = sight * g[kFear], preyScore = 0.0f;
    int threat = -1, prey = -1;
    visit(m_critterGrid, c.pos, sight, [&](int i) {
        if (i == self) return;
        const Critter& other = m_critters[static_cast<std::size_t>(i)];
        if (other.dead) return;
        const float d = length(other.pos - c.pos);
        if (d > sight) return;
        if (d < threatAt && canEat(other, c)) {
            threatAt = d;
            threat = i;
        }
        if (canEat(c, other)) {
            const float score = (other.energy + 20.0f) / (d + 30.0f);
            if (score > preyScore) {
                preyScore = score;
                prey = i;
            }
        }
    });
    if (threat >= 0) {
        const Vec away = c.pos - m_critters[static_cast<std::size_t>(threat)].pos;
        c.mood = Mood::Flee;
        c.heading = std::atan2(away.y, away.x) + m_rng.normal() * 0.3f;
        return;
    }

    if (c.energy < c.maxEnergy() * 0.95f) {
        float best = 0.0f;
        const float yield = plantYield(g);
        if (yield > 0.05f) {
            visit(m_plantGrid, c.pos, sight, [&](int i) {
                const Plant& plant = m_plants[static_cast<std::size_t>(i)];
                if (!plant.alive) return;
                const float d = length(plant.pos - c.pos);
                if (d > sight) return;
                // Plants it could only reach by drowning are worth little.
                const bool there = m_terrain.water(plant.pos);
                const float reachable = breathing(g, there) < 0.0f ? 0.25f : 1.0f;
                const float score = yield * kPlantEnergy * reachable / (d + 30.0f);
                if (score > best) {
                    best = score;
                    c.targetPlant = i;
                    c.target = plant.pos;
                }
            });
        }
        if (prey >= 0 && preyScore * meatYield(g) > best) {
            c.targetPlant = -1;
            c.target = m_critters[static_cast<std::size_t>(prey)].pos;
            c.mood = Mood::Hunt;
            c.heading = std::atan2(c.target.y - c.pos.y, c.target.x - c.pos.x);
            return;
        }
        if (c.targetPlant >= 0) {
            c.mood = Mood::Feed;
            c.heading = std::atan2(c.target.y - c.pos.y, c.target.x - c.pos.x);
            return;
        }
    }

    c.mood = Mood::Wander;
    c.heading += m_rng.normal() * (0.15f + 1.2f * g[kWander]);
    // Away from the element it likes: often turn back.
    const bool likesWater = g[kHabitat] > 0.5f;
    if (wet != likesWater && m_rng.unit() < std::abs(g[kHabitat] - 0.5f) * 1.6f) {
        const Vec way = m_terrain.toward(c.pos, likesWater);
        if (way.x != 0.0f || way.y != 0.0f) c.heading = std::atan2(way.y, way.x);
    }
}

void Ecosystem::move(Critter& c) {
    const Genome& g = c.genes;
    const bool wet = m_terrain.water(c.pos);
    float pace = (18.0f + 80.0f * g[kMuscle]) * paceFactor(c.body, wet) * (1.1f - 0.3f * g[kSize]); // the big are slower
    if (c.mood == Mood::Wander) pace *= 0.45f;
    if (c.mood == Mood::Flee || c.mood == Mood::Hunt) pace *= 1.3f;
    c.speed = pace;

    Vec next{c.pos.x + std::cos(c.heading) * pace * kTick, c.pos.y + std::sin(c.heading) * pace * kTick};
    // A wanderer that likes where it is stops at the shore, unless it is bold.
    if (c.mood == Mood::Wander && m_terrain.water(next) != wet && wet == (g[kHabitat] > 0.5f) &&
        m_rng.unit() < std::abs(g[kHabitat] - 0.5f) * 2.0f) {
        c.heading += kPi + m_rng.normal() * 0.6f;
        next = c.pos;
    }
    if (next.x < 4.0f || next.x > kWorldWidth - 4.0f) c.heading = kPi - c.heading;
    if (next.y < 4.0f || next.y > kWorldHeight - 4.0f) c.heading = -c.heading;
    c.pos = {std::clamp(next.x, 4.0f, kWorldWidth - 4.0f), std::clamp(next.y, 4.0f, kWorldHeight - 4.0f)};
    c.stride += pace * kTick / c.stepLength() * kPi;

    // The bill: the body costs energy, and so does moving it.
    const float effort = c.mood == Mood::Wander ? 0.4f : c.mood == Mood::Flee || c.mood == Mood::Hunt ? 1.6f : 1.0f;
    // Swimming carries the weight; crawling rubs the belly.
    const Gait gait = gaitIn(c.body, wet);
    const float drag = gait == Gait::Swim ? 0.85f : gait == Gait::Walk ? 1.0f : 1.15f;
    const float cost = c.body.upkeep + c.body.effort * drag * effort;
    c.energy -= cost * kTick;
    c.oxygen = std::clamp(c.oxygen + breathing(g, wet) * kTick, 0.0f, 1.0f);
    if (c.oxygen <= 0.0f) c.energy -= c.maxEnergy() * 0.12f * kTick;
    c.age += kTick;
    c.digest = std::max(0.0f, c.digest - kTick);
}

void Ecosystem::eat(Critter& c, int self) {
    if (c.digest > 0.0f) return;
    if (c.mood == Mood::Feed && c.targetPlant >= 0) {
        Plant& plant = m_plants[static_cast<std::size_t>(c.targetPlant)];
        if (!plant.alive) {
            c.think = 0.0f;
            return;
        }
        if (length(plant.pos - c.pos) < c.radius() + 4.0f) {
            plant.alive = false;
            if (!plant.supplemental) m_freePlants.push_back(c.targetPlant);
            c.targetPlant = -1;
            c.energy = std::min(c.maxEnergy(), c.energy + kPlantEnergy * plantYield(c.genes));
            c.digest = 0.25f;
            c.think = 0.0f;
        }
    } else if (c.mood == Mood::Hunt) {
        visit(m_critterGrid, c.pos, c.radius() + 20.0f, [&](int i) {
            if (i == self || c.digest > 0.0f) return;
            Critter& prey = m_critters[static_cast<std::size_t>(i)];
            if (prey.dead || !canEat(c, prey)) return;
            if (length(prey.pos - c.pos) > c.radius() + prey.radius()) return;
            prey.dead = true;
            ++m_deaths.eaten;
            const float meat = std::max(0.0f, prey.energy) + prey.maxEnergy() * 1.2f;
            c.energy = std::min(c.maxEnergy(), c.energy + meat * meatYield(c.genes));
            c.digest = 2.0f;
            c.think = 0.0f;
        });
    }
}

void Ecosystem::breed(std::size_t index) {
    Critter& mother = m_critters[index];
    const Genome& g = mother.genes;
    if (mother.age < 6.0f || mother.energy < mother.maxEnergy() * (0.55f + 0.4f * g[kFertility])) return;
    if (static_cast<int>(m_critters.size() + m_young.size()) >= kMaxCritters) return;

    // A close enough neighbour fathers it; otherwise it is a copy.
    int mate = -1;
    visit(m_critterGrid, mother.pos, 50.0f, [&](int i) {
        const Critter& other = m_critters[static_cast<std::size_t>(i)];
        if (static_cast<std::size_t>(i) != index && !other.dead && other.age >= 6.0f &&
            length(other.pos - mother.pos) < 50.0f && distance(g, other.genes) < 0.14f)
            mate = i;
    });

    Critter child;
    child.genes = mate >= 0 ? crossover(g, m_critters[static_cast<std::size_t>(mate)].genes, m_rng, &child.fromB) : g;
    mutate(child.genes, m_rng, &child.mutations);
    child.inheritanceKnown = true;
    child.body = buildBody(child.genes);
    const float gift = mother.energy * (0.2f + 0.4f * g[kCare]);
    mother.energy -= gift + 6.0f; // the six is the price of a birth
    child.energy = std::min(child.maxEnergy(), gift);
    child.pos = mother.pos;
    child.heading = m_rng.range(-kPi, kPi);
    child.generation = mother.generation + 1;
    child.parentA = mother.id;
    child.parentB = mate >= 0 ? m_critters[static_cast<std::size_t>(mate)].id : 0;
    child.id = m_nextId++;
    child.think = m_rng.range(0.0f, 0.3f);
    ++mother.children;
    ++m_births;
    archive(child);
    m_young.push_back(child);
}

BreedResult Ecosystem::breedFavorites(std::uint32_t a, std::uint32_t b) {
    const int ia = find(a), ib = find(b);
    if (ia < 0 || ib < 0) return {BreedStatus::MissingParents};
    if (ia == ib) return {BreedStatus::SameParent};
    if (m_critters.size() >= kMaxCritters) return {BreedStatus::PopulationFull};
    auto& first = m_critters[static_cast<std::size_t>(ia)];
    auto& second = m_critters[static_cast<std::size_t>(ib)];
    if (first.dead || second.dead) return {BreedStatus::MissingParents};
    if (first.age < 6.0f || second.age < 6.0f) return {BreedStatus::TooYoung};
    if (m_time < first.assistedReadyAt || m_time < second.assistedReadyAt) return {BreedStatus::CoolingDown};
    if (first.energy < first.maxEnergy() * 0.4f || second.energy < second.maxEnergy() * 0.4f)
        return {BreedStatus::LowEnergy};
    if (first.oxygen < 0.35f || second.oxygen < 0.35f) return {BreedStatus::LowOxygen};

    Critter child;
    child.genes = crossover(first.genes, second.genes, m_assistedRng, &child.fromB);
    mutate(child.genes, m_assistedRng, &child.mutations);
    child.inheritanceKnown = true;
    child.body = buildBody(child.genes);
    // Each parent contributes energy; the birth itself costs another 3 each.
    const float giftA = first.energy * (0.2f + 0.15f * first.genes[kCare]);
    const float giftB = second.energy * (0.2f + 0.15f * second.genes[kCare]);
    child.energy = std::min(child.maxEnergy(), giftA + giftB);
    // Assisted breeding may cross distant critters. Spawn by the parent whose
    // environment best matches the child's inherited breathing apparatus.
    const bool wetA = m_terrain.water(first.pos), wetB = m_terrain.water(second.pos);
    const bool prefersWater = child.genes[kGills] >= 0.5f;
    child.pos = wetA != wetB && wetB == prefersWater ? second.pos : first.pos;
    child.heading = m_assistedRng.range(-kPi, kPi);
    child.think = m_assistedRng.range(0.0f, 0.3f);
    child.generation = std::max(first.generation, second.generation) + 1;
    child.id = m_nextId++;
    child.parentA = a; child.parentB = b; child.assisted = true;
    first.energy -= giftA + 3.0f;
    second.energy -= giftB + 3.0f;
    first.assistedReadyAt = second.assistedReadyAt = m_time + kAssistedCooldown;
    ++first.children; ++second.children; ++m_births;
    // Called between simulation ticks; the vector was reserved to kMaxCritters.
    archive(child);
    m_critters.push_back(child);
    return {BreedStatus::Success, child.id};
}

void Ecosystem::archive(const Critter& c) {
    m_archive[c.id % kBirthArchive] = birthRecord(c);
}
BirthRecord Ecosystem::ancestor(std::uint32_t id) const {
    if (!id) return {};
    const auto& r = m_archive[id % kBirthArchive];
    if (r.id == id) return r;
    const int living = find(id);
    return living >= 0 ? birthRecord(m_critters[static_cast<std::size_t>(living)]) : BirthRecord{};
}
Ancestors Ecosystem::ancestors(const Critter& c) const {
    Ancestors a{};
    a[0] = ancestor(c.parentA); a[1] = ancestor(c.parentB);
    for (std::size_t i=0;i<2;++i) {
        a[2+i*2] = ancestor(a[i].parentA); a[3+i*2] = ancestor(a[i].parentB);
    }
    return a;
}
void Ecosystem::step() {
    m_time += kTick;
    m_growth += kPlantsPerSecond * kTick;
    const int sprouts = static_cast<int>(m_growth);
    m_growth -= static_cast<float>(sprouts);
    grow(sprouts);

    m_critterGrid.clear();
    for (std::size_t i = 0; i < m_critters.size(); ++i) m_critterGrid.add(static_cast<int>(i), m_critters[i].pos);
    m_plantGrid.clear();
    for (std::size_t i = 0; i < m_plants.size(); ++i) {
        Plant& plant = m_plants[i];
        if (!plant.alive) continue;
        if (plant.wilts < m_time) {
            plant.alive = false;
            if (!plant.supplemental) m_freePlants.push_back(static_cast<int>(i));
        } else {
            m_plantGrid.add(static_cast<int>(i), plant.pos);
        }
    }

    for (std::size_t i = 0; i < m_critters.size(); ++i) {
        Critter& c = m_critters[i];
        if (c.dead) continue;
        c.think -= kTick;
        if (c.think <= 0.0f) {
            look(c, static_cast<int>(i));
            c.think = c.mood == Mood::Wander ? 0.6f : 0.25f;
        }
        move(c);
        eat(c, static_cast<int>(i));

        if (c.energy <= 0.0f) {
            c.dead = true;
            ++(c.oxygen <= 0.0f ? m_deaths.suffocated : m_deaths.starved);
        } else if (c.age > 45.0f + 60.0f * c.genes[kSize]) {
            c.dead = true;
            ++m_deaths.old;
        } else {
            breed(i);
        }
    }

    std::erase_if(m_critters, [](const Critter& c) { return c.dead; });
    for (const Critter& c : m_young) {
        if (static_cast<int>(m_critters.size()) < kMaxCritters) m_critters.push_back(c);
    }
    m_young.clear();

    m_sinceSample += kTick;
    if (m_sinceSample >= kSampleEvery) {
        m_sinceSample -= kSampleEvery;
        record();
    }
}

int Ecosystem::find(std::uint32_t id) const {
    for (std::size_t i = 0; i < m_critters.size(); ++i)
        if (m_critters[i].id == id) return static_cast<int>(i);
    return -1;
}

Sample Ecosystem::sample() const {
    Sample s;
    s.time = static_cast<float>(m_time);
    s.population = static_cast<int>(m_critters.size());
    for (const Critter& c : m_critters) {
        s.inWater += m_terrain.water(c.pos);
        s.hunters += c.genes[kDiet] > 0.5f;
        s.generation = std::max(s.generation, c.generation);
        for (std::size_t i = 0; i < kGeneCount; ++i) s.mean[i] += c.genes[i];
    }
    if (s.population > 0)
        for (float& m : s.mean) m /= static_cast<float>(s.population);
    return s;
}

void Ecosystem::record() {
    // When full, the oldest goes.
    if (m_historyCount == kHistory) m_historyStart = (m_historyStart + 1) % kHistory;
    else ++m_historyCount;
    m_history[(m_historyStart + m_historyCount - 1) % kHistory] = sample();
}

} // namespace ottiaiset
