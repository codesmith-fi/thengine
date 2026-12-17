#pragma once

#include "thengine/graphics3d/Vertex3D.h"
#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"
#include "thengine/primitives/Color.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace thengine {
class Renderer;
}

namespace thengine::g3d {

class Mesh3D;

/** CPU-side vertex/index container used for composing procedural meshes. */
struct MeshData3D {
    std::vector<Vertex3D> vertices;
    std::vector<uint32_t> indices;
};

/**
 * Helper for assembling composite 3D meshes (stations, ships, modules)
 * out of multiple transformed primitives before uploading as one Mesh3D.
 */
class MeshBuilder3D {
public:
    void clear();

    MeshBuilder3D& append(const MeshData3D& part,
                          const Matrix4x4& transform = Matrix4x4::identity(),
                          const Color& tint = Color(255, 255, 255, 255));

    MeshBuilder3D& append(const MeshData3D& part,
                          const Vector3& translation,
                          const Quaternion& rotation = Quaternion::identity(),
                          const Vector3& scale = Vector3(1.0f, 1.0f, 1.0f),
                          const Color& tint = Color(255, 255, 255, 255));

    [[nodiscard]] const MeshData3D& data() const noexcept { return m_data; }
    [[nodiscard]] std::shared_ptr<Mesh3D> build(Renderer& renderer) const;

private:
    MeshData3D m_data;
};

namespace Primitives3D {

/** Unit-centered cube of given edge length with crisp per-face normals. */
[[nodiscard]] MeshData3D createCube(float size = 1.0f,
                                    const Color& color = Color(255, 255, 255, 255));

/**
 * Geodesic icosphere centered at origin.
 * - subdivisions: 0 = icosahedron (20 tris), 3 = 1280 tris, 4 = 5120 tris.
 * - localPos stores unit-sphere direction for seamless 3D FBM planet/star noise.
 */
[[nodiscard]] MeshData3D createIcosphere(int subdivisions = 3,
                                         float radius = 1.0f,
                                         const Color& color = Color(255, 255, 255, 255));

/** Y-aligned cylinder centered at origin with smooth side normals and optional caps. */
[[nodiscard]] MeshData3D createCylinder(float radius = 0.5f,
                                        float height = 1.0f,
                                        int segments = 24,
                                        bool capped = true,
                                        const Color& color = Color(255, 255, 255, 255));

/** Y-aligned cone centered at origin (apex at +height/2, base at -height/2). */
[[nodiscard]] MeshData3D createCone(float radius = 0.5f,
                                    float height = 1.0f,
                                    int segments = 24,
                                    bool capped = true,
                                    const Color& color = Color(255, 255, 255, 255));

} // namespace Primitives3D

} // namespace thengine::g3d
