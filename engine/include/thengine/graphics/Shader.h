#pragma once

#include <memory>
#include <string>

namespace thengine {

class Renderer;
class ContentManager;
class SpriteEffect;

namespace g3d {
class MeshRenderer3D;
} // namespace g3d

class Shader {
    friend class Renderer;
    friend class ContentManager;
    friend class SpriteEffect;
    friend class FullscreenPass;
    friend class g3d::MeshRenderer3D;

public:
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&&) = delete;
    Shader& operator=(Shader&&) = delete;

    /**
     * Load a compiled shader (.spv / .dxil / .msl) from disk.
     * When numSamplers or numUniformBuffers is negative, stage defaults are used
     * (.vert: 0 samplers, 1 UBO; .frag: 1 sampler, 1 UBO).
     */
    static std::shared_ptr<Shader> loadFromFile(Renderer& renderer,
                                                const std::string& path,
                                                int numSamplers = -1,
                                                int numUniformBuffers = -1);

private:
    struct Impl;

    explicit Shader(std::unique_ptr<Impl> impl);

    std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
