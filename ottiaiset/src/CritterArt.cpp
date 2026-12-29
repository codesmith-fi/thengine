#include "CritterArt.h"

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

void drawCritter(thengine::VectorBatch& batch, const Critter& c, Vector2 pos, float scale) {
    const Genome& g = c.genes;
    const float r = c.radius() * scale;
    const float fins = g[kFins];
    const Vector2 f{std::cos(c.heading), std::sin(c.heading)}, s{-f.y, f.x};
    const auto at = [&](float along, float across) { return pos + f * (along * r) + s * (across * r); };
    const Color skin = familyColour(g[kHue]);
    const Color dim = mix(skin, {20, 20, 30}, 0.35f);
    const float length = 0.95f + 0.45f * fins, width = 0.72f - 0.22f * fins;

    // Legs, the longer the less of a fish it is.
    if (fins < 0.65f) {
        const int pairs = g[kSize] > 0.4f ? 3 : 2;
        const float reach = 0.55f + 0.85f * (1.0f - fins);
        for (int i = 0; i < pairs; ++i) {
            const float along = 0.55f - 1.1f * i / (pairs - 1.0f);
            for (float side : {-1.0f, 1.0f}) {
                const float swing = 0.35f * std::sin(c.stride + i * kPi + (side > 0 ? kPi : 0.0f));
                const Vector2 knee = at(along + swing * 0.5f, side * (width + reach * 0.55f));
                batch.drawLine(at(along, side * width * 0.6f), knee, r * 0.17f, dim);
                batch.drawLine(knee, at(along + swing - 0.2f, side * (width + reach)), r * 0.12f, dim);
            }
        }
    }
    // Tail and side fins.
    if (fins > 0.3f) {
        const float wag = 0.5f * std::sin(c.stride * 1.4f);
        const Color web = skin.withAlpha(0.7f);
        batch.drawTriangle(at(-length * 0.8f, 0), at(-length - fins, wag + 0.6f * fins),
                           at(-length - fins, wag - 0.6f * fins), web);
        for (float side : {-1.0f, 1.0f})
            batch.drawTriangle(at(0.25f, side * width * 0.7f), at(-0.45f, side * (width + 0.75f * fins)),
                               at(-0.35f, side * width * 0.7f), web);
    }

    Vector2 body[12];
    for (int i = 0; i < 12; ++i) {
        const float a = i * 2.0f * kPi / 12.0f;
        body[i] = at(std::cos(a) * length, std::sin(a) * width);
    }
    batch.fillPolygon(body, 12, mix({14, 16, 26}, skin, 0.7f));
    batch.drawPolyline(body, 12, std::max(1.2f, r * 0.11f), skin, true);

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
        const float bite = 0.12f + 0.1f * std::sin(c.stride * 2.0f);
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
