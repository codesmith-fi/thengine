#pragma once

#include "thengine/graphics3d/Vertex3D.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace thengine {
class Renderer;
}

namespace thengine::g3d {

class MeshRenderer3D;

/**
 * GPU-backed indexed 3D mesh with RAII lifetime management.
 * Public API exposes zero SDL types.
 */
class Mesh3D {
    friend class MeshRenderer3D;

public:
    ~Mesh3D();

    Mesh3D(const Mesh3D&) = delete;
    Mesh3D& operator=(const Mesh3D&) = delete;
    Mesh3D(Mesh3D&&) = delete;
    Mesh3D& operator=(Mesh3D&&) = delete;

    /** Create a Mesh3D and upload vertex/index buffers to the GPU immediately. */
    static std::shared_ptr<Mesh3D> create(Renderer& renderer,
                                          std::vector<Vertex3D> vertices,
                                          std::vector<uint32_t> indices);

    [[nodiscard]] bool isUploaded() const noexcept;
    [[nodiscard]] uint32_t vertexCount() const noexcept;
    [[nodiscard]] uint32_t indexCount() const noexcept;
    /** Local-space bounding sphere radius centered at origin (for CPU frustum culling). */
    [[nodiscard]] float boundingRadius() const noexcept { return m_boundingRadius; }

    [[nodiscard]] const std::vector<Vertex3D>& vertices() const noexcept { return m_vertices; }
    [[nodiscard]] const std::vector<uint32_t>& indices() const noexcept { return m_indices; }

private:
    struct Impl;

    Mesh3D(std::vector<Vertex3D> vertices,
           std::vector<uint32_t> indices,
           float boundingRadius,
           std::unique_ptr<Impl> impl);

    std::vector<Vertex3D> m_vertices;
    std::vector<uint32_t> m_indices;
    float m_boundingRadius = 0.0f;
    std::unique_ptr<Impl> m_impl;
};

} // namespace thengine::g3d
