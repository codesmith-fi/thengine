#include "thengine/graphics3d/Primitives3D.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/math/Math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace thengine::g3d {

namespace {

inline void colorToFloats(const Color& c, float& r, float& g, float& b, float& a) {
    r = static_cast<float>(c.r) / 255.0f;
    g = static_cast<float>(c.g) / 255.0f;
    b = static_cast<float>(c.b) / 255.0f;
    a = static_cast<float>(c.a) / 255.0f;
}

// Compute normal transform (cofactor / inverse-transpose of upper-left 3x3)
// so non-uniformly scaled primitives keep accurate outward surface normals.
Vector3 transformNormal(const Matrix4x4& m, const Vector3& n) {
    const float a00 = m.m[0], a01 = m.m[4], a02 = m.m[8];
    const float a10 = m.m[1], a11 = m.m[5], a12 = m.m[9];
    const float a20 = m.m[2], a21 = m.m[6], a22 = m.m[10];

    const float c00 = a11 * a22 - a12 * a21;
    const float c01 = -(a10 * a22 - a12 * a20);
    const float c02 = a10 * a21 - a11 * a20;

    const float c10 = -(a01 * a22 - a02 * a21);
    const float c11 = a00 * a22 - a02 * a20;
    const float c12 = -(a00 * a21 - a01 * a20);

    const float c20 = a01 * a12 - a02 * a11;
    const float c21 = -(a00 * a12 - a02 * a10);
    const float c22 = a00 * a11 - a01 * a10;

    Vector3 out(
        c00 * n.x + c01 * n.y + c02 * n.z,
        c10 * n.x + c11 * n.y + c12 * n.z,
        c20 * n.x + c21 * n.y + c22 * n.z
    );
    return (out.lengthSquared() > 1.0e-12f) ? out.normalized() : Vector3(0.0f, 1.0f, 0.0f);
}

uint64_t edgeKey(uint32_t a, uint32_t b) {
    const uint32_t lo = std::min(a, b);
    const uint32_t hi = std::max(a, b);
    return (static_cast<uint64_t>(lo) << 32) | static_cast<uint64_t>(hi);
}

} // namespace

void MeshBuilder3D::clear() {
    m_data.vertices.clear();
    m_data.indices.clear();
}

MeshBuilder3D& MeshBuilder3D::append(const MeshData3D& part,
                                     const Matrix4x4& transform,
                                     const Color& tint) {
    if (part.vertices.empty() || part.indices.empty()) {
        return *this;
    }

    float tr = 1.0f, tg = 1.0f, tb = 1.0f, ta = 1.0f;
    colorToFloats(tint, tr, tg, tb, ta);

    const uint32_t baseVertex = static_cast<uint32_t>(m_data.vertices.size());
    m_data.vertices.reserve(m_data.vertices.size() + part.vertices.size());
    m_data.indices.reserve(m_data.indices.size() + part.indices.size());

    for (const Vertex3D& src : part.vertices) {
        Vertex3D dst;
        dst.position = transform.transformPoint(src.position);
        dst.normal = transformNormal(transform, src.normal);
        dst.localPos = dst.position;
        dst.r = src.r * tr;
        dst.g = src.g * tg;
        dst.b = src.b * tb;
        dst.a = src.a * ta;
        m_data.vertices.push_back(dst);
    }

    for (uint32_t idx : part.indices) {
        m_data.indices.push_back(baseVertex + idx);
    }

    return *this;
}

MeshBuilder3D& MeshBuilder3D::append(const MeshData3D& part,
                                     const Vector3& translation,
                                     const Quaternion& rotation,
                                     const Vector3& scale,
                                     const Color& tint) {
    const Matrix4x4 t = Matrix4x4::createTranslation(translation.x, translation.y, translation.z);
    const Matrix4x4 r = rotation.normalized().toMatrix4x4();
    const Matrix4x4 s = Matrix4x4::createScale(scale.x, scale.y, scale.z);
    return append(part, t * r * s, tint);
}

std::shared_ptr<Mesh3D> MeshBuilder3D::build(Renderer& renderer) const {
    return Mesh3D::create(renderer, m_data.vertices, m_data.indices);
}

namespace Primitives3D {

MeshData3D createCube(float size, const Color& color) {
    MeshData3D mesh;
    const float h = size * 0.5f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    colorToFloats(color, r, g, b, a);

    struct Face {
        Vector3 normal;
        std::array<Vector3, 4> corners; // CCW outward
    };

    const std::array<Face, 6> faces = {{
        // +Z (front)
        { { 0,  0,  1}, {{ {-h, -h,  h}, { h, -h,  h}, { h,  h,  h}, {-h,  h,  h} }} },
        // -Z (back)
        { { 0,  0, -1}, {{ { h, -h, -h}, {-h, -h, -h}, {-h,  h, -h}, { h,  h, -h} }} },
        // +X (right)
        { { 1,  0,  0}, {{ { h, -h,  h}, { h, -h, -h}, { h,  h, -h}, { h,  h,  h} }} },
        // -X (left)
        { {-1,  0,  0}, {{ {-h, -h, -h}, {-h, -h,  h}, {-h,  h,  h}, {-h,  h, -h} }} },
        // +Y (top)
        { { 0,  1,  0}, {{ {-h,  h,  h}, { h,  h,  h}, { h,  h, -h}, {-h,  h, -h} }} },
        // -Y (bottom)
        { { 0, -1,  0}, {{ {-h, -h, -h}, { h, -h, -h}, { h, -h,  h}, {-h, -h,  h} }} },
    }};

    mesh.vertices.reserve(24);
    mesh.indices.reserve(36);

    const float invHalf = (h > 1.0e-6f) ? (0.5f / h) : 1.0f;

    for (const auto& face : faces) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        for (const Vector3& p : face.corners) {
            Vertex3D v;
            v.position = p;
            v.normal = face.normal;
            v.localPos = p * invHalf; // normalized [-0.5, 0.5]
            v.r = r; v.g = g; v.b = b; v.a = a;
            mesh.vertices.push_back(v);
        }
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 3);
    }

    return mesh;
}

MeshData3D createIcosphere(int subdivisions, float radius, const Color& color) {
    const int subs = std::clamp(subdivisions, 0, 6);
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    colorToFloats(color, r, g, b, a);

    const float phi = (1.0f + std::sqrt(5.0f)) * 0.5f;
    std::vector<Vector3> unitVerts = {
        Vector3(-1.0f,  phi, 0.0f).normalized(),
        Vector3( 1.0f,  phi, 0.0f).normalized(),
        Vector3(-1.0f, -phi, 0.0f).normalized(),
        Vector3( 1.0f, -phi, 0.0f).normalized(),

        Vector3(0.0f, -1.0f,  phi).normalized(),
        Vector3(0.0f,  1.0f,  phi).normalized(),
        Vector3(0.0f, -1.0f, -phi).normalized(),
        Vector3(0.0f,  1.0f, -phi).normalized(),

        Vector3( phi, 0.0f, -1.0f).normalized(),
        Vector3( phi, 0.0f,  1.0f).normalized(),
        Vector3(-phi, 0.0f, -1.0f).normalized(),
        Vector3(-phi, 0.0f,  1.0f).normalized(),
    };

    std::vector<uint32_t> indices = {
        0, 11, 5,   0, 5, 1,    0, 1, 7,    0, 7, 10,   0, 10, 11,
        1, 5, 9,    5, 11, 4,   11, 10, 2,  10, 7, 6,   7, 1, 8,
        3, 9, 4,    3, 4, 2,    3, 2, 6,    3, 6, 8,    3, 8, 9,
        4, 9, 5,    2, 4, 11,   6, 2, 10,   8, 6, 7,    9, 8, 1
    };

    // Enforce CCW outward winding on base icosahedron.
    for (size_t i = 0; i < indices.size(); i += 3) {
        const Vector3& v0 = unitVerts[indices[i]];
        const Vector3& v1 = unitVerts[indices[i + 1]];
        const Vector3& v2 = unitVerts[indices[i + 2]];
        if ((v1 - v0).cross(v2 - v0).dot(v0) < 0.0f) {
            std::swap(indices[i + 1], indices[i + 2]);
        }
    }

    for (int s = 0; s < subs; ++s) {
        std::unordered_map<uint64_t, uint32_t> midpointCache;
        midpointCache.reserve(indices.size());
        std::vector<uint32_t> nextIndices;
        nextIndices.reserve(indices.size() * 4);

        auto getMidpoint = [&](uint32_t i0, uint32_t i1) -> uint32_t {
            const uint64_t key = edgeKey(i0, i1);
            auto it = midpointCache.find(key);
            if (it != midpointCache.end()) {
                return it->second;
            }
            const Vector3 mid = (unitVerts[i0] + unitVerts[i1]).normalized();
            const uint32_t idx = static_cast<uint32_t>(unitVerts.size());
            unitVerts.push_back(mid);
            midpointCache.emplace(key, idx);
            return idx;
        };

        for (size_t i = 0; i < indices.size(); i += 3) {
            const uint32_t i0 = indices[i];
            const uint32_t i1 = indices[i + 1];
            const uint32_t i2 = indices[i + 2];

            const uint32_t m01 = getMidpoint(i0, i1);
            const uint32_t m12 = getMidpoint(i1, i2);
            const uint32_t m20 = getMidpoint(i2, i0);

            nextIndices.insert(nextIndices.end(), {
                i0,  m01, m20,
                i1,  m12, m01,
                i2,  m20, m12,
                m01, m12, m20
            });
        }

        indices = std::move(nextIndices);
    }

    MeshData3D mesh;
    mesh.vertices.reserve(unitVerts.size());
    for (const Vector3& dir : unitVerts) {
        Vertex3D v;
        v.position = dir * radius;
        v.normal = dir;
        v.localPos = dir; // unit sphere coordinates for seamless 3D FBM
        v.r = r; v.g = g; v.b = b; v.a = a;
        mesh.vertices.push_back(v);
    }
    mesh.indices = std::move(indices);
    return mesh;
}

MeshData3D createCylinder(float radius, float height, int segments, bool capped, const Color& color) {
    const int segs = std::max(3, segments);
    const float halfH = height * 0.5f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    colorToFloats(color, r, g, b, a);

    MeshData3D mesh;
    const uint32_t sideBase = 0;
    mesh.vertices.reserve(static_cast<size_t>(segs + 1) * 2 + (capped ? static_cast<size_t>(segs) * 2 + 2 : 0));

    // Side ring vertices (bottom = 2*i, top = 2*i + 1)
    for (int i = 0; i < segs; ++i) {
        const float theta = math::TWO_PI * static_cast<float>(i) / static_cast<float>(segs);
        const float cs = std::cos(theta);
        const float sn = std::sin(theta);
        const Vector3 n(cs, 0.0f, sn);

        Vertex3D bot;
        bot.position = Vector3(radius * cs, -halfH, radius * sn);
        bot.normal = n;
        bot.localPos = Vector3(cs * 0.5f, -0.5f, sn * 0.5f);
        bot.r = r; bot.g = g; bot.b = b; bot.a = a;

        Vertex3D top;
        top.position = Vector3(radius * cs, halfH, radius * sn);
        top.normal = n;
        top.localPos = Vector3(cs * 0.5f, 0.5f, sn * 0.5f);
        top.r = r; top.g = g; top.b = b; top.a = a;

        mesh.vertices.push_back(bot);
        mesh.vertices.push_back(top);
    }

    for (int i = 0; i < segs; ++i) {
        const uint32_t next = static_cast<uint32_t>((i + 1) % segs);
        const uint32_t b0 = sideBase + static_cast<uint32_t>(i) * 2;
        const uint32_t t0 = b0 + 1;
        const uint32_t b1 = sideBase + next * 2;
        const uint32_t t1 = b1 + 1;

        // CCW outward: (+Y) x (+theta) points radially outward
        mesh.indices.push_back(b0);
        mesh.indices.push_back(t0);
        mesh.indices.push_back(t1);

        mesh.indices.push_back(b0);
        mesh.indices.push_back(t1);
        mesh.indices.push_back(b1);
    }

    if (capped) {
        // Top cap (+Y normal)
        const uint32_t topCenterIdx = static_cast<uint32_t>(mesh.vertices.size());
        Vertex3D topCenter;
        topCenter.position = Vector3(0.0f, halfH, 0.0f);
        topCenter.normal = Vector3(0.0f, 1.0f, 0.0f);
        topCenter.localPos = Vector3(0.0f, 0.5f, 0.0f);
        topCenter.r = r; topCenter.g = g; topCenter.b = b; topCenter.a = a;
        mesh.vertices.push_back(topCenter);

        const uint32_t topRingBase = static_cast<uint32_t>(mesh.vertices.size());
        for (int i = 0; i < segs; ++i) {
            const float theta = math::TWO_PI * static_cast<float>(i) / static_cast<float>(segs);
            const float cs = std::cos(theta);
            const float sn = std::sin(theta);
            Vertex3D v;
            v.position = Vector3(radius * cs, halfH, radius * sn);
            v.normal = Vector3(0.0f, 1.0f, 0.0f);
            v.localPos = Vector3(cs * 0.5f, 0.5f, sn * 0.5f);
            v.r = r; v.g = g; v.b = b; v.a = a;
            mesh.vertices.push_back(v);
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t next = static_cast<uint32_t>((i + 1) % segs);
            mesh.indices.push_back(topCenterIdx);
            mesh.indices.push_back(topRingBase + next);
            mesh.indices.push_back(topRingBase + static_cast<uint32_t>(i));
        }

        // Bottom cap (-Y normal)
        const uint32_t botCenterIdx = static_cast<uint32_t>(mesh.vertices.size());
        Vertex3D botCenter;
        botCenter.position = Vector3(0.0f, -halfH, 0.0f);
        botCenter.normal = Vector3(0.0f, -1.0f, 0.0f);
        botCenter.localPos = Vector3(0.0f, -0.5f, 0.0f);
        botCenter.r = r; botCenter.g = g; botCenter.b = b; botCenter.a = a;
        mesh.vertices.push_back(botCenter);

        const uint32_t botRingBase = static_cast<uint32_t>(mesh.vertices.size());
        for (int i = 0; i < segs; ++i) {
            const float theta = math::TWO_PI * static_cast<float>(i) / static_cast<float>(segs);
            const float cs = std::cos(theta);
            const float sn = std::sin(theta);
            Vertex3D v;
            v.position = Vector3(radius * cs, -halfH, radius * sn);
            v.normal = Vector3(0.0f, -1.0f, 0.0f);
            v.localPos = Vector3(cs * 0.5f, -0.5f, sn * 0.5f);
            v.r = r; v.g = g; v.b = b; v.a = a;
            mesh.vertices.push_back(v);
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t next = static_cast<uint32_t>((i + 1) % segs);
            mesh.indices.push_back(botCenterIdx);
            mesh.indices.push_back(botRingBase + static_cast<uint32_t>(i));
            mesh.indices.push_back(botRingBase + next);
        }
    }

    return mesh;
}

MeshData3D createCone(float radius, float height, int segments, bool capped, const Color& color) {
    const int segs = std::max(3, segments);
    const float halfH = height * 0.5f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    colorToFloats(color, r, g, b, a);

    MeshData3D mesh;
    const float slopeLen = std::sqrt(radius * radius + height * height);
    const float ny = (slopeLen > 1.0e-6f) ? (radius / slopeLen) : 0.0f;
    const float nr = (slopeLen > 1.0e-6f) ? (height / slopeLen) : 1.0f;

    // Each side triangle gets its own apex vertex with the midpoint slant normal
    // so shading along the cone tip stays clean without degenerate normals.
    for (int i = 0; i < segs; ++i) {
        const float t0 = math::TWO_PI * static_cast<float>(i) / static_cast<float>(segs);
        const float t1 = math::TWO_PI * static_cast<float>((i + 1) % segs) / static_cast<float>(segs);
        const float tm = 0.5f * (t0 + t1);

        const float c0 = std::cos(t0), s0 = std::sin(t0);
        const float c1 = std::cos(t1), s1 = std::sin(t1);
        const float cm = std::cos(tm), sm = std::sin(tm);

        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());

        Vertex3D v0;
        v0.position = Vector3(radius * c0, -halfH, radius * s0);
        v0.normal = Vector3(nr * c0, ny, nr * s0).normalized();
        v0.localPos = Vector3(c0 * 0.5f, -0.5f, s0 * 0.5f);
        v0.r = r; v0.g = g; v0.b = b; v0.a = a;

        Vertex3D apex;
        apex.position = Vector3(0.0f, halfH, 0.0f);
        apex.normal = Vector3(nr * cm, ny, nr * sm).normalized();
        apex.localPos = Vector3(0.0f, 0.5f, 0.0f);
        apex.r = r; apex.g = g; apex.b = b; apex.a = a;

        Vertex3D v1;
        v1.position = Vector3(radius * c1, -halfH, radius * s1);
        v1.normal = Vector3(nr * c1, ny, nr * s1).normalized();
        v1.localPos = Vector3(c1 * 0.5f, -0.5f, s1 * 0.5f);
        v1.r = r; v1.g = g; v1.b = b; v1.a = a;

        mesh.vertices.push_back(v0);
        mesh.vertices.push_back(apex);
        mesh.vertices.push_back(v1);

        // CCW outward: (apex - v0) x (v1 - v0) points radially outward
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
    }

    if (capped) {
        const uint32_t botCenterIdx = static_cast<uint32_t>(mesh.vertices.size());
        Vertex3D botCenter;
        botCenter.position = Vector3(0.0f, -halfH, 0.0f);
        botCenter.normal = Vector3(0.0f, -1.0f, 0.0f);
        botCenter.localPos = Vector3(0.0f, -0.5f, 0.0f);
        botCenter.r = r; botCenter.g = g; botCenter.b = b; botCenter.a = a;
        mesh.vertices.push_back(botCenter);

        const uint32_t botRingBase = static_cast<uint32_t>(mesh.vertices.size());
        for (int i = 0; i < segs; ++i) {
            const float theta = math::TWO_PI * static_cast<float>(i) / static_cast<float>(segs);
            const float cs = std::cos(theta);
            const float sn = std::sin(theta);
            Vertex3D v;
            v.position = Vector3(radius * cs, -halfH, radius * sn);
            v.normal = Vector3(0.0f, -1.0f, 0.0f);
            v.localPos = Vector3(cs * 0.5f, -0.5f, sn * 0.5f);
            v.r = r; v.g = g; v.b = b; v.a = a;
            mesh.vertices.push_back(v);
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t next = static_cast<uint32_t>((i + 1) % segs);
            mesh.indices.push_back(botCenterIdx);
            mesh.indices.push_back(botRingBase + static_cast<uint32_t>(i));
            mesh.indices.push_back(botRingBase + next);
        }
    }

    return mesh;
}

} // namespace Primitives3D

} // namespace thengine::g3d
