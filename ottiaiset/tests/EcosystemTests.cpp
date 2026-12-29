// The world without engine or window.
//   thengine_ottiaiset_tests                     checks
//   thengine_ottiaiset_tests --report SEED SECS  prints how a world develops
#include "Ecosystem.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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

    Rng rng(3);
    Genome g{};
    for (int i = 0; i < 2000; ++i) {
        mutate(g, rng);
        for (float v : g) CHECK(v >= 0.0f && v <= 1.0f);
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
        CHECK(distance(first.mean, last.mean) > 0.03f);
        Genome wet, dry;
        int wets, drys;
        byElement(a, wet, dry, wets, drys);
        CHECK(wets > 10 && drys > 10);
        CHECK(wet[kGills] > dry[kGills] + 0.3f);
        CHECK(wet[kFins] > dry[kFins] + 0.2f);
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
