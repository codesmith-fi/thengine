// The world without engine or window.
//   thengine_ottiaiset_tests                     checks
//   thengine_ottiaiset_tests --report SEED SECS  prints how a world develops
#include "Ecosystem.h"
#include "FavoritePair.h"
#include "BreedingWishes.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

using namespace ottiaiset;

namespace {

int failures = 0;
#define CHECK(x) ((x) ? void() : void((++failures, std::printf("FAILED line %d: %s\n", __LINE__, #x))))

// Mean genes of those now in water and of those on land.
void byElement(const Ecosystem& eco, Genome& wet, Genome& dry, int& wets, int& drys) {
    wet = {};
    dry = {};
    wets = drys = 0;
    for (const Critter& c : eco.critters()) {
        const bool w = eco.terrain().water(c.pos);
        for (std::size_t i = 0; i < kGeneCount; ++i) (w ? wet : dry)[i] += c.genes[i];
        ++(w ? wets : drys);
    }
    for (std::size_t i = 0; i < kGeneCount; ++i) {
        wet[i] /= std::max(1, wets);
        dry[i] /= std::max(1, drys);
    }
}

void report(std::uint64_t seed, float seconds) {
    Ecosystem eco;
    eco.reset(seed);
    const auto began = std::chrono::steady_clock::now();
    std::printf("time,pop,water,hunters,gen");
    for (const char* name : kGeneNames) std::printf(",%s", name);
    std::printf("\n");
    const int ticks = static_cast<int>(seconds / kTick);
    for (int t = 0; t <= ticks; ++t) {
        if (t % std::max(1, ticks / 12) == 0) {
            const Sample s = eco.sample();
            std::printf("%.0f,%d,%d,%d,%d", s.time, s.population, s.inWater, s.hunters, s.generation);
            for (float m : s.mean) std::printf(",%.2f", m);
            std::printf("\n");
        }
        eco.step();
    }
    const double real = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    Genome wet, dry;
    int wets, drys;
    byElement(eco, wet, dry, wets, drys);
    std::printf("water n=%d fins %.2f gills %.2f | land n=%d fins %.2f gills %.2f\n", wets, wet[kFins],
                wet[kGills], drys, dry[kFins], dry[kGills]);
    for (int land = 0; land < 2; ++land) {
        int n = 0, pairs[5] = {}, bones[5] = {}, crawl = 0;
        float len = 0, cad = 0, slim = 0;
        for (const Critter& c : eco.critters()) {
            if (eco.terrain().water(c.pos) == static_cast<bool>(land)) continue;
            ++n;
            ++pairs[c.body.legPairs];
            if (c.body.legPairs) ++bones[c.body.bones];
            crawl += gaitIn(c.body, false) == Gait::Crawl;
            len += c.body.legLength;
            cad += c.body.cadence;
            slim += c.genes[kSlender];
        }
        std::printf("%s pairs0-4 %d/%d/%d/%d/%d bones1-4 %d/%d/%d/%d crawlers %d leg %.2f cadence %.2f slender %.2f\n",
                    land ? "land " : "water", pairs[0], pairs[1], pairs[2], pairs[3], pairs[4], bones[1], bones[2],
                    bones[3], bones[4], crawl, len / std::max(1, n), cad / std::max(1, n), slim / std::max(1, n));
    }
    const Deaths& d = eco.deaths();
    std::printf("births %d, starved %d, suffocated %d, eaten %d, old %d, %.0fx real time\n", eco.births(),
                d.starved, d.suffocated, d.eaten, d.old, seconds / real);
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::strcmp(argv[1], "--report") == 0) {
        report(std::strtoull(argv[2], nullptr, 10), std::strtof(argv[3], nullptr));
        return 0;
    }

    // Favorite slots hold distinct IDs; expiry/replacement never changes evolution.
    {
        FavoritePair pair;
        using Change = FavoritePair::Change;
        CHECK(!pair.ready() && pair.slotOf(0) == -1);
        CHECK(pair.toggle(0, 0) == Change::NoSelection);
        CHECK(pair.toggle(0, 11) == Change::Added);
        CHECK(pair.slotOf(11) == 0 && !pair.ready());
        CHECK(pair.toggle(1, 11) == Change::Duplicate);
        CHECK(pair.get(1) == 0);
        CHECK(pair.toggle(1, 22) == Change::Added && pair.ready());
        CHECK(pair.toggle(0, 33) == Change::Added && pair.slotOf(11) == -1);
        CHECK(pair.toggle(0, 33) == Change::Removed && !pair.ready());
        CHECK(pair.toggle(0, 44) == Change::Added && pair.ready());
        CHECK(pair.prune([](std::uint32_t id) { return id == 22; }));
        CHECK(pair.get(0) == 0 && pair.get(1) == 22 && !pair.ready());
        CHECK(!pair.prune([](std::uint32_t) { return true; }));
        pair.clear();
        CHECK(pair.get(0) == 0 && pair.get(1) == 0);
    }

    // Wishes observe assisted births only; no rewards, RNG or genetic changes.
    {
        BreedingWishes wishes;
        Critter child;
        child.id=11;child.parentA=1;child.parentB=2;child.assisted=true;
        child.genes[kHue]=.78f;child.genes[kLegs]=.10f;
        const auto initial=child.genes;
        CHECK(!wishes.active()&&!wishes.record(child));
        wishes.cycle();
        CHECK(wishes.current()==Wish::BlueLegs && wishTraits(Wish::BlueLegs,child.genes).score()==1);
        CHECK(!wishes.record(child) && wishes.progress().births==1 && wishes.progress().best==1);
        CHECK(!wishes.record(child) && wishes.progress().births==1);
        CHECK(child.genes==initial);
        child.id++;child.genes[kLegs]=.40f;child.assisted=false;
        CHECK(!wishes.record(child) && wishes.progress().births==1);
        child.assisted=true;
        const auto genome=child.genes;
        CHECK(wishes.record(child) && wishes.progress().achievedId==child.id && wishes.progress().births==2 && wishes.progress().best==2);
        CHECK(!wishes.record(child) && child.genes==genome);
        wishes.cycle();
        CHECK(wishes.current()==Wish::ReefGlider && wishes.progress().births==0);
        Genome g{};g[kFins]=.70f;g[kGills]=.70f;
        CHECK(wishTraits(Wish::ReefGlider,g).matches());
        g[kGills]=.69f;CHECK(!wishTraits(Wish::ReefGlider,g).matches());
        g[kSize]=.35f;g[kDiet]=.35f;CHECK(wishTraits(Wish::TinyGrazer,g).matches());
        g[kSize]=.70f;g[kDiet]=.70f;CHECK(wishTraits(Wish::GiantHunter,g).matches());
        g[kLegs]=.80f;g[kLegLength]=.60f;CHECK(wishTraits(Wish::ManyLegs,g).matches());
        g[kLegs]=.79f;CHECK(!wishTraits(Wish::ManyLegs,g).matches());
        wishes.cycle();wishes.cycle();wishes.cycle();wishes.cycle();
        CHECK(!wishes.active());
        wishes.cycle();
        CHECK(wishes.progress().achievedId==12);
        wishes.reset();
        CHECK(wishes.active() && wishes.progress().births==0 && !wishes.progress().achievedId);
    }

    // Assisted breeding is an explicit, bounded two-parent intervention.
    {
        Ecosystem eco, replay;
        eco.reset(123, 80);
        replay.reset(123, 80);
        std::uint32_t a = 0, b = 0, juvenile = 0;
        for (const Critter& c : eco.critters()) {
            if (c.age >= 6.0f) {
                if (!a) a = c.id; else if (!b) b = c.id;
            } else juvenile = c.id;
        }
        CHECK(a && b && juvenile);
        CHECK(eco.breedFavorites(a, 0).status == BreedStatus::MissingParents);
        CHECK(eco.breedFavorites(a, a).status == BreedStatus::SameParent);
        CHECK(eco.breedFavorites(a, juvenile).status == BreedStatus::TooYoung);
        CHECK(eco.births() == 0 && eco.critters().size() == 80);
        const Critter beforeA = eco.critters()[static_cast<std::size_t>(eco.find(a))];
        const Critter beforeB = eco.critters()[static_cast<std::size_t>(eco.find(b))];
        const auto result = eco.breedFavorites(a, b);
        const auto same = replay.breedFavorites(a, b);
        CHECK(result.status == BreedStatus::Success && same.status == BreedStatus::Success);
        CHECK(result.childId != 0 && result.childId == same.childId);
        CHECK(eco.births() == 1 && eco.critters().size() == 81);
        const auto& child = eco.critters().back();
        CHECK(child.id == result.childId && child.assisted && child.parentA == a && child.parentB == b);
        CHECK(child.genes == replay.critters().back().genes);
        CHECK(child.inheritanceKnown && child.fromB == replay.critters().back().fromB);
        CHECK(child.mutations == replay.critters().back().mutations);
        const auto lineage=eco.ancestors(child);
        CHECK(lineage[0].id==a && lineage[1].id==b);
        CHECK(lineage[0].genes==beforeA.genes && lineage[1].genes==beforeB.genes);
        for(std::size_t g=0;g<kGeneCount;++g) {
            const float inherited=(child.fromB&(1u<<g))?beforeB.genes[g]:beforeA.genes[g];
            CHECK((child.genes[g]!=inherited)==bool(child.mutations&(1u<<g)));
        }
        CHECK(eco.ancestor(child.id).genes==child.genes);
        CHECK(child.generation == 1 && child.age == 0);
        CHECK(child.energy > 0 && child.energy <= child.maxEnergy());
        for (float v : child.genes) CHECK(v >= 0 && v <= 1);
        const auto& afterA = eco.critters()[static_cast<std::size_t>(eco.find(a))];
        const auto& afterB = eco.critters()[static_cast<std::size_t>(eco.find(b))];
        CHECK(afterA.energy < beforeA.energy && afterB.energy < beforeB.energy);
        CHECK(afterA.children == beforeA.children + 1 && afterB.children == beforeB.children + 1);
        CHECK(eco.breedFavorites(b, a).status == BreedStatus::CoolingDown);
        CHECK(eco.births() == 1 && eco.critters().size() == 81);
        eco.reset(123, Ecosystem::kMaxCritters);
        CHECK(eco.breedFavorites(1, 2).status == BreedStatus::PopulationFull);
        CHECK(eco.births() == 0 && eco.critters().size() == Ecosystem::kMaxCritters);
    }

    // Supplemental food is bounded, independent of natural plant slots, and expires.
    {
        Ecosystem eco;
        eco.reset(123, 0);
        const auto countFood = [&]() {
            return std::count_if(eco.plants().begin(), eco.plants().end(), [](const Plant& p) { return p.alive && p.supplemental; });
        };
        CHECK(countFood() == 0);
        CHECK(eco.sprinkleFood({-1, 0}) == 0);
        CHECK(eco.sprinkleFood({std::numeric_limits<float>::quiet_NaN(), 0}) == 0);
        CHECK(eco.sprinkleFood({0, 0}) == Ecosystem::kFoodPortion);
        CHECK(countFood() == Ecosystem::kFoodPortion);
        for (int i = 0; i < 20; ++i) eco.sprinkleFood({500, 300});
        CHECK(countFood() == Ecosystem::kMaxFood);
        CHECK(eco.sprinkleFood({500, 300}) == 0);
        for (const Plant& p : eco.plants()) if (p.alive && p.supplemental) {
            CHECK(p.pos.x >= 0 && p.pos.x <= kWorldWidth && p.pos.y >= 0 && p.pos.y <= kWorldHeight);
        }
        for (int i = 0; i < 1100; ++i) eco.step();
        CHECK(countFood() == 0);
        CHECK(eco.sprinkleFood({500, 300}) == Ecosystem::kFoodPortion);
        eco.reset(123, 0);
        CHECK(countFood() == 0);

        // Vertical rays hit both land and water; sky and out-of-world rays do not.
        const auto& terrain = eco.terrain();
        for (bool wet : {false, true}) {
            Vec pos{};
            bool found = false;
            for (float x = 20; x < kWorldWidth && !found; x += 20) {
                for (float y = 20; y < kWorldHeight && !found; y += 20) {
                    if (terrain.water({x,y}) == wet) { pos = {x,y}; found = true; }
                }
            }
            CHECK(found);
            auto hit = terrain.surfaceHit(pos, 300, {0,0}, -1, 0, 1000);
            CHECK(hit && std::abs(hit->x - pos.x) < 0.01f && std::abs(hit->y - pos.y) < 0.01f);
        }
        CHECK(!terrain.surfaceHit({-20,100}, 300, {0,0}, -1, 0, 1000));
        CHECK(!terrain.surfaceHit({500,500}, 300, {0,0}, 1, 0, 1000));
        auto slanted = terrain.surfaceHit({500,500}, 300, {0.5f,0}, -1, 0, 1000);
        CHECK(slanted && slanted->x > 500 && slanted->x <= 650);
    }

    Rng rng(3);
    Genome g{};
    for (int i = 0; i < 2000; ++i) {
        mutate(g, rng);
        for (float v : g) CHECK(v >= 0.0f && v <= 1.0f);
    }

    // Bodies stay within what can be drawn and walked.
    for (int i = 0; i < 2000; ++i) {
        for (float& v : g) v = rng.unit();
        const Body body = buildBody(g);
        CHECK(body.legPairs >= 0 && body.legPairs <= 4 && body.bones >= 1 && body.bones <= 4);
        CHECK(body.step > 0.0f && body.mass > 0.0f && body.upkeep > 0.0f);
        CHECK(body.legPairs > 0 || body.walk == 0.0f);
    }

    // The same seed gives the same world.
    Ecosystem a, b;
    a.reset(5);
    b.reset(5);
    for (int i = 0; i < 1500; ++i) {
        a.step();
        b.step();
    }
    CHECK(a.critters().size() == b.critters().size());
    CHECK(a.births() == b.births());

    // Twenty minutes of world time: alive, bounded, many generations, and the
    // two elements have bred different bodies.
    for (std::uint64_t seed : {1u, 2u, 3u}) {
        a.reset(seed);
        const Sample first = a.sample();
        int smallest = first.population, biggest = first.population;
        for (int i = 0; i < static_cast<int>(1200.0f / kTick); ++i) {
            a.step();
            const int n = static_cast<int>(a.critters().size());
            smallest = std::min(smallest, n);
            biggest = std::max(biggest, n);
        }
        const Sample last = a.sample();
        CHECK(smallest > 30);
        CHECK(biggest < Ecosystem::kMaxCritters);
        CHECK(last.generation > 15);
        for (const auto& c : a.critters()) if (c.generation > 0) CHECK(c.parentA != 0 && !c.assisted);
        CHECK(distance(first.mean, last.mean) > 0.03f);
        Genome wet, dry;
        int wets, drys;
        byElement(a, wet, dry, wets, drys);
        CHECK(wets > 10 && drys > 10);
        CHECK(wet[kGills] > dry[kGills] + 0.3f);
        CHECK(wet[kFins] > dry[kFins] + 0.2f);
        float wetWalk = 0, dryWalk = 0;
        for (const Critter& c : a.critters())
            (a.terrain().water(c.pos) ? wetWalk : dryWalk) += std::max(c.body.walk, c.body.crawl);
        CHECK(dryWalk / drys > wetWalk / wets); // land has bred better movers on land
        CHECK(a.historySize() > 100);
        std::printf("seed %u: population %d..%d, now %d, generation %d\n", static_cast<unsigned>(seed),
                    smallest, biggest, last.population, last.generation);
    }

    if (failures) {
        std::printf("%d checks failed\n", failures);
        return 1;
    }
    std::printf("OK\n");
    return 0;
}
