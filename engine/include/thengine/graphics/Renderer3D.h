#pragma once
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/primitives/Color.h"
#include "thengine/view/Camera3D.h"
#include "thengine/graphics/TextureRegion.h"
#include <memory>
#include <vector>

namespace thengine {

class Texture;
class Renderer;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

class [[deprecated("Use thengine::g3d::MeshRenderer3D instead")]] Renderer3D {
public:
    struct Light3D {
        Vector3 position;
        float radius;
        float radiusSq;
        float invRadius;
        float colorR;
        float colorG;
        float colorB;
    };

    struct ColorFloats {
        float r, g, b, a;
    };

    explicit Renderer3D(Renderer& renderer);
    ~Renderer3D() = default;

    void begin(const Camera3D& camera);
    void end();

    void clearLights();
    void addLight(const Vector3& position, float radius, const Color& color, float intensity = 1.0f);

    void drawQuad(const Vector3& p1, 
                  const Vector3& p2, 
                  const Vector3& p3, 
                  const Vector3& p4, 
                  std::shared_ptr<Texture> texture, 
                  const Color& tint = Color(255, 255, 255, 255),
                  float offsetX = 0.0f,
                  float offsetY = 0.0f);

    void drawQuad(const Vector3& p1, 
                  const Vector3& p2, 
                  const Vector3& p3, 
                  const Vector3& p4, 
                  float u1, float v1,
                  float u2, float v2,
                  std::shared_ptr<Texture> texture, 
                  const Color& tint = Color(255, 255, 255, 255),
                  float offsetX = 0.0f,
                  float offsetY = 0.0f);

    void drawQuad(const Vector3& p1, 
                  const Vector3& p2, 
                  const Vector3& p3, 
                  const Vector3& p4, 
                  float u1, float v1,
                  float u2, float v2,
                  float u3, float v3,
                  float u4, float v4,
                  std::shared_ptr<Texture> texture, 
                  const Color& tint = Color(255, 255, 255, 255),
                  float offsetX = 0.0f,
                  float offsetY = 0.0f);

    void drawBillboard(const Vector3& position, 
                       const Vector2& size, 
                       std::shared_ptr<Texture> texture, 
                       const Color& tint = Color(255, 255, 255, 255),
                       float offsetX = 0.0f,
                       float offsetY = 0.0f);

    void drawBillboard(const Vector3& position, 
                       const Vector2& size, 
                       const TextureRegion& region,
                       std::shared_ptr<Texture> texture, 
                       const Color& tint = Color(255, 255, 255, 255),
                       float offsetX = 0.0f,
                       float offsetY = 0.0f);

private:
    Vector2 project(const Vector3& point, float offsetX = 0.0f, float offsetY = 0.0f) const;
    ColorFloats calculateVertexColor(const Vector3& P, float tintR, float tintG, float tintB, float tintA) const;

    Renderer& m_renderer;
    Camera3D m_camera;
    Matrix4x4 m_view;
    Matrix4x4 m_viewProj;
    std::vector<Light3D> m_lights3D;
    bool m_isBegun = false;
};

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace thengine
