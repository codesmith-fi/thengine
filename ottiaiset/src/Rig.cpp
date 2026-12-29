#include "Rig.h"

#include "thengine/animation/InverseKinematics.h"

#include <cmath>

namespace ottiaiset {
namespace {

using thengine::Matrix4x4;
using thengine::Vector3;

constexpr float kPi = 3.14159265f;

// A bone: where it is and its three axes, lengths included.
Matrix4x4 bone(Vector3 at, Vector3 x, Vector3 y, Vector3 z) {
    Matrix4x4 m;
    const float values[16] = {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, at.x, at.y, at.z, 1};
    std::copy(values, values + 16, m.m);
    return m;
}
Matrix4x4 hidden(Vector3 at) { return bone(at, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}); }

// One leg from hip to foot. The knees always fold upwards: the chain is started
// arched in the vertical plane through hip and foot and solved within it.
void solveLeg(Vector3 hip, Vector3 foot, float total, Leg& leg) {
    const int n = leg.segments;
    const std::size_t joints = static_cast<std::size_t>(n) + 1;
    std::array<Vector3, kMaxSegments + 1> rest{}, solved{};
    Vector3 out{foot.x - hip.x, 0, foot.z - hip.z};
    const float reach = out.length();
    out = reach > 1e-4f ? out * (1.0f / reach) : Vector3{0, 0, static_cast<float>(leg.side)};
    const float piece = total / static_cast<float>(n);
    rest[0] = hip;
    for (int i = 0; i < n; ++i) {
        // From steeply up and out to steeply down.
        const float angle = n == 1 ? 0.0f : 1.0f - 2.0f * static_cast<float>(i) / static_cast<float>(n - 1);
        rest[static_cast<std::size_t>(i) + 1] =
            rest[static_cast<std::size_t>(i)] + out * (std::cos(angle) * piece) + Vector3{0, std::sin(angle) * piece, 0};
    }
    if (n == 1) {
        solved[0] = hip;
        solved[1] = foot;
    } else {
        thengine::animation::IKOptions options;
        options.pole = {0, 1, 0};
        options.iterations = 10;
        options.tolerance = 0.005f;
        const std::span<const Vector3> base(rest.data(), joints);
        const std::span<Vector3> result(solved.data(), joints);
        if (n == 2) thengine::animation::solveTwoBone(base, foot, result, options);
        else thengine::animation::solveFabrik(base, foot, result, options);
    }
    for (std::size_t i = 0; i < joints; ++i) leg.joint[i] = {solved[i].x, solved[i].y, solved[i].z};
}

} // namespace

void pose(const Genome& g, const Body& body, Gait gait, float stride, Skeleton& out) {
    const float half = body.length, width = body.width, tall = body.width * 0.75f;
    const float legTotal = std::max(body.legLength * 1.25f, tall * 2.2f);
    const bool walking = gait == Gait::Walk, swimming = gait == Gait::Swim;
    out.height = swimming ? 0.0f : walking ? std::max(tall, 0.55f * legTotal) : tall;

    // Swimmers and crawlers wriggle; the wave grows towards the tail.
    const float wriggle = walking ? 0.0f : (swimming ? 0.25f : 0.55f) * g[kSlender];
    const auto wave = [&](float t) { return wriggle * (1.0f - t) * 0.5f * std::sin(stride + t * 3.0f); };

    // The spine: a ring of skin on each bone, sized to the body there.
    for (int i = 0; i < kRings; ++i) {
        const float a = kPi * static_cast<float>(i) / (kRings - 1.0f);
        const float t = -std::cos(a);
        const float round = std::max(0.04f, std::pow(std::sin(a), 0.75f));
        const float slope = (wave(std::min(1.0f, t + 0.1f)) - wave(std::max(-1.0f, t - 0.1f))) / (0.2f * half);
        Vector3 forward{1, 0, slope};
        forward = forward * (1.0f / forward.length());
        const Vector3 right{-forward.z, 0, forward.x};
        out.bones[static_cast<std::size_t>(kSpine + i)] =
            bone({t * half, out.height, wave(t)}, forward, {0, tall * round, 0}, right * (width * round));
    }

    // Fins: a tail fin that wags and two side fins, grown by the fin gene.
    const float fins = g[kFins];
    const Vector3 tail{-half * 0.92f, out.height, wave(-0.92f)};
    if (fins > 0.3f) {
        const float wag = 0.45f * std::sin(stride * 1.4f);
        out.bones[kTailFin] = bone(tail, Vector3{std::cos(wag), 0, std::sin(wag)} * (fins * 1.2f),
                                   {0, fins * 0.9f, 0}, {0, 0, 1});
    } else {
        out.bones[kTailFin] = hidden(tail);
    }
    for (int s = 0; s < 2; ++s) {
        const float side = s == 0 ? -1.0f : 1.0f;
        const Vector3 at{0.1f * half, out.height - tall * 0.25f, side * width * 0.85f};
        if (fins > 0.3f) {
            const float flap = 0.25f * std::sin(stride + side);
            out.bones[static_cast<std::size_t>(kSideFin + s)] =
                bone(at, {fins, 0, 0}, {0, 1, 0}, {0, -0.25f * fins + flap * 0.3f, side * 0.85f * fins});
        } else {
            out.bones[static_cast<std::size_t>(kSideFin + s)] = hidden(at);
        }
    }

    // Head: eyes grow with sight, jaws belong to meat eaters, gills to gills.
    const float eye = 0.13f + 0.2f * g[kSense];
    for (int s = 0; s < 2; ++s) {
        const float side = s == 0 ? -1.0f : 1.0f;
        out.bones[static_cast<std::size_t>(kEye + s)] =
            bone({half * 0.66f, out.height + tall * 0.62f, side * width * 0.45f}, {eye, 0, 0}, {0, eye, 0}, {0, 0, eye});
        const Vector3 mouth{half * 0.88f, out.height - tall * 0.25f, side * width * 0.3f};
        const float bite = side * (0.12f - 0.2f * std::sin(stride * 2.0f));
        out.bones[static_cast<std::size_t>(kJaw + s)] =
            g[kDiet] > 0.45f ? bone(mouth, {std::cos(bite) * 0.65f, 0, std::sin(bite) * 0.65f}, {0, 0.16f, 0},
                                    {0, 0, 0.16f})
                             : hidden(mouth);
        const float grown = std::max(0.0f, g[kGills] - 0.5f) * 2.0f;
        const Vector3 neck{half * 0.3f, out.height, side * width * 0.82f};
        out.bones[static_cast<std::size_t>(kGill + s)] =
            grown > 0.0f ? bone(neck, {grown, 0, 0}, {0, grown, 0}, {0, 0, side * grown}) : hidden(neck);
    }

    // Legs.
    for (int i = kLegBone; i < kBoneCount; ++i) out.bones[static_cast<std::size_t>(i)] = hidden({0, out.height, 0});
    out.legCount = body.legPairs * 2;
    const int pairs = body.legPairs;
    if (pairs == 0) return;
    // Feet fan out, further apart than the hips, and a step is kept short of the
    // gap between neighbours, so that legs never cross.
    constexpr float kFan = 1.3f;
    const float gap = pairs > 1 ? 1.24f * half * kFan / static_cast<float>(pairs - 1) : legTotal;
    const float step = std::min({body.step, 0.8f * gap, 0.6f * legTotal});
    // Same ground speed with the shortened step: more steps.
    const float cycle = stride * body.step / std::max(0.05f, step);
    for (int i = 0; i < pairs; ++i) {
        const float along = pairs == 1 ? 0.0f : (0.62f - 1.24f * static_cast<float>(i) / (pairs - 1.0f)) * half;
        for (int s = 0; s < 2; ++s) {
            const int index = i * 2 + s;
            Leg& leg = out.legs[static_cast<std::size_t>(index)];
            leg.segments = body.bones;
            leg.side = s == 0 ? -1 : 1;
            const float side = static_cast<float>(leg.side);
            const float t = along / half;
            const float belly = std::max(0.3f, std::pow(std::cos(t * 1.2f), 0.75f));
            const Vector3 hip{along, out.height - tall * 0.2f, wave(t) + side * width * belly * 0.85f};

            const float turn = (cycle + static_cast<float>(i + s) * kPi) / (2.0f * kPi);
            const float phase = turn - std::floor(turn);
            leg.planted = phase < 0.5f;
            const float u = leg.planted ? phase * 2.0f : phase * 2.0f - 1.0f;
            const float slide = leg.planted ? 0.5f - u : -0.5f + u * u * (3.0f - 2.0f * u);
            const float lift = leg.planted ? 0.0f : std::sin(u * kPi);

            Vector3 foot;
            if (swimming) { // folded back, paddling a little
                foot = hip + Vector3{-0.6f * legTotal + slide * 0.2f, -0.35f * legTotal, side * 0.4f * legTotal};
                leg.planted = false;
            } else {
                const float spread = (walking ? 0.6f : 0.8f) * legTotal;
                foot = {along * kFan + slide * step, lift * 0.18f * legTotal, hip.z + side * spread};
            }
            solveLeg(hip, foot, legTotal, leg);
            const float thick = 0.09f + 0.06f * g[kSize] + 0.02f * static_cast<float>(4 - body.bones);
            for (int k = 0; k < leg.segments; ++k) {
                const Joint a = leg.joint[static_cast<std::size_t>(k)], b = leg.joint[static_cast<std::size_t>(k) + 1];
                const Vector3 dir{b.x - a.x, b.y - a.y, b.z - a.z};
                const float length = std::max(1e-4f, dir.length());
                const Vector3 unit = dir * (1.0f / length);
                Vector3 y = unit.cross(std::abs(unit.y) < 0.9f ? Vector3{0, 1, 0} : Vector3{1, 0, 0});
                y = y * (1.0f / y.length());
                const Vector3 z = unit.cross(y);
                const float r = thick * (1.0f - 0.45f * static_cast<float>(k) / static_cast<float>(leg.segments));
                out.bones[static_cast<std::size_t>(kLegBone + index * kMaxSegments + k)] =
                    bone({a.x, a.y, a.z}, dir, y * r, z * r);
            }
        }
    }
}

} // namespace ottiaiset
