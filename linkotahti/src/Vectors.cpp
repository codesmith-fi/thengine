#include "Vectors.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace linkotahti {

using thengine::Color;
using thengine::Vector2;

namespace {

struct Point3 { float x, y, z; };

Point3 turn(Point3 p, float yaw, float pitch) {
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    const Point3 q{p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy};
    return {q.x, q.y * cp - q.z * sp, q.y * sp + q.z * cp};
}

} // namespace

void drawGlenz(thengine::VectorBatch& batch, Vector2 centre, float radius, float spike, float time,
               Color a, Color b) {
    // Octahedron: six tips, and a raised point over each of the eight faces.
    static constexpr std::array<Point3, 6> kTips{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    struct Face { Point3 p[3]; float depth; bool odd; };
    std::array<Face, 24> faces;
    int count = 0;
    const float yaw = time * 1.7f, pitch = time * 1.1f;
    for (int octant = 0; octant < 8; ++octant) {
        const Point3 corner[3] = {kTips[octant & 1 ? 1 : 0], kTips[octant & 2 ? 3 : 2], kTips[octant & 4 ? 5 : 4]};
        const float k = spike / 3.0f;
        const Point3 mid{(corner[0].x + corner[1].x + corner[2].x) * k,
                         (corner[0].y + corner[1].y + corner[2].y) * k,
                         (corner[0].z + corner[1].z + corner[2].z) * k};
        for (int i = 0; i < 3; ++i) {
            Face& f = faces[count++];
            f.p[0] = turn(corner[i], yaw, pitch);
            f.p[1] = turn(corner[(i + 1) % 3], yaw, pitch);
            f.p[2] = turn(mid, yaw, pitch);
            f.depth = f.p[0].z + f.p[1].z + f.p[2].z;
            f.odd = ((octant & 1) + ((octant >> 1) & 1) + ((octant >> 2) & 1)) % 2 != 0;
        }
    }
    std::sort(faces.begin(), faces.end(), [](const Face& l, const Face& r) { return l.depth < r.depth; });

    const auto screen = [&](Point3 p) { return Vector2(centre.x + p.x * radius, centre.y + p.y * radius); };
    for (const Face& f : faces) {
        const Vector2 p0 = screen(f.p[0]), p1 = screen(f.p[1]), p2 = screen(f.p[2]);
        const Color c = f.odd ? a : b;
        const float near = std::clamp(0.5f + f.depth / 6.0f, 0.0f, 1.0f);
        batch.drawTriangle(p0, p1, p2, c.withAlpha(0.10f + 0.28f * near));
        batch.drawLine(p0, p1, 1.5f, c.withAlpha(0.25f + 0.55f * near));
    }
}

void drawJelly(thengine::VectorBatch& batch, const thengine::SoftBody2D& body, Color color) {
    const auto& nodes = body.nodes();
    const std::size_t n = body.perimeterCount();
    if (n < 3) return;
    const Vector2 middle = body.centerOfMass();
    for (std::size_t i = 0; i < n; ++i) {
        const Vector2 p = nodes[i].position, q = nodes[(i + 1) % n].position;
        batch.drawTriangle(middle, p, q, color.withAlpha(i % 2 ? 0.34f : 0.22f));
        batch.drawLine(p, q, 3.0f, color);
    }
    // A highlight that wobbles with the body.
    for (std::size_t i = n * 6 / 10; i < n * 8 / 10; ++i) {
        batch.drawLine(Vector2::lerp(middle, nodes[i].position, 0.72f),
                       Vector2::lerp(middle, nodes[i + 1].position, 0.72f), 2.0f, Color{255, 255, 255, 150});
    }
}

void drawRing(thengine::VectorBatch& batch, Vector2 centre, float radius, float thickness, Color color) {
    batch.drawCircle(centre, radius, thickness, color, 32);
}

} // namespace linkotahti
