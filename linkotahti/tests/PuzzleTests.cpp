// Puzzle rules, and a proof that every level can be solved within its par.
// --solve searches throws again and prints them (after changing a level).
#include "Puzzle.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

using namespace linkotahti::puzzle;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

constexpr float kFrame = 1.0f / 60.0f;

// Runs one throw until the star comes back (or the time is up), then lets things settle.
static void play(Puzzle& p, Throw t) {
    p.launch(t);
    for (int i = 0; i < 60 * 6 && p.flying; ++i) {
        p.update(kFrame);
        CHECK(std::isfinite(p.star.position.x) && std::isfinite(p.star.position.y));
        CHECK(p.star.position.x > -5.0f && p.star.position.x < kWidth + 5.0f);
    }
    p.recall();
    for (int i = 0; i < 60 * 4; ++i) p.update(kFrame);
}

// How far along a level is: targets first, then burst balls and goo closing in.
static float score(const Puzzle& p) {
    float s = 10000.0f * static_cast<float>(p.progress());
    for (const Bubble& b : p.bubbles) s += b.popped ? 500.0f : 0.0f;
    for (const Target& t : p.targets) {
        if (t.kind != TargetKind::Goo || t.active) continue;
        float nearest = 600.0f;
        for (const Goo& g : p.goo) nearest = std::min(nearest, (g.home - t.pos).length());
        s += 600.0f - nearest;
    }
    return s;
}

// Greedy: take the throw that gets furthest. Ties go to the first.
static std::vector<Throw> solve(int level) {
    Puzzle p(level);
    for (int i = 0; i < 60 * 3; ++i) p.update(kFrame);
    std::vector<Throw> throws;
    while (!p.solved() && throws.size() < 8) {
        constexpr int kAngles = 72, kPowers = 9;
        const int kinds = p.gooLeft > 0 ? 2 : 1;
        std::vector<float> scores(static_cast<std::size_t>(kAngles * kPowers * kinds), 0.0f);
        const auto at = [](int i) {
            const int k = i % (kAngles * kPowers);
            return Throw{static_cast<float>(k / kPowers) * 6.2831853f / kAngles,
                         static_cast<float>(k % kPowers) / (kPowers - 1), i >= kAngles * kPowers};
        };
        const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::thread> workers;
        for (unsigned w = 0; w < cores; ++w) {
            workers.emplace_back([&, w] {
                for (std::size_t i = w; i < scores.size(); i += cores) {
                    Puzzle next = p;
                    play(next, at(static_cast<int>(i)));
                    scores[i] = score(next);
                }
            });
        }
        for (auto& w : workers) w.join();
        const auto top = std::max_element(scores.begin(), scores.end());
        const Throw best = at(static_cast<int>(top - scores.begin()));
        if (*top <= score(p) + 1.0f) {
            std::printf("level %d: stuck at %d after %zu throws\n", level + 1, p.progress(), throws.size());
            for (const Target& t : p.targets)
                std::printf("  target %.0f,%.0f active %d armed %d\n", t.pos.x, t.pos.y, t.active, t.armed);
            break;
        }
        play(p, best);
        throws.push_back(best);
        std::printf("level %d throw {%.4ff, %.3ff%s}: %d done, score %.0f\n", level + 1, best.angle, best.power,
                    best.goo ? ", true" : "", p.progress(), score(p));
        std::fflush(stdout);
    }
    return throws;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--solve") == 0) {
        for (int level = argc > 2 ? std::atoi(argv[2]) - 1 : 0; level < kLevelCount; ++level) solve(level);
        return 0;
    }

    // Every level is solvable within its par.
    for (int level = 0; level < kLevelCount; ++level) {
        Puzzle p(level);
        for (int i = 0; i < 60 * 3; ++i) p.update(kFrame);
        CHECK(!p.solved());
        for (const Throw& t : Puzzle::solution(level)) play(p, t);
        std::printf("level %d: %d throws, par %d\n", level + 1, p.throws, Puzzle::par(level));
        CHECK(p.solved());
        CHECK(p.throws <= Puzzle::par(level));
    }
    // The aim line tells the truth about a throw.
    {
        Puzzle p(0);
        const Throw t = Puzzle::solution(0).front();
        const Preview shown = p.preview(t);
        CHECK(!shown.lights.empty());
        CHECK(p.throws == 0 && p.progress() == 0); // looking changes nothing
        p.launch(t);
        for (std::size_t i = 1; i < shown.path.size(); ++i) {
            p.update(kFrame);
            CHECK((p.star.position - shown.path[i]).length() < 2.0f);
        }
        for (int i : shown.lights) CHECK(p.targets[static_cast<std::size_t>(i)].active);
        CHECK(!p.canRecall() || p.litTime <= kLitTime - kRecallDelay);
    }
    // Balls burst only three or more at a time, and the burst dam lets the water down.
    {
        Puzzle p(4);
        for (int i = 0; i < 60 * 3; ++i) p.update(kFrame);
        for (const auto& drop : p.water.particles) CHECK(drop.position.y < 330.0f); // the dam holds
        CHECK(!p.targets[1].armed);
        const auto hit = [&p](int i) {
            p.launch({0.0f, 0.0f});
            p.star.position = p.bubbles[static_cast<std::size_t>(i)].pos + Vector2(0.0f, 30.0f);
            p.star.velocity = {};
            p.update(kFrame);
            p.recall();
        };
        p.bubbles[6].colour = 9; // a lone ball
        hit(6);
        CHECK(!p.bubbles[6].popped);
        hit(8);
        CHECK(p.bubbles[2].popped && p.bubbles[9].popped && !p.bubbles[0].popped);
        for (int i = 0; i < 60 * 8; ++i) p.update(kFrame);
        std::printf("float at %.0f after the burst\n", p.buoy.position.y);
        CHECK(p.targets[1].armed);
    }
    // Goo takes hold next to a post and costs one ball; a miss is free.
    {
        Puzzle p(3);
        p.launch({-0.9f, 0.6f, true});
        for (int i = 0; i < 60 * 4 && p.flying; ++i) p.update(kFrame);
        p.launch({3.1f, 0.0f, true});
        const int before = p.throws;
        for (int i = 0; i < 60 * 4 && p.flying; ++i) p.update(kFrame);
        CHECK(p.gooLeft == 8 - static_cast<int>(p.goo.size()));
        CHECK(p.throws <= before);
    }
    // Switches light only in order.
    {
        Puzzle p(0);
        p.star.position = p.targets[1].pos;
        p.litTime = kLitTime;
        p.update(kFrame);
        CHECK(!p.targets[1].active);
    }
    // The float counts only after the valve has filled its tank.
    {
        Puzzle p(1);
        CHECK(!p.targets[1].armed);
        p.star.position = p.targets[0].pos;
        p.litTime = kLitTime;
        p.update(kFrame);
        CHECK(p.targets[0].active);
        for (int i = 0; i < 60 * 8; ++i) p.update(kFrame);
        std::printf("float at %.0f with %zu drops\n", p.buoy.position.y, p.water.particles.size());
        CHECK(p.targets[1].armed);
    }
    // The rope never lets the star farther than its length, and recall brings it back.
    {
        Puzzle p(0);
        p.launch({-0.3f, 1.0f});
        float farthest = 0.0f;
        for (int i = 0; i < 60 * 6 && p.flying; ++i) {
            p.update(kFrame);
            farthest = std::fmax(farthest, (p.star.position - p.ship).length());
        }
        CHECK(farthest > 300.0f);
        CHECK(farthest <= p.ropeLength + 5.0f);
        p.recall();
        CHECK((p.star.position - p.ship).length() < 1.0f);
    }
    return failures ? 1 : 0;
}
