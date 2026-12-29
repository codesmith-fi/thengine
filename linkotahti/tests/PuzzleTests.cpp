// Puzzle rules, and a proof that every level can be solved within its par.
// --solve searches throws again and prints them (after changing a level).
#include "Puzzle.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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

// Greedy: take the throw that lights the most new things. Ties go to the first.
static std::vector<Throw> solve(int level) {
    Puzzle p(level);
    for (int i = 0; i < 60 * 3; ++i) p.update(kFrame);
    std::vector<Throw> throws;
    while (!p.solved() && throws.size() < 8) {
        // One thread per direction slice; the lowest index wins ties.
        constexpr int kAngles = 72, kPowers = 9;
        std::vector<int> score(kAngles * kPowers, 0);
        const auto at = [](int i) {
            return Throw{static_cast<float>(i / kPowers) * 6.2831853f / kAngles,
                         static_cast<float>(i % kPowers) / (kPowers - 1)};
        };
        const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::thread> workers;
        for (unsigned w = 0; w < cores; ++w) {
            workers.emplace_back([&, w] {
                for (int i = static_cast<int>(w); i < kAngles * kPowers; i += static_cast<int>(cores)) {
                    Puzzle next = p;
                    play(next, at(i));
                    score[i] = next.progress();
                }
            });
        }
        for (auto& w : workers) w.join();
        const auto top = std::max_element(score.begin(), score.end());
        const Throw bestThrow = at(static_cast<int>(top - score.begin()));
        const bool found = *top > p.progress();
        Puzzle best = p;
        if (found) play(best, bestThrow);
        if (!found) {
            std::printf("level %d: stuck at %d after %zu throws\n", level + 1, p.progress(), throws.size());
            for (const Target& t : p.targets)
                std::printf("  target %.0f,%.0f active %d armed %d\n", t.pos.x, t.pos.y, t.active, t.armed);
            break;
        }
        p = best;
        throws.push_back(bestThrow);
        std::printf("level %d throw {%.4ff, %.3ff}: %d done\n", level + 1, bestThrow.angle, bestThrow.power,
                    p.progress());
    }
    return throws;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--solve") == 0) {
        for (int level = 0; level < kLevelCount; ++level) solve(level);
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
