#include "thengine/graphics3d/MeshRenderer3D.h"
#include "graphics/GpuPimpl.h"
#include "graphics3d/Mesh3DImpl.h"
#include "thengine/DebugLogger.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/Vertex3D.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace thengine::g3d {

namespace {

// std140 layout matching assets/shaders/3d/mesh3d.vert (set = 1, binding = 0)
struct SceneVertexUBO {
    float viewProj[16];
};

// std140 layout matching assets/shaders/3d/mesh3d.vert (set = 1, binding = 1)
struct ObjectVertexUBO {
    float model[16];
    float normalMatrix[16];
};

// std140 GpuLight (64 B) — Global/Point/Cone packed for fragment shaders.
struct GpuLightUBO {
    float posDirIntensity[4]; // Global: dir.xyz+intensity; Point/Cone: pos.xyz+intensity
    float colorRange[4];      // rgb + range (0 for Global)
    float dirAtten[4];        // Cone: dir.xyz + attenuation; Point: atten in w
    float coneType[4];        // x=innerCos, y=outerCos, z=type, w=enabled
};

// std140 layout matching mesh3d.frag / ship_hull.frag / planet.frag (set = 3, binding = 0).
// First 4 vec4s and first 8 GpuLightUBOs stay 100% binary-compatible with legacy shaders,
// while appended multi-spectral blocks expose dual-star + cosmic sky-bounce natively.
struct SceneFragmentUBO {
    float lightPosIntensity[4];     // xyz = camera-relative primary star pos, w = intensity
    float lightColorTime[4];        // rgb = primary star linear color, w = scene time
    float ambientColorIntensity[4]; // rgb = ambient linear color, w = ambient intensity
    float cameraPosPad[4];          // xyz = (0,0,0) in camera-relative space, w = primary sourceRadius
    float lightMeta[4];             // x = dynamic light count, y = hasSecondary, z = tempNorm, w = secondarySourceRadius
    GpuLightUBO lights[kMaxLights3D];
    float secondaryPosIntensity[4]; // xyz = camera-relative secondary star pos, w = secondaryIntensity
    float secondaryColorPad[4];     // rgb = secondary star linear color, w = primary sourceRadius
    float skyBounceDirIntensity[4]; // xyz = normalized skyBounceDirection, w = skyBounceIntensity
    float skyBounceColorPad[4];     // rgb = skyBounceColor, w = 0.0f
};
static_assert(sizeof(SceneFragmentUBO) == 656u, "SceneFragmentUBO must match std140 layout");

// std140 layout matching assets/shaders/3d/mesh3d.frag (set = 3, binding = 1)
struct MaterialFragmentUBO {
    float baseColor[4];      // rgba = material base tint
    float materialParams[4]; // x = emissive, y = specular, z = shininess, w = time
};

SDL_GPUCullMode toSdlCullMode(CullMode3D mode) {
    switch (mode) {
    case CullMode3D::Back:  return SDL_GPU_CULLMODE_BACK;
    case CullMode3D::Front: return SDL_GPU_CULLMODE_FRONT;
    case CullMode3D::None:  return SDL_GPU_CULLMODE_NONE;
    }
    return SDL_GPU_CULLMODE_BACK;
}

SDL_GPUPrimitiveType toSdlTopology(PrimitiveTopology3D topo) {
    switch (topo) {
    case PrimitiveTopology3D::TriangleList: return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    case PrimitiveTopology3D::LineList:     return SDL_GPU_PRIMITIVETYPE_LINELIST;
    }
    return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
}

SDL_GPUCompareOp toSdlCompareOp(DepthCompareOp3D op) {
    switch (op) {
    case DepthCompareOp3D::Greater:        return SDL_GPU_COMPAREOP_GREATER;
    case DepthCompareOp3D::GreaterOrEqual: return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    case DepthCompareOp3D::Less:           return SDL_GPU_COMPAREOP_LESS;
    case DepthCompareOp3D::LessOrEqual:    return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    case DepthCompareOp3D::Always:         return SDL_GPU_COMPAREOP_ALWAYS;
    }
    return SDL_GPU_COMPAREOP_GREATER;
}

float maxAxisScale(const Matrix4x4& m) {
    const float sx = std::sqrt(m.m[0] * m.m[0] + m.m[1] * m.m[1] + m.m[2] * m.m[2]);
    const float sy = std::sqrt(m.m[4] * m.m[4] + m.m[5] * m.m[5] + m.m[6] * m.m[6]);
    const float sz = std::sqrt(m.m[8] * m.m[8] + m.m[9] * m.m[9] + m.m[10] * m.m[10]);
    return std::max({sx, sy, sz});
}

} // namespace

struct Pipeline3D::Impl {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    uint8_t renderStage = 0; // 0 = Opaque, 1 = Alpha, 2 = Additive
};

Pipeline3D::Pipeline3D(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}

Pipeline3D::~Pipeline3D() {
    if (m_impl && m_impl->device && m_impl->pipeline) {
        SDL_ReleaseGPUGraphicsPipeline(m_impl->device, m_impl->pipeline);
        m_impl->pipeline = nullptr;
    }
}

bool Pipeline3D::isValid() const noexcept {
    return m_impl && m_impl->pipeline != nullptr;
}

struct MeshRenderer3D::Impl {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUBuffer* instanceBuffer = nullptr;
    SDL_GPUTransferBuffer* instanceTransfer = nullptr;
    Uint32 instanceBufferBytes = 0;
    Uint32 instanceTransferBytes = 0;

    void release() noexcept {
        if (!device) {
            return;
        }
        if (instanceBuffer) {
            SDL_ReleaseGPUBuffer(device, instanceBuffer);
            instanceBuffer = nullptr;
        }
        if (instanceTransfer) {
            SDL_ReleaseGPUTransferBuffer(device, instanceTransfer);
            instanceTransfer = nullptr;
        }
        device = nullptr;
        instanceBufferBytes = 0;
        instanceTransferBytes = 0;
    }
};

MeshRenderer3D::MeshRenderer3D(Renderer& renderer, size_t initialQueueCapacity)
    : m_renderer(renderer)
    , m_impl(std::make_unique<Impl>()) {
    m_drawQueue.reserve(initialQueueCapacity);
    // Pre-reserved CPU uniform arena for per-draw custom UBOs (Zero-Alloc; no growth in hot path).
    // 1024 B/draw covers TerrainPatchVertUBO (256) + quality/surface UBOs with headroom for
    // CubeSphere leaf storms (up to kMaxLeaves patches per body).
    m_uniformStaging.resize(std::max<size_t>(initialQueueCapacity, 256u) * 1024u);
    // Staging holds several full draw chunks per frame (Zero-Alloc; no growth in hot path).
    // Vegetation uses ≤4 chunks; asteroids/particles share the remainder.
    m_instanceStaging.resize(kMaxMeshInstances3D * 16u);

    if (m_renderer.m_impl && m_renderer.m_impl->device) {
        m_impl->device = m_renderer.m_impl->device;
        const Uint32 bytesPerFrame =
            static_cast<Uint32>(m_instanceStaging.size() * sizeof(MeshInstanceGPU));
        m_impl->instanceBufferBytes = bytesPerFrame;
        m_impl->instanceTransferBytes =
            bytesPerFrame * static_cast<Uint32>(kInstanceRingFrames);

        SDL_GPUBufferCreateInfo vbInfo = {};
        vbInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        vbInfo.size = m_impl->instanceBufferBytes;
        m_impl->instanceBuffer = SDL_CreateGPUBuffer(m_impl->device, &vbInfo);

        SDL_GPUTransferBufferCreateInfo tbInfo = {};
        tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbInfo.size = m_impl->instanceTransferBytes;
        m_impl->instanceTransfer = SDL_CreateGPUTransferBuffer(m_impl->device, &tbInfo);

        if (!m_impl->instanceBuffer || !m_impl->instanceTransfer) {
            LOG_WARN() << "MeshRenderer3D: instance GPU buffers unavailable; "
                          "drawMeshInstanced will no-op.";
            if (m_impl->instanceBuffer) {
                SDL_ReleaseGPUBuffer(m_impl->device, m_impl->instanceBuffer);
                m_impl->instanceBuffer = nullptr;
            }
            if (m_impl->instanceTransfer) {
                SDL_ReleaseGPUTransferBuffer(m_impl->device, m_impl->instanceTransfer);
                m_impl->instanceTransfer = nullptr;
            }
        }
    }

    // 0 samplers, 2 UBOs each (slot 0 = Scene, slot 1 = Object/Material)
    auto vert = Shader::loadFromFile(m_renderer, "assets/shaders/3d/mesh3d.vert", 0, 2);
    auto frag = Shader::loadFromFile(m_renderer, "assets/shaders/3d/mesh3d.frag", 0, 2);
    if (vert && frag) {
        PipelineOptions3D opts;
        opts.cullMode = CullMode3D::Back;
        opts.depthTest = true;
        opts.depthWrite = true;
        opts.depthCompareOp = DepthCompareOp3D::Greater;
        opts.blendMode = BlendMode::None;
        m_defaultPipeline = createPipeline(vert, frag, opts);
    } else {
        LOG_WARN() << "MeshRenderer3D: default shaders assets/shaders/3d/mesh3d.{vert,frag} "
                      "not loaded; custom pipelines can still be created.";
    }
}

MeshRenderer3D::~MeshRenderer3D() {
    if (m_isBegun) {
        end();
    }
    if (m_impl) {
        m_impl->release();
    }
}

bool MeshRenderer3D::isReady() const noexcept {
    return m_renderer.m_impl && m_renderer.m_impl->device &&
           m_defaultPipeline && m_defaultPipeline->isValid();
}

std::shared_ptr<Pipeline3D> MeshRenderer3D::createPipeline(
    const std::shared_ptr<Shader>& vertexShader,
    const std::shared_ptr<Shader>& fragmentShader,
    const PipelineOptions3D& options) {
    if (!m_renderer.m_impl || !m_renderer.m_impl->device ||
        !vertexShader || !vertexShader->m_impl || !vertexShader->m_impl->shader ||
        !fragmentShader || !fragmentShader->m_impl || !fragmentShader->m_impl->shader) {
        LOG_ERROR() << "MeshRenderer3D::createPipeline: invalid device or shaders.";
        return nullptr;
    }

    SDL_GPUDevice* device = m_renderer.m_impl->device;
    SDL_GPUTextureFormat depthFmt = m_renderer.m_impl->selectDepthFormat();
    if (depthFmt == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return nullptr;
    }

    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = vertexShader->m_impl->shader;
    info.fragment_shader = fragmentShader->m_impl->shader;

    SDL_GPUVertexBufferDescription vbDescs[2] = {};
    SDL_GPUVertexAttribute attrs[9] = {};
    if (options.hasVertexInput) {
        vbDescs[0].slot = 0;
        vbDescs[0].pitch = sizeof(Vertex3D);
        vbDescs[0].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        vbDescs[0].instance_step_rate = 0;

        attrs[0].location = 0;
        attrs[0].buffer_slot = 0;
        attrs[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        attrs[0].offset = offsetof(Vertex3D, position);

        attrs[1].location = 1;
        attrs[1].buffer_slot = 0;
        attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        attrs[1].offset = offsetof(Vertex3D, normal);

        attrs[2].location = 2;
        attrs[2].buffer_slot = 0;
        attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        attrs[2].offset = offsetof(Vertex3D, localPos);

        attrs[3].location = 3;
        attrs[3].buffer_slot = 0;
        attrs[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
        attrs[3].offset = offsetof(Vertex3D, r);

        uint32_t attrCount = 4;
        uint32_t vbCount = 1;
        if (options.instanced) {
            vbDescs[1].slot = 1;
            vbDescs[1].pitch = sizeof(MeshInstanceGPU);
            vbDescs[1].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
            // SDL3: instance_step_rate is reserved; must stay 0 (rate comes from input_rate).
            vbDescs[1].instance_step_rate = 0;

            for (int i = 0; i < 4; ++i) {
                attrs[4 + i].location = static_cast<Uint32>(4 + i);
                attrs[4 + i].buffer_slot = 1;
                attrs[4 + i].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
                attrs[4 + i].offset = static_cast<Uint32>(sizeof(float) * 4u * static_cast<unsigned>(i));
            }
            attrs[8].location = 8;
            attrs[8].buffer_slot = 1;
            attrs[8].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
            attrs[8].offset = offsetof(MeshInstanceGPU, color);
            attrCount = 9;
            vbCount = 2;
        }

        info.vertex_input_state.vertex_buffer_descriptions = vbDescs;
        info.vertex_input_state.num_vertex_buffers = vbCount;
        info.vertex_input_state.vertex_attributes = attrs;
        info.vertex_input_state.num_vertex_attributes = attrCount;
    } else {
        info.vertex_input_state.num_vertex_buffers = 0;
        info.vertex_input_state.num_vertex_attributes = 0;
    }

    info.primitive_type = toSdlTopology(options.topology);

    info.rasterizer_state.cull_mode = toSdlCullMode(options.cullMode);
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;

    info.depth_stencil_state.enable_depth_test = options.depthTest;
    info.depth_stencil_state.enable_depth_write = options.depthWrite;
    info.depth_stencil_state.compare_op = toSdlCompareOp(options.depthCompareOp);

    SDL_GPUColorTargetDescription colorDesc = {};
    colorDesc.format = SDL_GetGPUSwapchainTextureFormat(device, m_renderer.m_impl->window);
    if (options.blendMode == BlendMode::None) {
        colorDesc.blend_state.enable_blend = false;
    } else {
        colorDesc.blend_state.enable_blend = true;
        if (options.blendMode == BlendMode::Additive) {
            colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        } else if (options.blendMode == BlendMode::AdditivePremultiplied) {
            colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        } else if (options.blendMode == BlendMode::SoftAdditive) {
            colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
            colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        } else if (options.blendMode == BlendMode::Multiplicative) {
            colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
            colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_DST_ALPHA;
            colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        } else {
            colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
    }

    info.target_info.color_target_descriptions = &colorDesc;
    info.target_info.num_color_targets = 1;
    info.target_info.has_depth_stencil_target = true;
    info.target_info.depth_stencil_format = depthFmt;

    SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    if (!pipeline) {
        LOG_ERROR() << "MeshRenderer3D::createPipeline failed: " << SDL_GetError();
        return nullptr;
    }

    auto impl = std::make_unique<Pipeline3D::Impl>();
    impl->device = device;
    impl->pipeline = pipeline;
    // Stage ordering:
    // 0 = Opaque 3D, 1 = Skybox (opaque no-depth-write), 2 = Alpha 3D,
    // 3 = Additive/Glow 3D, 4 = Blended Fullscreen Overlays (LensFlare / QuantumTunnel)
    if (options.blendMode == BlendMode::None) {
        impl->renderStage = (options.depthWrite && options.hasVertexInput) ? 0 : 1;
    } else if (!options.hasVertexInput) {
        impl->renderStage = 4;
    } else if (options.blendMode == BlendMode::Additive ||
               options.blendMode == BlendMode::AdditivePremultiplied ||
               options.blendMode == BlendMode::SoftAdditive) {
        impl->renderStage = 3;
    } else {
        impl->renderStage = 2;
    }
    return std::shared_ptr<Pipeline3D>(new Pipeline3D(std::move(impl)));
}

const void* MeshRenderer3D::stageUniformData(const void* src, size_t size) noexcept {
    if (!src || size == 0) {
        return nullptr;
    }
    const size_t alignedOffset = (m_uniformStagingUsed + 15u) & ~static_cast<size_t>(15u);
    if (alignedOffset + size > m_uniformStaging.size()) {
        static bool loggedUniformArenaFull = false;
        if (!loggedUniformArenaFull) {
            LOG_WARN() << "MeshRenderer3D: uniform staging arena full (" << m_uniformStaging.size()
                       << " B); skipping draw uniform (no caller-pointer fallback — avoids UAF).";
            loggedUniformArenaFull = true;
        }
        return nullptr;
    }
    uint8_t* dst = m_uniformStaging.data() + alignedOffset;
    std::memcpy(dst, src, size);
    m_uniformStagingUsed = alignedOffset + size;
    return dst;
}

bool MeshRenderer3D::begin(const Camera3D& camera, bool clearColor, bool clearDepth) {
    if (m_isBegun) {
        LOG_WARN() << "MeshRenderer3D::begin called while already begun.";
        return false;
    }
    if (!m_renderer.m_impl || !m_renderer.m_impl->cmdBuf) {
        return false;
    }

    m_drawQueue.clear();
    m_lights.clear();
    m_uniformStagingUsed = 0;
    m_submitSequence = 0;
    m_instanceStagingUsed = 0;
    m_lastDrawCount = 0;
    m_lastCulledCount = 0;
    m_lastPipelineSwitches = 0;
    m_lastTextureBinds = 0;
    m_lastUniformPushes = 0;

    m_camera = camera;
    m_clearColor = clearColor;
    m_clearDepth = clearDepth;
    m_viewProjRel = camera.getCameraRelativeViewProjectionReversedZ();
    m_frustum = Frustum3D::fromViewProjectionReversedZ(m_viewProjRel);
    m_isBegun = true;
    return true;
}

void MeshRenderer3D::drawMeshInstanced(const Mesh3D& mesh,
                                       const MeshInstance3D* instances,
                                       uint32_t count,
                                       const Material3D& material,
                                       const std::shared_ptr<Pipeline3D>& customPipeline,
                                       bool cameraRelative,
                                       const void* extraVertUniform,
                                       size_t extraVertUniformSize,
                                       uint32_t extraVertSlot) {
    if (!m_isBegun || !mesh.isUploaded() || !instances || count == 0) {
        return;
    }
    if (!m_impl || !m_impl->instanceBuffer || !m_impl->instanceTransfer) {
        return;
    }

    const Pipeline3D* activePipe = customPipeline ? customPipeline.get() : m_defaultPipeline.get();
    if (!activePipe || !activePipe->isValid()) {
        return;
    }

    const void* stagedVert = stageUniformData(extraVertUniform, extraVertUniformSize);
    if (extraVertUniform && extraVertUniformSize > 0u && !stagedVert) {
        return;
    }

    // Cap to one GPU chunk; View should flush when batch is full.
    const uint32_t clipped = std::min(count, static_cast<uint32_t>(kMaxMeshInstances3D));
    if (m_instanceStagingUsed + clipped > m_instanceStaging.size()) {
        LOG_WARN() << "MeshRenderer3D::drawMeshInstanced: staging exhausted this frame.";
        return;
    }

    const Vector3 subPos = cameraRelative ? Vector3(0.0f, 0.0f, 0.0f) : m_camera.position;
    const uint32_t stagingOffset = m_instanceStagingUsed;
    float minDistSq = 1.0e30f;
    for (uint32_t i = 0; i < clipped; ++i) {
        m_instanceStaging[m_instanceStagingUsed++] = toGpuInstance(instances[i], subPos);
        const float dx = instances[i].model.m[12] - subPos.x;
        const float dy = instances[i].model.m[13] - subPos.y;
        const float dz = instances[i].model.m[14] - subPos.z;
        minDistSq = std::min(minDistSq, dx * dx + dy * dy + dz * dz);
    }

    DrawCommand cmd;
    cmd.pipeline = activePipe;
    cmd.mesh = &mesh;
    cmd.material = material;
    cmd.extraVertUniform = stagedVert;
    cmd.extraVertUniformSize = stagedVert ? extraVertUniformSize : 0u;
    cmd.extraVertSlot = extraVertSlot;
    cmd.distanceSq = minDistSq;
    cmd.renderStage = activePipe->m_impl->renderStage;
    cmd.submitOrder = m_submitSequence++;
    cmd.instanceCount = clipped;
    cmd.instanceStagingOffset = stagingOffset;
    m_drawQueue.push_back(cmd);
}

void MeshRenderer3D::drawMesh(const Mesh3D& mesh,
                              const Matrix4x4& modelMatrix,
                              const Material3D& material,
                              const std::shared_ptr<Pipeline3D>& customPipeline,
                              const void* extraFragUniform,
                              size_t extraFragUniformSize,
                              uint32_t extraFragSlot,
                              const void* extraVertUniform,
                              size_t extraVertUniformSize,
                              uint32_t extraVertSlot,
                              bool skipFrustumCull,
                              const Texture* texture) {
    if (!m_isBegun || !mesh.isUploaded()) {
        return;
    }

    const Pipeline3D* activePipe = customPipeline ? customPipeline.get() : m_defaultPipeline.get();
    if (!activePipe || !activePipe->isValid()) {
        return;
    }

    // Camera-relative model matrix: subtract camera.position from world translation
    Matrix4x4 relModel = modelMatrix;
    relModel.m[12] -= m_camera.position.x;
    relModel.m[13] -= m_camera.position.y;
    relModel.m[14] -= m_camera.position.z;

    drawMeshCameraRelative(mesh, relModel, material, customPipeline,
                           extraFragUniform, extraFragUniformSize, extraFragSlot,
                           extraVertUniform, extraVertUniformSize, extraVertSlot,
                           skipFrustumCull, texture, -1.0f);
}

void MeshRenderer3D::drawMeshCameraRelative(const Mesh3D& mesh,
                                            const Matrix4x4& relativeModelMatrix,
                                            const Material3D& material,
                                            const std::shared_ptr<Pipeline3D>& customPipeline,
                                            const void* extraFragUniform,
                                            size_t extraFragUniformSize,
                                            uint32_t extraFragSlot,
                                            const void* extraVertUniform,
                                            size_t extraVertUniformSize,
                                            uint32_t extraVertSlot,
                                            bool skipFrustumCull,
                                            const Texture* texture,
                                            float cullRadiusOverride) {
    if (!m_isBegun || !mesh.isUploaded()) {
        return;
    }

    const Pipeline3D* activePipe = customPipeline ? customPipeline.get() : m_defaultPipeline.get();
    if (!activePipe || !activePipe->isValid()) {
        return;
    }

    const Vector3 relCenter(relativeModelMatrix.m[12],
                            relativeModelMatrix.m[13],
                            relativeModelMatrix.m[14]);

    if (m_frustumCullingEnabled && !skipFrustumCull) {
        const float worldRadius = (cullRadiusOverride >= 0.0f)
                                      ? cullRadiusOverride
                                      : (mesh.boundingRadius() * maxAxisScale(relativeModelMatrix));
        if (!m_frustum.intersectsSphere(relCenter, worldRadius)) {
            ++m_lastCulledCount;
            return;
        }
    }

    const void* stagedFrag = stageUniformData(extraFragUniform, extraFragUniformSize);
    if (extraFragUniform && extraFragUniformSize > 0u && !stagedFrag) {
        return;
    }
    const void* stagedVert = stageUniformData(extraVertUniform, extraVertUniformSize);
    if (extraVertUniform && extraVertUniformSize > 0u && !stagedVert) {
        return;
    }

    DrawCommand cmd;
    cmd.pipeline = activePipe;
    cmd.mesh = &mesh;
    cmd.relativeModel = relativeModelMatrix;
    cmd.normalMatrix = Matrix4x4::computeNormalMatrix(relativeModelMatrix);
    cmd.material = material;
    cmd.distanceSq = relCenter.lengthSquared();
    cmd.renderStage = activePipe->m_impl->renderStage;
    cmd.submitOrder = m_submitSequence++;
    cmd.extraFragUniform = stagedFrag;
    cmd.extraFragUniformSize = extraFragUniformSize;
    cmd.extraFragSlot = extraFragSlot;
    cmd.extraVertUniform = stagedVert;
    cmd.extraVertUniformSize = extraVertUniformSize;
    cmd.extraVertSlot = extraVertSlot;
    cmd.texture = texture;

    m_drawQueue.push_back(cmd);
}

void MeshRenderer3D::drawFullscreen(const std::shared_ptr<Pipeline3D>& pipeline,
                                    const void* vertUniform,
                                    size_t vertUniformSize,
                                    uint32_t vertSlot,
                                    const void* fragUniform,
                                    size_t fragUniformSize,
                                    uint32_t fragSlot) {
    if (!m_isBegun || !pipeline || !pipeline->isValid()) {
        return;
    }

    const void* stagedVert = stageUniformData(vertUniform, vertUniformSize);
    if (vertUniform && vertUniformSize > 0u && !stagedVert) {
        return;
    }
    const void* stagedFrag = stageUniformData(fragUniform, fragUniformSize);
    if (fragUniform && fragUniformSize > 0u && !stagedFrag) {
        return;
    }

    DrawCommand cmd;
    cmd.pipeline = pipeline.get();
    cmd.mesh = nullptr; // Signals vertexless fullscreen triangle (3 vertices)
    cmd.renderStage = pipeline->m_impl->renderStage;
    cmd.submitOrder = m_submitSequence++;
    cmd.extraVertUniform = stagedVert;
    cmd.extraVertUniformSize = vertUniformSize;
    cmd.extraVertSlot = vertSlot;
    cmd.extraFragUniform = stagedFrag;
    cmd.extraFragUniformSize = fragUniformSize;
    cmd.extraFragSlot = fragSlot;

    m_drawQueue.push_back(cmd);
}

void MeshRenderer3D::end() {
    if (!m_isBegun) {
        return;
    }
    m_isBegun = false;

    if (!m_renderer.m_impl || !m_renderer.m_impl->cmdBuf) {
        return;
    }

    // Flush any pending 2D batches before starting the 3D render pass.
    m_renderer.flush();
    if (m_renderer.m_impl->renderPass) {
        SDL_EndGPURenderPass(m_renderer.m_impl->renderPass);
        m_renderer.m_impl->renderPass = nullptr;
    }

    SDL_GPUTexture* colorTex = m_renderer.m_impl->currentRenderTarget
                                   ? m_renderer.m_impl->currentRenderTarget
                                   : m_renderer.m_impl->swapchainTexture;
    if (!colorTex) {
        return;
    }

    int targetW = m_renderer.m_impl->currentTargetWidth;
    int targetH = m_renderer.m_impl->currentTargetHeight;
    if (targetW <= 0 || targetH <= 0) {
        if (m_renderer.m_impl->swapchainWidth > 0 && m_renderer.m_impl->swapchainHeight > 0) {
            targetW = static_cast<int>(m_renderer.m_impl->swapchainWidth);
            targetH = static_cast<int>(m_renderer.m_impl->swapchainHeight);
        } else {
            SDL_GetWindowSizeInPixels(m_renderer.m_impl->window, &targetW, &targetH);
        }
    }
    if (targetW <= 0 || targetH <= 0) {
        return;
    }

    SDL_GPUTexture* depthTex = m_renderer.m_impl->ensureDepthTexture(
        static_cast<Uint32>(targetW), static_cast<Uint32>(targetH));
    if (!depthTex) {
        return;
    }

    // Deterministic 5-stage draw queue sort:
    // - Stage 0 (Opaque): pipeline -> texture -> mesh -> front-to-back (Early-Z + minimal binds)
    // - Stage 1 (Skybox) & Stage 4 (Fullscreen Overlays): submission order
    // - Stage 2 (Alpha 3D): strict back-to-front painter's order -> pipeline -> texture -> mesh
    // - Stage 3 (Additive/Glow 3D): pipeline -> texture -> mesh -> back-to-front
    std::sort(m_drawQueue.begin(), m_drawQueue.end(),
              [](const DrawCommand& a, const DrawCommand& b) {
                  if (a.renderStage != b.renderStage) return a.renderStage < b.renderStage;
                  if (a.renderStage == 1 || a.renderStage == 4) {
                      return a.submitOrder < b.submitOrder;
                  }
                  if (a.renderStage == 2) {
                      if (a.distanceSq != b.distanceSq) return a.distanceSq > b.distanceSq;
                      return a.submitOrder < b.submitOrder;
                  }
                  if (a.pipeline != b.pipeline) return a.pipeline < b.pipeline;
                  if (a.texture != b.texture) return a.texture < b.texture;
                  if (a.mesh != b.mesh) return a.mesh < b.mesh;
                  return (a.renderStage > 0) ? (a.distanceSq > b.distanceSq)
                                             : (a.distanceSq < b.distanceSq);
              });

    // Upload packed instance staging once before the 3D render pass (ring-buffered).
    if (m_instanceStagingUsed > 0 && m_impl->instanceBuffer && m_impl->instanceTransfer) {
        const Uint32 uploadBytes =
            m_instanceStagingUsed * static_cast<Uint32>(sizeof(MeshInstanceGPU));
        const Uint32 frameBytes = m_impl->instanceBufferBytes;
        const Uint32 ringOffset =
            static_cast<Uint32>(m_instanceRingFrame % kInstanceRingFrames) * frameBytes;
        m_instanceRingFrame = (m_instanceRingFrame + 1u) % kInstanceRingFrames;

        void* mapped = SDL_MapGPUTransferBuffer(m_impl->device, m_impl->instanceTransfer, false);
        if (mapped) {
            std::memcpy(static_cast<uint8_t*>(mapped) + ringOffset, m_instanceStaging.data(),
                        uploadBytes);
            SDL_UnmapGPUTransferBuffer(m_impl->device, m_impl->instanceTransfer);

            SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(m_renderer.m_impl->cmdBuf);
            if (copyPass) {
                SDL_GPUTransferBufferLocation src = {};
                src.transfer_buffer = m_impl->instanceTransfer;
                src.offset = ringOffset;
                SDL_GPUBufferRegion dst = {};
                dst.buffer = m_impl->instanceBuffer;
                dst.offset = 0;
                dst.size = uploadBytes;
                SDL_UploadToGPUBuffer(copyPass, &src, &dst, false);
                SDL_EndGPUCopyPass(copyPass);
            }
        }
    }

    SDL_GPUColorTargetInfo colorTarget = {};
    colorTarget.texture = colorTex;
    colorTarget.clear_color = {
        m_renderer.m_clearColor[0],
        m_renderer.m_clearColor[1],
        m_renderer.m_clearColor[2],
        m_renderer.m_clearColor[3]
    };
    const bool shouldClear = m_clearColor && !m_renderer.m_hasClearedThisFrame;
    colorTarget.load_op = shouldClear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    colorTarget.store_op = SDL_GPU_STOREOP_STORE;

    // Reversed-Z: clear depth to 0.0 (far plane), or preserve existing depth when clearDepth == false
    SDL_GPUDepthStencilTargetInfo depthTarget = {};
    depthTarget.texture = depthTex;
    depthTarget.clear_depth = 0.0f;
    depthTarget.load_op = m_clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    depthTarget.store_op = SDL_GPU_STOREOP_STORE;
    depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.cycle = m_clearDepth;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(
        m_renderer.m_impl->cmdBuf, &colorTarget, 1, &depthTarget);
    if (!pass) {
        LOG_ERROR() << "MeshRenderer3D::end: SDL_BeginGPURenderPass failed: " << SDL_GetError();
        return;
    }

    SDL_GPUViewport viewport = {
        0.0f, 0.0f,
        static_cast<float>(targetW), static_cast<float>(targetH),
        0.0f, 1.0f
    };
    SDL_SetGPUViewport(pass, &viewport);

    // Push Scene-level UBOs (slot 0) ONCE per pass
    SceneVertexUBO sceneVert = {};
    std::memcpy(sceneVert.viewProj, m_viewProjRel.m, sizeof(sceneVert.viewProj));
    SDL_PushGPUVertexUniformData(m_renderer.m_impl->cmdBuf, 0, &sceneVert, sizeof(sceneVert));
    ++m_lastUniformPushes;

    const Vector3 relLightPos = m_light.position - m_camera.position;
    SceneFragmentUBO sceneFrag = {};
    sceneFrag.lightPosIntensity[0] = relLightPos.x;
    sceneFrag.lightPosIntensity[1] = relLightPos.y;
    sceneFrag.lightPosIntensity[2] = relLightPos.z;
    sceneFrag.lightPosIntensity[3] = m_light.intensity;

    if (m_light.useLinearColors) {
        sceneFrag.lightColorTime[0] = m_light.linearColor.x;
        sceneFrag.lightColorTime[1] = m_light.linearColor.y;
        sceneFrag.lightColorTime[2] = m_light.linearColor.z;
        sceneFrag.ambientColorIntensity[0] = m_light.linearAmbientColor.x;
        sceneFrag.ambientColorIntensity[1] = m_light.linearAmbientColor.y;
        sceneFrag.ambientColorIntensity[2] = m_light.linearAmbientColor.z;
    } else {
        sceneFrag.lightColorTime[0] = static_cast<float>(m_light.color.r) / 255.0f;
        sceneFrag.lightColorTime[1] = static_cast<float>(m_light.color.g) / 255.0f;
        sceneFrag.lightColorTime[2] = static_cast<float>(m_light.color.b) / 255.0f;
        sceneFrag.ambientColorIntensity[0] = static_cast<float>(m_light.ambientColor.r) / 255.0f;
        sceneFrag.ambientColorIntensity[1] = static_cast<float>(m_light.ambientColor.g) / 255.0f;
        sceneFrag.ambientColorIntensity[2] = static_cast<float>(m_light.ambientColor.b) / 255.0f;
    }
    sceneFrag.lightColorTime[3] = m_sceneTime;
    sceneFrag.ambientColorIntensity[3] = m_light.ambientIntensity;

    // Camera is at origin in camera-relative space; w carries primary star physical radius
    sceneFrag.cameraPosPad[0] = 0.0f;
    sceneFrag.cameraPosPad[1] = 0.0f;
    sceneFrag.cameraPosPad[2] = 0.0f;
    sceneFrag.cameraPosPad[3] = std::max(0.0f, m_light.sourceRadius);

    sceneFrag.lightMeta[0] = static_cast<float>(m_lights.count);
    sceneFrag.lightMeta[1] = m_light.hasSecondary ? 1.0f : 0.0f;
    sceneFrag.lightMeta[2] = std::clamp(m_light.temperatureNorm, 0.0f, 1.0f);
    sceneFrag.lightMeta[3] = std::max(0.0f, m_light.secondarySourceRadius);

    for (uint8_t i = 0; i < m_lights.count && i < kMaxLights3D; ++i) {
        const Light3D &src = m_lights.lights[i];
        GpuLightUBO &dst = sceneFrag.lights[i];
        const float intensity = src.enabled ? src.intensity : 0.0f;
        const float cr = static_cast<float>(src.color.r) / 255.0f;
        const float cg = static_cast<float>(src.color.g) / 255.0f;
        const float cb = static_cast<float>(src.color.b) / 255.0f;
        dst.colorRange[0] = cr;
        dst.colorRange[1] = cg;
        dst.colorRange[2] = cb;
        dst.colorRange[3] = src.range;
        dst.coneType[0] = std::cos(src.innerConeAngleRad);
        dst.coneType[1] = std::cos(src.outerConeAngleRad);
        dst.coneType[2] = static_cast<float>(src.type);
        dst.coneType[3] = src.enabled ? 1.0f : 0.0f;

        if (src.type == LightType3D::Global) {
            Vector3 dir = src.direction.normalized();
            // Camera-relative: directions are translation-invariant.
            dst.posDirIntensity[0] = dir.x;
            dst.posDirIntensity[1] = dir.y;
            dst.posDirIntensity[2] = dir.z;
            dst.posDirIntensity[3] = intensity;
            dst.dirAtten[0] = dir.x;
            dst.dirAtten[1] = dir.y;
            dst.dirAtten[2] = dir.z;
            dst.dirAtten[3] = src.attenuation;
            dst.colorRange[3] = 0.0f;
        } else {
            const Vector3 relPos =
                src.cameraRelative ? src.position : (src.position - m_camera.position);
            dst.posDirIntensity[0] = relPos.x;
            dst.posDirIntensity[1] = relPos.y;
            dst.posDirIntensity[2] = relPos.z;
            dst.posDirIntensity[3] = intensity;
            Vector3 dir = src.direction.normalized();
            dst.dirAtten[0] = dir.x;
            dst.dirAtten[1] = dir.y;
            dst.dirAtten[2] = dir.z;
            dst.dirAtten[3] = src.attenuation;
        }
    }

    const Vector3 relSecondaryPos = m_light.secondaryPosition - m_camera.position;
    sceneFrag.secondaryPosIntensity[0] = relSecondaryPos.x;
    sceneFrag.secondaryPosIntensity[1] = relSecondaryPos.y;
    sceneFrag.secondaryPosIntensity[2] = relSecondaryPos.z;
    sceneFrag.secondaryPosIntensity[3] = m_light.hasSecondary ? m_light.secondaryIntensity : 0.0f;

    sceneFrag.secondaryColorPad[0] = m_light.secondaryLinearColor.x;
    sceneFrag.secondaryColorPad[1] = m_light.secondaryLinearColor.y;
    sceneFrag.secondaryColorPad[2] = m_light.secondaryLinearColor.z;
    sceneFrag.secondaryColorPad[3] = std::max(0.0f, m_light.sourceRadius);

    const Vector3 bounceDir = (m_light.skyBounceDirection.lengthSquared() > 1.0e-8f)
                                  ? m_light.skyBounceDirection.normalized()
                                  : Vector3(0.0f, -1.0f, 0.0f);
    sceneFrag.skyBounceDirIntensity[0] = bounceDir.x;
    sceneFrag.skyBounceDirIntensity[1] = bounceDir.y;
    sceneFrag.skyBounceDirIntensity[2] = bounceDir.z;
    sceneFrag.skyBounceDirIntensity[3] = std::max(0.0f, m_light.skyBounceIntensity);

    sceneFrag.skyBounceColorPad[0] = m_light.skyBounceColor.x;
    sceneFrag.skyBounceColorPad[1] = m_light.skyBounceColor.y;
    sceneFrag.skyBounceColorPad[2] = m_light.skyBounceColor.z;
    sceneFrag.skyBounceColorPad[3] = 0.0f;

    SDL_PushGPUFragmentUniformData(m_renderer.m_impl->cmdBuf, 0, &sceneFrag, sizeof(sceneFrag));
    ++m_lastUniformPushes;

    SDL_GPUGraphicsPipeline* boundPipeline = nullptr;
    const Mesh3D* boundMesh = nullptr;
    SDL_GPUTexture* boundGpuTexture = nullptr;
    MaterialFragmentUBO lastMatFrag = {};
    bool hasLastMatFrag = false;

    for (const DrawCommand& cmd : m_drawQueue) {
        SDL_GPUGraphicsPipeline* gpuPipeline = cmd.pipeline->m_impl->pipeline;
        if (boundPipeline != gpuPipeline) {
            SDL_BindGPUGraphicsPipeline(pass, gpuPipeline);
            boundPipeline = gpuPipeline;
            boundGpuTexture = nullptr;
            hasLastMatFrag = false;
            ++m_lastPipelineSwitches;
        }

        if (!cmd.mesh) {
            // Vertexless fullscreen pass (e.g., procedural deep-space skybox / lens flare)
            if (cmd.extraVertUniform && cmd.extraVertUniformSize > 0) {
                SDL_PushGPUVertexUniformData(m_renderer.m_impl->cmdBuf, cmd.extraVertSlot,
                                             cmd.extraVertUniform,
                                             static_cast<Uint32>(cmd.extraVertUniformSize));
                ++m_lastUniformPushes;
            }
            if (cmd.extraFragUniform && cmd.extraFragUniformSize > 0) {
                SDL_PushGPUFragmentUniformData(m_renderer.m_impl->cmdBuf, cmd.extraFragSlot,
                                               cmd.extraFragUniform,
                                               static_cast<Uint32>(cmd.extraFragUniformSize));
                ++m_lastUniformPushes;
            }
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            boundMesh = nullptr;
            hasLastMatFrag = false;
            continue;
        }

        const bool instanced = cmd.instanceCount > 0u;
        if (boundMesh != cmd.mesh || instanced) {
            SDL_GPUBufferBinding vbBinding = {};
            vbBinding.buffer = cmd.mesh->m_impl->vertexBuffer;
            vbBinding.offset = 0;
            SDL_BindGPUVertexBuffers(pass, 0, &vbBinding, 1);

            SDL_GPUBufferBinding ibBinding = {};
            ibBinding.buffer = cmd.mesh->m_impl->indexBuffer;
            ibBinding.offset = 0;
            SDL_BindGPUIndexBuffer(pass, &ibBinding, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            boundMesh = instanced ? nullptr : cmd.mesh;
        }

        if (instanced && m_impl->instanceBuffer) {
            SDL_GPUBufferBinding instBinding = {};
            instBinding.buffer = m_impl->instanceBuffer;
            instBinding.offset =
                cmd.instanceStagingOffset * static_cast<Uint32>(sizeof(MeshInstanceGPU));
            SDL_BindGPUVertexBuffers(pass, 1, &instBinding, 1);
        }

        // Push Object vertex UBO (slot 1) or custom vertex UBO override.
        // Instanced draws read per-instance transforms from VB slot 1, so skip ObjectVertexUBO.
        if (cmd.extraVertUniform && cmd.extraVertUniformSize > 0 && cmd.extraVertSlot == 1) {
            SDL_PushGPUVertexUniformData(m_renderer.m_impl->cmdBuf, 1,
                                         cmd.extraVertUniform,
                                         static_cast<Uint32>(cmd.extraVertUniformSize));
            ++m_lastUniformPushes;
        } else if (!instanced) {
            ObjectVertexUBO objVert = {};
            std::memcpy(objVert.model, cmd.relativeModel.m, sizeof(objVert.model));
            std::memcpy(objVert.normalMatrix, cmd.normalMatrix.m, sizeof(objVert.normalMatrix));
            SDL_PushGPUVertexUniformData(m_renderer.m_impl->cmdBuf, 1, &objVert, sizeof(objVert));
            ++m_lastUniformPushes;
            if (cmd.extraVertUniform && cmd.extraVertUniformSize > 0) {
                SDL_PushGPUVertexUniformData(m_renderer.m_impl->cmdBuf, cmd.extraVertSlot,
                                             cmd.extraVertUniform,
                                             static_cast<Uint32>(cmd.extraVertUniformSize));
                ++m_lastUniformPushes;
            }
        }

        MaterialFragmentUBO matFrag = {};
        matFrag.baseColor[0] = static_cast<float>(cmd.material.baseColor.r) / 255.0f;
        matFrag.baseColor[1] = static_cast<float>(cmd.material.baseColor.g) / 255.0f;
        matFrag.baseColor[2] = static_cast<float>(cmd.material.baseColor.b) / 255.0f;
        matFrag.baseColor[3] = static_cast<float>(cmd.material.baseColor.a) / 255.0f;

        matFrag.materialParams[0] = cmd.material.emissive;
        matFrag.materialParams[1] = cmd.material.specular;
        matFrag.materialParams[2] = cmd.material.shininess;
        matFrag.materialParams[3] = cmd.material.time;
        if (!hasLastMatFrag || std::memcmp(&matFrag, &lastMatFrag, sizeof(matFrag)) != 0) {
            SDL_PushGPUFragmentUniformData(m_renderer.m_impl->cmdBuf, 1, &matFrag, sizeof(matFrag));
            lastMatFrag = matFrag;
            hasLastMatFrag = true;
            ++m_lastUniformPushes;
        }

        if (cmd.extraFragUniform && cmd.extraFragUniformSize > 0) {
            SDL_PushGPUFragmentUniformData(m_renderer.m_impl->cmdBuf, cmd.extraFragSlot,
                                           cmd.extraFragUniform,
                                           static_cast<Uint32>(cmd.extraFragUniformSize));
            ++m_lastUniformPushes;
        }

        if (cmd.texture && cmd.texture->m_impl && cmd.texture->m_impl->texture &&
            m_renderer.m_impl->sampler) {
            SDL_GPUTexture* gpuTex = cmd.texture->m_impl->texture;
            if (boundGpuTexture != gpuTex) {
                SDL_GPUTextureSamplerBinding samplerBinding = {};
                samplerBinding.texture = gpuTex;
                samplerBinding.sampler = m_renderer.m_impl->sampler;
                SDL_BindGPUFragmentSamplers(pass, 0, &samplerBinding, 1);
                boundGpuTexture = gpuTex;
                ++m_lastTextureBinds;
            }
        }

        const Uint32 instances = instanced ? cmd.instanceCount : 1u;
        SDL_DrawGPUIndexedPrimitives(pass, cmd.mesh->m_impl->gpuIndexCount, instances, 0, 0, 0);
    }

    SDL_EndGPURenderPass(pass);
    m_renderer.m_hasClearedThisFrame = true;
    m_lastDrawCount = m_drawQueue.size();
}

} // namespace thengine::g3d
