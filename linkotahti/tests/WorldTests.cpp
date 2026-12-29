#include "World.h"

#include <cmath>
#include <cstdio>

using namespace linkotahti;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

// A simple player: circles (spinning the orb) and backs away from anything close.
static Input bot(const World& w, float t) {
    Vec move{std::cos(t * 5.0f), std::sin(t * 5.0f)};
    move += (Vec{kWidth / 2, kHeight / 2} - w.ship) * (1.0f / 300.0f);
    for (const Enemy& e : w.enemies) {
        const Vec away = w.ship - e.pos;
        if (e.spawnTime <= 0.0f && away.length() < 130.0f) move += away.normalized() * 2.0f;
    }
    return {move, std::fmod(t, 2.0f) < 0.9f};
}

int main() {
    // Standing still with no help ends the game.
    World idle(3);
    for (int i = 0; i < 60 * 120 && !idle.over; ++i) idle.update(1.0f / 60, {});
    CHECK(idle.over);

    // Swinging the orb scores and clears waves, for several seeds.
    int bestWave = 0;
    for (unsigned seed = 1; seed <= 5; ++seed) {
        World w(seed);
        float t = 0.0f;
        for (int i = 0; i < 60 * 90 && !w.over; ++i, t += 1.0f / 60) {
            w.update(1.0f / 60, bot(w, t));
            CHECK(std::isfinite(w.orb.x) && std::isfinite(w.ship.y));
        }
        std::printf("seed %u: wave %d, score %d, lives %d, %.0f s\n", seed, w.wave, w.score, w.lives, t);
        CHECK(w.score > 0);
        bestWave = w.wave > bestWave ? w.wave : bestWave;
    }
    CHECK(bestWave >= 3);
    return failures ? 1 : 0;
}
