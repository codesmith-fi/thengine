// The skeletons: whatever the genes, knees fold the right way and legs neither
// cross each other nor go through the body.
#include "Rig.h"
#include "View3D.h"
#include <limits>

#include <cmath>
#include <cstdio>

using namespace ottiaiset;

int main() {
    static_assert(kWebDetailedCritters * kSkinUniformBytes <= kWebUniformBudget);
    static_assert(kWebDetailedCritters == 192);
    Orbit invalid;
    if (!validOrbit(invalid)) return 1;
    invalid.distance = 0;
    if (validOrbit(invalid)) return 1;
    invalid.distance = 100;
    invalid.yaw = std::numeric_limits<float>::quiet_NaN();
    if (validOrbit(invalid)) return 1;
    Rng rng(11);
    Skeleton s;
    int failures = 0, poses = 0;
    int through = 0, under = 0, stretched = 0, sunk = 0, crossed = 0, floating = 0;
    for (int n = 0; n < 4000; ++n) {
        Genome g;
        for (float& v : g) v = rng.unit();
        const Body body = buildBody(g);
        for (const Gait gait : {Gait::Walk, Gait::Crawl, Gait::Swim}) {
            for (int frame = 0; frame < 12; ++frame) {
                pose(g, body, gait, static_cast<float>(frame) * 0.55f + rng.unit(), s);
                ++poses;
                const float total = std::max(body.legLength * 1.25f, body.width * 0.75f * 2.2f);
                for (int i = 0; i < s.legCount; ++i) {
                    const Leg& leg = s.legs[static_cast<std::size_t>(i)];
                    const Joint hip = leg.joint[0], foot = leg.joint[static_cast<std::size_t>(leg.segments)];
                    for (int k = 1; k <= leg.segments; ++k) {
                        const Joint a = leg.joint[static_cast<std::size_t>(k - 1)], b = leg.joint[static_cast<std::size_t>(k)];
                        const float length = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                                                       (a.z - b.z) * (a.z - b.z));
                        if (leg.segments > 1 && std::abs(length - total / static_cast<float>(leg.segments)) > 0.01f)
                            ++stretched;
                        // Outward of the hip: not through the body.
                        if (static_cast<float>(leg.side) * (b.z - hip.z) < -0.02f) ++through;
                        if (gait != Gait::Swim && b.y < -0.05f) ++sunk;
                        // Knees above the straight line from hip to foot.
                        if (k < leg.segments && gait != Gait::Swim) {
                            const float dx = foot.z - hip.z;
                            const float along = std::abs(dx) > 1e-3f ? (b.z - hip.z) / dx : 0.0f;
                            if (b.y < hip.y + (foot.y - hip.y) * std::clamp(along, 0.0f, 1.0f) - 0.02f) ++under;
                        }
                    }
                    if (gait == Gait::Walk && leg.planted && std::abs(foot.y) > 0.05f) ++floating;
                    // The leg behind on the same side stays behind.
                    if (i + 2 < s.legCount) {
                        const Leg& back = s.legs[static_cast<std::size_t>(i + 2)];
                        if (back.joint[static_cast<std::size_t>(back.segments)].x >= foot.x) ++crossed;
                    }
                }
            }
        }
    }
    std::printf("%d poses: through body %d, knee wrong way %d, stretched %d, below ground %d, crossed %d, floating %d\n",
                poses, through, under, stretched, sunk, crossed, floating);
    failures = through + under + stretched + sunk + crossed + floating;
    if (failures) return 1;
    std::printf("OK\n");
    return 0;
}
