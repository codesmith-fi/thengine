#include "CritterArt.h"

#include "thengine/animation/InverseKinematics.h"

#include <array>
#include <cmath>

namespace ottiaiset {
namespace {

using thengine::Color;
using thengine::Vector2;

constexpr float kPi = 3.14159265f;

Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const auto channel = [t](int x, int y) { return static_cast<std::uint8_t>(x + (y - x) * t); };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a)};
}

Color groundColour(float height) {
    if (height < 0.0f) return mix({24, 72, 100}, {6, 20, 46}, -height * 1.6f);
    if (height < 0.07f) return mix({92, 80, 52}, {66, 68, 40}, height / 0.07f);
    return mix({42, 62, 34}, {20, 36, 24}, (height - 0.07f) * 1.6f);
}

// One leg of one to four bones: the foot goes where the gait wants it, and the
// engine's IK finds the joints in between.
void drawLeg(thengine::VectorBatch& batch, Vector2 hip, Vector2 foot, Vector2 outward, Vector2 kneeSide,
             float total, int bones, float width, Color color) {
    using thengine::Vector3;
    std::array<Vector3, 5> rest{}, leg{};
    const std::size_t joints = static_cast<std::size_t>(bones) + 1;
    // A slight zigzag to start from, so every joint knows which way to fold.
    const float bone = total / static_cast<float>(bones);
    for (std::size_t i = 0; i < joints; ++i) {
        const float along = bone * static_cast<float>(i);
        const float zig = i % 2 == 1 ? bone * 0.3f : 0.0f;
        rest[i] = {hip.x + outward.x * along + kneeSide.x * zig, hip.y + outward.y * along + kneeSide.y * zig, 0};
    }
    if (bones == 1) {
        leg = rest;
        leg[1] = {foot.x, foot.y, 0};
    } else {
        thengine::animation::IKOptions options;
        options.pole = {kneeSide.x, kneeSide.y, 0};
        options.iterations = 6;
        options.tolerance = 0.1f;
        const std::span<const Vector3> base(rest.data(), joints);
        const std::span<Vector3> out(leg.data(), joints);
        if (bones == 2) thengine::animation::solveTwoBone(base, {foot.x, foot.y, 0}, out, options);
        else thengine::animation::solveFabrik(base, {foot.x, foot.y, 0}, out, options);
    }
    for (std::size_t i = 1; i < joints; ++i) {
        const float taper = 1.0f - 0.45f * static_cast<float>(i - 1) / static_cast<float>(bones);
        batch.drawLine({leg[i - 1].x, leg[i - 1].y}, {leg[i].x, leg[i].y}, width * taper, color);
        if (i + 1 < joints) batch.fillCircle({leg[i].x, leg[i].y}, width * 0.55f, color, 6);
    }
    batch.fillCircle({leg[joints - 1].x, leg[joints - 1].y}, width * 0.6f, color, 6);
}

} // namespace

void Ground::build(const Terrain& terrain) {
    m_triangles.clear();
    m_shores.clear();
    m_ripples.clear();
    constexpr float kCell = Terrain::kCell;
    for (int y = 0; y < Terrain::kRows; ++y) {
        for (int x = 0; x < Terrain::kColumns; ++x) {
            const Vector2 p[4] = {{x * kCell, y * kCell}, {(x + 1) * kCell, y * kCell},
                                  {(x + 1) * kCell, (y + 1) * kCell}, {x * kCell, (y + 1) * kCell}};
            const float h[4] = {terrain.corner(x, y), terrain.corner(x + 1, y), terrain.corner(x + 1, y + 1),
                                terrain.corner(x, y + 1)};
            // Cut the square along the shore: one polygon of water, one of land.
            Vector2 cut[2];
            int cuts = 0;
            for (int side = 0; side < 2; ++side) {
                const bool wet = side == 0;
                Vector2 poly[8];
                float sum = 0.0f;
                int n = 0;
                for (int i = 0; i < 4; ++i) {
                    const int j = (i + 1) % 4;
                    if ((h[i] < 0.0f) == wet) {
                        poly[n++] = p[i];
                        sum += h[i];
                    }
                    if ((h[i] < 0.0f) != (h[j] < 0.0f)) {
                        const Vector2 at = Vector2::lerp(p[i], p[j], h[i] / (h[i] - h[j]));
                        poly[n++] = at;
                        if (wet && cuts < 2) cut[cuts++] = at;
                    }
                }
                if (n < 3) continue;
                const Color color = groundColour(sum / static_cast<float>(n));
                for (int i = 1; i + 1 < n; ++i) m_triangles.push_back({poly[0], poly[i], poly[i + 1], color});
            }
            if (cuts == 2) m_shores.push_back({cut[0], cut[1]});
            if ((x * 7 + y * 13) % 41 == 0 && h[0] < -0.15f) m_ripples.push_back(p[0]);
        }
    }
}

void Ground::draw(thengine::VectorBatch& batch, Vector2 min, Vector2 max, float time) const {
    const auto seen = [&](Vector2 p) {
        return p.x > min.x - 40 && p.x < max.x + 40 && p.y > min.y - 40 && p.y < max.y + 40;
    };
    for (const Triangle& t : m_triangles)
        if (seen(t.a)) batch.drawTriangle(t.a, t.b, t.c, t.color);
    for (const Shore& s : m_shores)
        if (seen(s.a)) batch.drawLine(s.a, s.b, 2.5f, {130, 190, 190, 150});
    for (const Vector2& p : m_ripples) {
        if (!seen(p)) continue;
        const float wave = std::sin(time * 1.3f + p.x * 0.05f + p.y * 0.03f);
        batch.drawArc({p.x + wave * 5.0f, p.y}, 11.0f, 0.5f, kPi - 0.5f, 1.5f,
                      Color{90, 150, 190, static_cast<std::uint8_t>(50 + 40 * wave)}, 6);
    }
}

Color familyColour(float hue) {
    // Three waves a third of a turn apart: every hue bright enough to see.
    const float a = hue * 2.0f * kPi * 0.85f;
    return Color::fromFloats(0.62f + 0.38f * std::cos(a), 0.62f + 0.38f * std::cos(a - 2.094f),
                             0.62f + 0.38f * std::cos(a - 4.189f));
}

void drawCritter(thengine::VectorBatch& batch, const Critter& c, bool wet, float ahead, float scale) {
    const Genome& g = c.genes;
    const Body& build = c.body;
    const float r = c.radius() * scale;
    const float fins = g[kFins];
    const Vector2 f{std::cos(c.heading), std::sin(c.heading)}, s{-f.y, f.x};
    const Vector2 pos = Vector2{c.pos.x, c.pos.y} + f * ahead;
    const auto at = [&](float along, float across) { return pos + f * (along * r) + s * (across * r); };
    // The simulation turns half a gait cycle for every step taken.
    const float stride = c.stride + ahead / c.stepLength() * kPi;
    const Color skin = familyColour(g[kHue]);
    const Color dim = mix(skin, {20, 20, 30}, 0.35f);
    const float length = build.length, width = build.width;
    // Swimmers and crawlers wriggle; the wave grows towards the tail.
    const Gait gait = gaitIn(build, wet);
    const float wriggle = gait == Gait::Walk ? 0.0f : (gait == Gait::Crawl ? 0.55f : 0.25f) * g[kSlender];
    const auto spine = [&](float t) { // -1 tail .. 1 head
        return wriggle * (1.0f - t) * 0.5f * std::sin(stride + t * 3.0f);
    };

    // Legs. Each foot stays put on the ground while the body passes over it,
    // then swings forward; neighbours and opposite legs take turns.
    if (build.legPairs > 0) {
        const int pairs = build.legPairs;
        // A planted foot drifts back one step, in drawn radii.
        const float step = build.step / scale;
        for (int i = 0; i < pairs; ++i) {
            const float along = pairs == 1 ? 0.0f : (0.62f - 1.24f * i / (pairs - 1.0f)) * length;
            for (int side : {-1, 1}) {
                const float turn = (stride + (i + (side > 0 ? 1 : 0)) * kPi) / (2.0f * kPi);
                const float phase = turn - std::floor(turn);
                const bool planted = phase < 0.5f;
                const float t = planted ? phase * 2.0f : phase * 2.0f - 1.0f;
                const float slide = planted ? 0.5f - t : -0.5f + t * t * (3.0f - 2.0f * t);
                const float lift = planted ? 0.0f : std::sin(t * kPi);
                const float sideways = static_cast<float>(side);
                const float root = spine(along / length);
                drawLeg(batch, at(along, root + sideways * width * 0.6f),
                        at(along + slide * step,
                           root + sideways * (width * 0.6f + build.legLength * (0.85f - 0.15f * lift))),
                        s * sideways, f * (along >= 0.0f ? 1.0f : -1.0f), r * build.legLength * 1.15f,
                        build.bones, r * 0.17f, dim);
            }
        }
    }
    // Tail and side fins.
    if (fins > 0.3f) {
        const float wag = 0.5f * std::sin(stride * 1.4f) + spine(-1.0f);
        const Color web = skin.withAlpha(0.7f);
        batch.drawTriangle(at(-length * 0.85f, spine(-0.85f)), at(-length - fins, wag + 0.6f * fins),
                           at(-length - fins, wag - 0.6f * fins), web);
        for (float side : {-1.0f, 1.0f})
            batch.drawTriangle(at(0.25f, side * width * 0.7f), at(-0.45f, side * (width + 0.75f * fins)),
                               at(-0.35f, side * width * 0.7f), web);
    }

    // The body, as slices along a spine so that it can bend.
    constexpr int kSlices = 9;
    Vector2 left[kSlices], right[kSlices], outline[2 * kSlices];
    for (int i = 0; i < kSlices; ++i) {
        const float a = kPi * i / (kSlices - 1.0f);
        const float t = -std::cos(a);
        const float half = width * std::max(0.12f, std::sin(a));
        left[i] = at(t * length, spine(t) - half);
        right[i] = at(t * length, spine(t) + half);
        outline[i] = left[i];
        outline[2 * kSlices - 1 - i] = right[i];
    }
    const Color flesh = mix({14, 16, 26}, skin, 0.7f);
    for (int i = 1; i < kSlices; ++i) {
        batch.drawTriangle(left[i - 1], left[i], right[i], flesh);
        batch.drawTriangle(left[i - 1], right[i], right[i - 1], flesh);
    }
    batch.drawPolyline(outline, 2 * kSlices, std::max(1.2f, r * 0.11f), skin, true);

    // Gills: red feathers behind the head.
    if (g[kGills] > 0.5f) {
        const float grown = (g[kGills] - 0.5f) * 2.0f;
        for (float side : {-1.0f, 1.0f})
            for (int i = 0; i < 3; ++i)
                batch.drawLine(at(0.3f - 0.2f * i, side * width * 0.75f),
                               at(0.12f - 0.24f * i, side * (width + 0.45f * grown)), r * 0.09f,
                               {255, 90, 120, 230});
    }
    // Jaws of a meat eater.
    if (g[kDiet] > 0.45f) {
        const float bite = 0.12f + 0.1f * std::sin(stride * 2.0f);
        for (float side : {-1.0f, 1.0f})
            batch.drawTriangle(at(length * 0.85f, side * 0.38f), at(length + 0.55f, side * bite),
                               at(length * 0.95f, side * 0.06f), {255, 70, 60});
        for (float side : {-1.0f, 1.0f})
            batch.drawTriangle(at(-0.1f, side * width), at(-0.4f, side * (width + 0.4f)), at(-0.45f, side * width),
                               {255, 70, 60, 220});
    }
    // Eyes grow with the sense of sight.
    const float eye = r * (0.13f + 0.2f * g[kSense]);
    for (float side : {-1.0f, 1.0f}) {
        const Vector2 where = at(length * 0.55f, side * width * 0.55f);
        batch.fillCircle(where, eye, {235, 240, 255}, 8);
        batch.fillCircle(where + f * (eye * 0.35f), eye * 0.5f, {10, 10, 20}, 6);
    }
    // Short of breath.
    if (c.oxygen < 0.35f) batch.drawCircle(at(0, 0), r * 1.7f, 1.5f, {120, 200, 255, 180}, 14);
}

} // namespace ottiaiset
