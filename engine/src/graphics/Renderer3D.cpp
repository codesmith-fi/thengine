#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(disable : 4996)
#endif

#include "thengine/graphics/Renderer3D.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/Vertex.h"
#include <algorithm>
#include <cmath>

namespace thengine {

Renderer3D::Renderer3D(Renderer& renderer)
    : m_renderer(renderer)
    , m_camera()
    , m_isBegun(false) {}

void Renderer3D::begin(const Camera3D& camera) {
    m_camera = camera;
    m_view = camera.getViewMatrix();
    m_viewProj = camera.getProjectionMatrix() * m_view;
    m_isBegun = true;
}

void Renderer3D::end() {
    m_isBegun = false;
}

Vector2 Renderer3D::project(const Vector3& point, float offsetX, float offsetY) const {
    float x = m_viewProj.m[0] * point.x + m_viewProj.m[4] * point.y + m_viewProj.m[8] * point.z + m_viewProj.m[12];
    float y = m_viewProj.m[1] * point.x + m_viewProj.m[5] * point.y + m_viewProj.m[9] * point.z + m_viewProj.m[13];
    float w = m_viewProj.m[3] * point.x + m_viewProj.m[7] * point.y + m_viewProj.m[11] * point.z + m_viewProj.m[15];

    if (w != 0.0f) {
        x /= w;
        y /= w;
    }

    float screenX = (x + 1.0f) * 0.5f * 1280.0f + offsetX;
    float screenY = (1.0f - y) * 0.5f * 720.0f + offsetY;

    return Vector2(screenX, screenY);
}

void Renderer3D::clearLights() {
    m_lights3D.clear();
}

void Renderer3D::addLight(const Vector3& position, float radius, const Color& color, float intensity) {
    Light3D light;
    light.position = position;
    light.radius = radius;
    light.radiusSq = radius * radius;
    // Guard against division-by-zero or extreme invRadius values
    light.invRadius = (radius > 0.001f) ? (1.0f / radius) : 0.0f;
    float colorScale = intensity / 255.0f;
    light.colorR = color.r * colorScale;
    light.colorG = color.g * colorScale;
    light.colorB = color.b * colorScale;
    m_lights3D.push_back(light);
}

Renderer3D::ColorFloats Renderer3D::calculateVertexColor(const Vector3& P, float tintR, float tintG, float tintB, float tintA) const {
    float r_light = 0.0f;
    float g_light = 0.0f;
    float b_light = 0.0f;

    for (const auto& light : m_lights3D) {
        float dx = std::abs(P.x - light.position.x);
        if (dx >= light.radius) continue;
        float dz = std::abs(P.z - light.position.z);
        if (dz >= light.radius) continue;
        float dy = std::abs(P.y - light.position.y);
        if (dy >= light.radius) continue;

        float distSq = dx * dx + dy * dy + dz * dz;
        if (distSq < light.radiusSq) {
            // Epsilon guard on distance to prevent division by zero / NaN when light is exactly on vertex
            float dist = std::max(std::sqrt(distSq), 0.001f);
            float att = std::clamp(1.0f - (dist * light.invRadius), 0.0f, 1.0f);
            att = att * att;
            r_light += light.colorR * att;
            g_light += light.colorG * att;
            b_light += light.colorB * att;
        }
    }

    r_light = std::clamp(r_light, 0.0f, 1.0f);
    g_light = std::clamp(g_light, 0.0f, 1.0f);
    b_light = std::clamp(b_light, 0.0f, 1.0f);

    float finalR = std::clamp(tintR * r_light, 0.0f, 1.0f);
    float finalG = std::clamp(tintG * g_light, 0.0f, 1.0f);
    float finalB = std::clamp(tintB * b_light, 0.0f, 1.0f);
    float finalA = std::clamp(tintA, 0.0f, 1.0f);

    return { finalR, finalG, finalB, finalA };
}

void Renderer3D::drawQuad(const Vector3& p1, 
                          const Vector3& p2, 
                          const Vector3& p3, 
                          const Vector3& p4, 
                          std::shared_ptr<Texture> texture, 
                          const Color& tint,
                          float offsetX,
                          float offsetY) {
    drawQuad(p1, p2, p3, p4, 0.0f, 0.0f, 1.0f, 1.0f, texture, tint, offsetX, offsetY);
}

void Renderer3D::drawQuad(const Vector3& p1, 
                          const Vector3& p2, 
                          const Vector3& p3, 
                          const Vector3& p4, 
                          float u1, float v1,
                          float u2, float v2,
                          std::shared_ptr<Texture> texture, 
                          const Color& tint,
                          float offsetX,
                          float offsetY) {
    if (!m_isBegun) return;

    Vector2 s1 = project(p1, offsetX, offsetY);
    Vector2 s2 = project(p2, offsetX, offsetY);
    Vector2 s3 = project(p3, offsetX, offsetY);
    Vector2 s4 = project(p4, offsetX, offsetY);

    float tintR = tint.r / 255.0f;
    float tintG = tint.g / 255.0f;
    float tintB = tint.b / 255.0f;
    float tintA = tint.a / 255.0f;

    ColorFloats c1 = calculateVertexColor(p1, tintR, tintG, tintB, tintA);
    ColorFloats c2 = calculateVertexColor(p2, tintR, tintG, tintB, tintA);
    ColorFloats c3 = calculateVertexColor(p3, tintR, tintG, tintB, tintA);
    ColorFloats c4 = calculateVertexColor(p4, tintR, tintG, tintB, tintA);

    Vertex verts[6];
    verts[0] = { s1.x, s1.y, u1, v1, c1.r, c1.g, c1.b, c1.a };
    verts[1] = { s2.x, s2.y, u2, v1, c2.r, c2.g, c2.b, c2.a };
    verts[2] = { s3.x, s3.y, u2, v2, c3.r, c3.g, c3.b, c3.a };

    verts[3] = { s1.x, s1.y, u1, v1, c1.r, c1.g, c1.b, c1.a };
    verts[4] = { s3.x, s3.y, u2, v2, c3.r, c3.g, c3.b, c3.a };
    verts[5] = { s4.x, s4.y, u1, v2, c4.r, c4.g, c4.b, c4.a };

    m_renderer.drawBatched(texture, verts, 6);
}

void Renderer3D::drawQuad(const Vector3& p1, 
                          const Vector3& p2, 
                          const Vector3& p3, 
                          const Vector3& p4, 
                          float u1, float v1,
                          float u2, float v2,
                          float u3, float v3,
                          float u4, float v4,
                          std::shared_ptr<Texture> texture, 
                          const Color& tint,
                          float offsetX,
                          float offsetY) {
    if (!m_isBegun) return;

    Vector2 s1 = project(p1, offsetX, offsetY);
    Vector2 s2 = project(p2, offsetX, offsetY);
    Vector2 s3 = project(p3, offsetX, offsetY);
    Vector2 s4 = project(p4, offsetX, offsetY);

    float tintR = tint.r / 255.0f;
    float tintG = tint.g / 255.0f;
    float tintB = tint.b / 255.0f;
    float tintA = tint.a / 255.0f;

    ColorFloats c1 = calculateVertexColor(p1, tintR, tintG, tintB, tintA);
    ColorFloats c2 = calculateVertexColor(p2, tintR, tintG, tintB, tintA);
    ColorFloats c3 = calculateVertexColor(p3, tintR, tintG, tintB, tintA);
    ColorFloats c4 = calculateVertexColor(p4, tintR, tintG, tintB, tintA);

    Vertex verts[6];
    verts[0] = { s1.x, s1.y, u1, v1, c1.r, c1.g, c1.b, c1.a };
    verts[1] = { s2.x, s2.y, u2, v2, c2.r, c2.g, c2.b, c2.a };
    verts[2] = { s3.x, s3.y, u3, v3, c3.r, c3.g, c3.b, c3.a };

    verts[3] = { s1.x, s1.y, u1, v1, c1.r, c1.g, c1.b, c1.a };
    verts[4] = { s3.x, s3.y, u3, v3, c3.r, c3.g, c3.b, c3.a };
    verts[5] = { s4.x, s4.y, u4, v4, c4.r, c4.g, c4.b, c4.a };

    m_renderer.drawBatched(texture, verts, 6);
}

void Renderer3D::drawBillboard(const Vector3& position, 
                               const Vector2& size, 
                               std::shared_ptr<Texture> texture, 
                               const Color& tint,
                               float offsetX,
                               float offsetY) {
    drawBillboard(position, size, TextureRegion(), texture, tint, offsetX, offsetY);
}

void Renderer3D::drawBillboard(const Vector3& position, 
                               const Vector2& size, 
                               const TextureRegion& region,
                               std::shared_ptr<Texture> texture, 
                               const Color& tint,
                               float offsetX,
                               float offsetY) {
    if (!m_isBegun) return;

    Vector3 right(m_view.m[0], m_view.m[4], m_view.m[8]);
    Vector3 up(m_view.m[1], m_view.m[5], m_view.m[9]);

    float halfW = size.x * 0.5f;
    float halfH = size.y * 0.5f;

    Vector3 p1 = position - (right * halfW) + (up * halfH);
    Vector3 p2 = position + (right * halfW) + (up * halfH);
    Vector3 p3 = position + (right * halfW) - (up * halfH);
    Vector3 p4 = position - (right * halfW) - (up * halfH);

    float u1 = 0.0f;
    float v1 = 0.0f;
    float u2 = 1.0f;
    float v2 = 1.0f;
    if (texture && region.width > 0 && region.height > 0) {
        float tw = static_cast<float>(texture->getWidth());
        float th = static_cast<float>(texture->getHeight());
        if (tw > 0.0f && th > 0.0f) {
            u1 = static_cast<float>(region.x) / tw;
            u2 = static_cast<float>(region.x + region.width) / tw;
            v1 = static_cast<float>(region.y) / th;
            v2 = static_cast<float>(region.y + region.height) / th;
        }
    }

    drawQuad(p1, p2, p3, p4, u1, v1, u2, v2, texture, tint, offsetX, offsetY);
}

} // namespace thengine
