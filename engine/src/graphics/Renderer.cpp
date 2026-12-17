#include "thengine/Renderer.h"
#include "graphics/GpuPimpl.h"
#include "thengine/DebugLogger.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/SpriteEffect.h"
#include "thengine/graphics/BasicEffect.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>
#include <cstring>
#include <fstream>
#include <vector>
#include <string>

static std::vector<uint8_t> readBinaryFile(const std::string& path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file.is_open()) {
    return {};
  }
  std::streamsize size = file.tellg();
  file.seekg(0, std::ios::beg);
  std::vector<uint8_t> buffer(size);
  file.read(reinterpret_cast<char*>(buffer.data()), size);
  return buffer;
}

// Prefer cwd (Game sets it from SDL_GetBasePath), then absolute base path —
// Win packaging can still leave the process cwd elsewhere if launchers differ.
static std::vector<uint8_t> readShaderBinary(const std::string& relativePath,
                                             std::string& resolvedPathOut) {
  resolvedPathOut = relativePath;
  std::vector<uint8_t> code = readBinaryFile(relativePath);
  if (!code.empty()) {
    return code;
  }
  if (const char* base = SDL_GetBasePath()) {
    resolvedPathOut = std::string(base) + relativePath;
    code = readBinaryFile(resolvedPathOut);
  }
  return code;
}

// Formats we ship under assets/shaders/: SPIR-V (.spv) always, DXIL (.dxil)
// for Windows D3D12 (Win11 VMs without a Vulkan ICD), MSL on Apple.
// Device selection: Vulkan preferred when present; D3D12 when only DXIL works.
static constexpr SDL_GPUShaderFormat kShippedShaderFormats =
    SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL |
    SDL_GPU_SHADERFORMAT_MSL;

static std::string describeShaderFormats(SDL_GPUShaderFormat formats) {
  std::string out;
  auto append = [&](const char* name) {
    if (!out.empty())
      out += '|';
    out += name;
  };
  if (formats & SDL_GPU_SHADERFORMAT_SPIRV)
    append("SPIRV");
  if (formats & SDL_GPU_SHADERFORMAT_DXIL)
    append("DXIL");
  if (formats & SDL_GPU_SHADERFORMAT_DXBC)
    append("DXBC");
  if (formats & SDL_GPU_SHADERFORMAT_MSL)
    append("MSL");
  if (formats & SDL_GPU_SHADERFORMAT_METALLIB)
    append("METALLIB");
  if (out.empty())
    out = "none";
  return out;
}

static SDL_GPUShader* loadShaderFile(SDL_GPUDevice* device, const std::string& basePath,
                                     SDL_GPUShaderStage stage, uint32_t numSamplers,
                                     uint32_t numUniformBuffers) {
  SDL_GPUShaderFormat supportedFormats = SDL_GetGPUShaderFormats(device);
  std::string path = basePath;
  SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;

  if (supportedFormats & SDL_GPU_SHADERFORMAT_SPIRV) {
    path += ".spv";
    format = SDL_GPU_SHADERFORMAT_SPIRV;
  } else if (supportedFormats & SDL_GPU_SHADERFORMAT_DXIL) {
    path += ".dxil";
    format = SDL_GPU_SHADERFORMAT_DXIL;
  } else if (supportedFormats & SDL_GPU_SHADERFORMAT_MSL) {
    path += ".msl";
    format = SDL_GPU_SHADERFORMAT_MSL;
  } else {
    LOG_ERROR() << "No usable shader format on GPU device (supported="
                << describeShaderFormats(supportedFormats)
                << ") for " << basePath;
    return nullptr;
  }

  std::string resolvedPath;
  std::vector<uint8_t> code = readShaderBinary(path, resolvedPath);
  if (code.empty()) {
    LOG_ERROR() << "Failed to read shader binary: " << path
                << " (tried cwd and SDL_GetBasePath; device formats="
                << describeShaderFormats(supportedFormats)
                << "). Ship matching .spv/.dxil next to the executable, or "
                   "install Vulkan (SDL_GPU_DRIVER=vulkan).";
    return nullptr;
  }

  SDL_GPUShaderCreateInfo info = {};
  info.code = code.data();
  info.code_size = code.size();
  info.entrypoint = "main";
  info.format = format;
  info.stage = stage;
  info.num_samplers = numSamplers;
  info.num_storage_textures = 0;
  info.num_storage_buffers = 0;
  info.num_uniform_buffers = numUniformBuffers;

  SDL_GPUShader* shader = SDL_CreateGPUShader(device, &info);
  if (!shader) {
    LOG_ERROR() << "SDL_CreateGPUShader failed for " << resolvedPath << ": "
                << SDL_GetError();
  }
  return shader;
}

namespace thengine {

#include "thengine/graphics/Vertex.h"

struct PushConstants {
  float transform[16];
  float r, g, b, a;
};

SDL_GPUGraphicsPipeline* Renderer::Impl::createGraphicsPipeline(SDL_GPUShader* vertShader,
                                                                SDL_GPUShader* fragShader,
                                                                BlendMode blendMode) {
  if (!device || !vertShader || !fragShader)
    return nullptr;

  SDL_GPUGraphicsPipelineCreateInfo pipelineInfo = {};
  pipelineInfo.vertex_shader = vertShader;
  pipelineInfo.fragment_shader = fragShader;

  SDL_GPUVertexBufferDescription vertexBufferDesc = {};
  vertexBufferDesc.slot = 0;
  vertexBufferDesc.pitch = sizeof(Vertex);
  vertexBufferDesc.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
  vertexBufferDesc.instance_step_rate = 0;

  SDL_GPUVertexAttribute vertexAttributes[3] = {};
  vertexAttributes[0].location = 0;
  vertexAttributes[0].buffer_slot = 0;
  vertexAttributes[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
  vertexAttributes[0].offset = offsetof(Vertex, x);

  vertexAttributes[1].location = 1;
  vertexAttributes[1].buffer_slot = 0;
  vertexAttributes[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
  vertexAttributes[1].offset = offsetof(Vertex, u);

  vertexAttributes[2].location = 2;
  vertexAttributes[2].buffer_slot = 0;
  vertexAttributes[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
  vertexAttributes[2].offset = offsetof(Vertex, r);

  pipelineInfo.vertex_input_state.vertex_buffer_descriptions =
      &vertexBufferDesc;
  pipelineInfo.vertex_input_state.num_vertex_buffers = 1;
  pipelineInfo.vertex_input_state.vertex_attributes = vertexAttributes;
  pipelineInfo.vertex_input_state.num_vertex_attributes = 3;

  pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;

  pipelineInfo.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
  pipelineInfo.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
  pipelineInfo.rasterizer_state.front_face =
      SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;

  pipelineInfo.depth_stencil_state.enable_depth_test = false;
  pipelineInfo.depth_stencil_state.enable_depth_write = false;

  SDL_GPUColorTargetDescription colorTargetDesc = {};
  colorTargetDesc.format = SDL_GetGPUSwapchainTextureFormat(device, window);
  if (blendMode == BlendMode::None) {
    colorTargetDesc.blend_state.enable_blend = false;
  } else {
    colorTargetDesc.blend_state.enable_blend = true;
    if (blendMode == BlendMode::Alpha) {
      colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
      colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
      colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
      colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
      colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    } else if (blendMode == BlendMode::Additive) {
      colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
      colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
      colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    } else if (blendMode == BlendMode::AdditivePremultiplied) {
      colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
      colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    } else if (blendMode == BlendMode::SoftAdditive) {
      colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
      colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
      colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
      colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    } else if (blendMode == BlendMode::Multiplicative) {
      colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
      colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
      colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
      colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_DST_ALPHA;
      colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
      colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
  }

  pipelineInfo.target_info.color_target_descriptions = &colorTargetDesc;
  pipelineInfo.target_info.num_color_targets = 1;

  SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
  if (!pipeline) {
    LOG_ERROR() << "Failed to create graphics pipeline: " << SDL_GetError();
  }
  return pipeline;
}

SDL_GPUGraphicsPipeline* Renderer::Impl::createFullscreenPipeline(SDL_GPUShader* vertShader,
                                                                   SDL_GPUShader* fragShader,
                                                                   BlendMode blendMode,
                                                                   uint32_t /*numColorTargets*/) {
  if (!device || !vertShader || !fragShader)
    return nullptr;

  SDL_GPUGraphicsPipelineCreateInfo pipelineInfo = {};
  pipelineInfo.vertex_shader = vertShader;
  pipelineInfo.fragment_shader = fragShader;
  pipelineInfo.vertex_input_state.num_vertex_buffers = 0;
  pipelineInfo.vertex_input_state.num_vertex_attributes = 0;
  pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
  pipelineInfo.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
  pipelineInfo.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
  pipelineInfo.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
  pipelineInfo.depth_stencil_state.enable_depth_test = false;
  pipelineInfo.depth_stencil_state.enable_depth_write = false;

  SDL_GPUColorTargetDescription colorTargetDesc = {};
  colorTargetDesc.format = SDL_GetGPUSwapchainTextureFormat(device, window);
  if (blendMode == BlendMode::None) {
    colorTargetDesc.blend_state.enable_blend = false;
  } else if (blendMode == BlendMode::Additive || blendMode == BlendMode::AdditivePremultiplied) {
    colorTargetDesc.blend_state.enable_blend = true;
    colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  } else if (blendMode == BlendMode::SoftAdditive) {
    colorTargetDesc.blend_state.enable_blend = true;
    colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  } else if (blendMode == BlendMode::Multiplicative) {
    colorTargetDesc.blend_state.enable_blend = true;
    colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
    colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_DST_ALPHA;
    colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  } else {
    colorTargetDesc.blend_state.enable_blend = true;
    colorTargetDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    colorTargetDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorTargetDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorTargetDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTargetDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorTargetDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  }

  pipelineInfo.target_info.color_target_descriptions = &colorTargetDesc;
  pipelineInfo.target_info.num_color_targets = 1;

  SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(device, &pipelineInfo);
  if (!pipeline) {
    LOG_ERROR() << "Failed to create fullscreen pipeline: " << SDL_GetError();
  }
  return pipeline;
}

SDL_GPUTextureFormat Renderer::Impl::selectDepthFormat() {
  if (depthFormat != SDL_GPU_TEXTUREFORMAT_INVALID) {
    return depthFormat;
  }
  if (!device) {
    return SDL_GPU_TEXTUREFORMAT_INVALID;
  }

  constexpr SDL_GPUTextureFormat candidates[] = {
      SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
      SDL_GPU_TEXTUREFORMAT_D24_UNORM,
      SDL_GPU_TEXTUREFORMAT_D16_UNORM,
  };
  for (SDL_GPUTextureFormat fmt : candidates) {
    if (SDL_GPUTextureSupportsFormat(device, fmt, SDL_GPU_TEXTURETYPE_2D,
                                     SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
      depthFormat = fmt;
      return depthFormat;
    }
  }
  LOG_ERROR() << "No supported 2D depth-stencil texture format on GPU device.";
  return SDL_GPU_TEXTUREFORMAT_INVALID;
}

SDL_GPUTexture* Renderer::Impl::ensureDepthTexture(Uint32 width, Uint32 height) {
  if (!device || width == 0 || height == 0) {
    return nullptr;
  }

  if (depthTexture && depthWidth == width && depthHeight == height) {
    return depthTexture;
  }

  releaseDepthTexture();

  SDL_GPUTextureFormat fmt = selectDepthFormat();
  if (fmt == SDL_GPU_TEXTUREFORMAT_INVALID) {
    return nullptr;
  }

  SDL_GPUTextureCreateInfo info = {};
  info.type = SDL_GPU_TEXTURETYPE_2D;
  info.format = fmt;
  info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
  info.width = width;
  info.height = height;
  info.layer_count_or_depth = 1;
  info.num_levels = 1;
  info.sample_count = SDL_GPU_SAMPLECOUNT_1;

  depthTexture = SDL_CreateGPUTexture(device, &info);
  if (!depthTexture) {
    LOG_ERROR() << "Failed to create depth texture (" << width << "x" << height
                << "): " << SDL_GetError();
    return nullptr;
  }

  depthWidth = width;
  depthHeight = height;
  return depthTexture;
}

void Renderer::Impl::releaseDepthTexture() {
  if (device && depthTexture) {
    SDL_ReleaseGPUTexture(device, depthTexture);
  }
  depthTexture = nullptr;
  depthWidth = 0;
  depthHeight = 0;
}

Renderer::Renderer(void *window)
    : m_impl(std::make_unique<Impl>()) {
  m_impl->window = static_cast<SDL_Window*>(window);

  // Advertise shipped formats so SDL can pick Vulkan (SPIR-V) or D3D12 (DXIL).
  m_impl->device = SDL_CreateGPUDevice(kShippedShaderFormats,
                                 true,   // debug_mode
                                 nullptr // name (SDL_HINT_GPU_DRIVER / auto)
  );

  if (!m_impl->device) {
    LOG_ERROR() << "Failed to create SDL_GPUDevice: " << SDL_GetError()
                << " (need Vulkan+SPIR-V or D3D12+DXIL; try SDL_GPU_DRIVER=vulkan "
                   "or ensure assets/shaders/*.dxil are packaged)";
    return;
  }

  {
    const char* driver = SDL_GetGPUDeviceDriver(m_impl->device);
    LOG_INFO() << "SDL_GPU device driver: " << (driver ? driver : "(null)")
               << ", shader formats: "
               << describeShaderFormats(SDL_GetGPUShaderFormats(m_impl->device));
  }

  if (!SDL_ClaimWindowForGPUDevice(m_impl->device, m_impl->window)) {
    LOG_ERROR() << "Failed to claim window for GPU Device: " << SDL_GetError();
    SDL_DestroyGPUDevice(m_impl->device);
    m_impl->device = nullptr;
    return;
  }

  // Default: uncapped present when the driver allows it.
  m_impl->vsyncEnabled = false;
  setVSync(false);

  initPipeline();

  if (!isGraphicsReady()) {
    LOG_ERROR() << "No graphics pipelines created — refusing to draw. "
                   "Need assets/shaders/*.spv (Vulkan) or *.dxil (D3D12) next "
                   "to the executable. Win11 VMs without Vulkan should use "
                   "packaged DXIL via D3D12. Try SDL_GPU_DRIVER=vulkan to "
                   "force Vulkan when an ICD is available.";
    return;
  }

  LOG_INFO() << "SDL_GPUDevice initialized and window claimed successfully!";
}

bool Renderer::isGraphicsReady() const noexcept {
  return m_impl && m_impl->device &&
         (m_impl->spritePipeline || m_impl->vectorPipeline);
}

Renderer::~Renderer() {
  clearTextures();
  cleanupPipeline();

  if (m_impl && m_impl->device) {
    SDL_ReleaseWindowFromGPUDevice(m_impl->device, m_impl->window);
    SDL_DestroyGPUDevice(m_impl->device);
    m_impl->device = nullptr;
  }
}

void Renderer::createPipelineForEffect(SpriteEffect& effect, Shader& vertexShader,
                                       Shader& fragmentShader, BlendMode blendMode) {
  if (!m_impl || !effect.m_impl || !vertexShader.m_impl || !fragmentShader.m_impl) {
    return;
  }
  effect.m_impl->pipeline = m_impl->createGraphicsPipeline(
      vertexShader.m_impl->shader, fragmentShader.m_impl->shader, blendMode);
}

void Renderer::initPipeline() {
  if (!m_impl || !m_impl->device)
    return;

  SDL_GPUShader* vertShader = loadShaderFile(m_impl->device, "assets/shaders/basic.vert",
                                             SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
  if (!vertShader) {
    LOG_ERROR() << "Failed to load default vertex shader from file: assets/shaders/basic.vert";
  }

  SDL_GPUShader* fragShader = loadShaderFile(m_impl->device, "assets/shaders/basic.frag",
                                             SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
  if (!fragShader) {
    LOG_ERROR() << "Failed to load default fragment shader from file: assets/shaders/basic.frag";
  }

  if (vertShader && fragShader) {
    m_impl->spritePipeline = m_impl->createGraphicsPipeline(vertShader, fragShader, BlendMode::Alpha);
  } else {
    LOG_ERROR() << "Could not build the fallback sprite pipeline because default shaders failed to load.";
  }

  if (vertShader) SDL_ReleaseGPUShader(m_impl->device, vertShader);
  if (fragShader) SDL_ReleaseGPUShader(m_impl->device, fragShader);

  SDL_GPUShader* vectorVert = loadShaderFile(m_impl->device, "assets/shaders/vector.vert",
                                             SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
  if (!vectorVert) {
    LOG_ERROR() << "Failed to load vector vertex shader from file: assets/shaders/vector.vert";
  }

  SDL_GPUShader* vectorFrag = loadShaderFile(m_impl->device, "assets/shaders/vector.frag",
                                             SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
  if (!vectorFrag) {
    LOG_ERROR() << "Failed to load vector fragment shader from file: assets/shaders/vector.frag";
  }

  if (vectorVert && vectorFrag) {
    m_impl->vectorPipeline = m_impl->createGraphicsPipeline(vectorVert, vectorFrag, BlendMode::Alpha);
  } else {
    LOG_ERROR() << "Could not build the vector pipeline because vector shaders failed to load.";
  }

  if (vectorVert) SDL_ReleaseGPUShader(m_impl->device, vectorVert);
  if (vectorFrag) SDL_ReleaseGPUShader(m_impl->device, vectorFrag);

  SDL_GPUBufferCreateInfo bufferInfo = {};
  bufferInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
  bufferInfo.size = sizeof(Vertex) * MAX_VERTICES;

  m_impl->vertexBuffer = SDL_CreateGPUBuffer(m_impl->device, &bufferInfo);

  SDL_GPUTransferBufferCreateInfo tbInfo = {};
  tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
  tbInfo.size = sizeof(Vertex) * MAX_VERTICES;

  m_impl->transferBuffer = SDL_CreateGPUTransferBuffer(m_impl->device, &tbInfo);

  SDL_GPUSamplerCreateInfo samplerInfo = {};
  samplerInfo.min_filter = SDL_GPU_FILTER_NEAREST;
  samplerInfo.mag_filter = SDL_GPU_FILTER_NEAREST;
  samplerInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
  samplerInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  samplerInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  samplerInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  m_impl->sampler = SDL_CreateGPUSampler(m_impl->device, &samplerInfo);

  SDL_GPUSamplerCreateInfo linearInfo = {};
  linearInfo.min_filter = SDL_GPU_FILTER_LINEAR;
  linearInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
  linearInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
  linearInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  linearInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  linearInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  m_impl->linearSampler = SDL_CreateGPUSampler(m_impl->device, &linearInfo);
}

void Renderer::cleanupPipeline() {
  if (!m_impl || !m_impl->device)
    return;

  if (m_impl->sampler) {
    SDL_ReleaseGPUSampler(m_impl->device, m_impl->sampler);
    m_impl->sampler = nullptr;
  }
  if (m_impl->linearSampler) {
    SDL_ReleaseGPUSampler(m_impl->device, m_impl->linearSampler);
    m_impl->linearSampler = nullptr;
  }
  if (m_impl->spritePipeline) {
    SDL_ReleaseGPUGraphicsPipeline(m_impl->device, m_impl->spritePipeline);
    m_impl->spritePipeline = nullptr;
  }
  if (m_impl->vectorPipeline) {
    SDL_ReleaseGPUGraphicsPipeline(m_impl->device, m_impl->vectorPipeline);
    m_impl->vectorPipeline = nullptr;
  }
  if (m_impl->vertexBuffer) {
    SDL_ReleaseGPUBuffer(m_impl->device, m_impl->vertexBuffer);
    m_impl->vertexBuffer = nullptr;
  }
  if (m_impl->transferBuffer) {
    SDL_ReleaseGPUTransferBuffer(m_impl->device, m_impl->transferBuffer);
    m_impl->transferBuffer = nullptr;
  }
  m_impl->releaseDepthTexture();
}

bool Renderer::beginFrame() {
  if (!m_impl || !m_impl->device)
    return false;

  // Acquire first. Advancing the ring slot before a failed acquire burns a
  // frames-in-flight partition and can make the next successful frame write
  // into a slot the GPU is still reading — silent corruption / hard hang.
  m_impl->cmdBuf = SDL_AcquireGPUCommandBuffer(m_impl->device);
  if (!m_impl->cmdBuf)
    return false;

  // WaitAndAcquire blocks until a drawable is available. Non-blocking
  // Acquire returns NULL under VSYNC when frames-in-flight are exhausted;
  // skipping those frames looks like fullscreen flicker / missing draws.
  Uint32 swapW = 0;
  Uint32 swapH = 0;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(m_impl->cmdBuf, m_impl->window,
                                             &m_impl->swapchainTexture, &swapW,
                                             &swapH)) {
    SDL_SubmitGPUCommandBuffer(m_impl->cmdBuf);
    m_impl->cmdBuf = nullptr;
    m_impl->swapchainTexture = nullptr;
    m_impl->swapchainWidth = 0;
    m_impl->swapchainHeight = 0;
    return false;
  }

  if (!m_impl->swapchainTexture) {
    // Still possible during minimize / zero-extent swapchain recreate.
    SDL_SubmitGPUCommandBuffer(m_impl->cmdBuf);
    m_impl->cmdBuf = nullptr;
    m_impl->swapchainWidth = 0;
    m_impl->swapchainHeight = 0;
    return false;
  }

  // Claim the next ring slot only after a drawable exists for this frame.
  m_currentFrameIndex = (m_currentFrameIndex + 1) % NUM_FRAMES;
  m_vertexOffset = m_currentFrameIndex * MAX_VERTICES_PER_FRAME;
  m_frameVertices.clear();
  m_frameBatches.clear();
  m_slotUploadsThisFrame = false;
  m_impl->swapchainWidth = swapW;
  m_impl->swapchainHeight = swapH;
  m_hasClearedThisFrame = false;
  return true;
}

size_t Renderer::remainingVertexCapacity() const noexcept {
  const size_t frameStart = m_currentFrameIndex * MAX_VERTICES_PER_FRAME;
  const size_t frameEnd = frameStart + MAX_VERTICES_PER_FRAME;
  if (m_vertexOffset < frameStart || m_vertexOffset > frameEnd) {
    return 0;
  }
  const size_t ringLeft = frameEnd - m_vertexOffset;
  if (m_frameVertices.size() >= ringLeft) {
    return 0;
  }
  return ringLeft - m_frameVertices.size();
}

void Renderer::endFrame() {
  if (!m_impl) {
    return;
  }

  if (m_impl->renderPass) {
    SDL_EndGPURenderPass(m_impl->renderPass);
    m_impl->renderPass = nullptr;
  }

  if (m_impl->cmdBuf) {
    // Draw any remaining batches
    renderCurrentBatches();

    // If we didn't draw anything this frame, we must still clear the screen!
    if (!m_hasClearedThisFrame) {
      SDL_GPUColorTargetInfo colorTarget = {};
      colorTarget.texture = m_impl->swapchainTexture;
      colorTarget.clear_color = {m_clearColor[0], m_clearColor[1], m_clearColor[2], m_clearColor[3]};
      colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
      colorTarget.store_op = SDL_GPU_STOREOP_STORE;
      m_impl->renderPass = SDL_BeginGPURenderPass(m_impl->cmdBuf, &colorTarget, 1, nullptr);
      SDL_EndGPURenderPass(m_impl->renderPass);
      m_impl->renderPass = nullptr;
      m_hasClearedThisFrame = true;
    }

    // Submit command buffer asynchronously without acquiring a fence
    SDL_SubmitGPUCommandBuffer(m_impl->cmdBuf);
    m_impl->cmdBuf = nullptr;
  }
}

void Renderer::renderCurrentBatches() {
  if (!m_impl || m_frameVertices.empty() || !m_impl->cmdBuf)
    return;
  if (!m_impl->spritePipeline && !m_impl->vectorPipeline) {
    static bool loggedNoPipeline = false;
    if (!loggedNoPipeline) {
      LOG_ERROR() << "renderCurrentBatches: no sprite/vector pipeline — dropping draws";
      loggedNoPipeline = true;
    }
    m_frameVertices.clear();
    m_frameBatches.clear();
    return;
  }
  if (!m_impl->vertexBuffer || !m_impl->transferBuffer) {
    static bool loggedNoBuffers = false;
    if (!loggedNoBuffers) {
      LOG_ERROR() << "renderCurrentBatches: GPU vertex buffers missing — dropping draws";
      loggedNoBuffers = true;
    }
    m_frameVertices.clear();
    m_frameBatches.clear();
    return;
  }

  // 1. End any active render pass
  if (m_impl->renderPass) {
    SDL_EndGPURenderPass(m_impl->renderPass);
    m_impl->renderPass = nullptr;
  }

  // 2. Hard budget: never wrap mid-frame into this slot's start. Wrapping
  // stomps vertex data still referenced by earlier draws on the same cmdBuf
  // (silent corruption / driver wedge). Skip the flush instead.
  const size_t frameStart = m_currentFrameIndex * MAX_VERTICES_PER_FRAME;
  const size_t frameEnd = frameStart + MAX_VERTICES_PER_FRAME;
  // Heal cursor only before any upload this frame — never rewind after draws.
  if (!m_slotUploadsThisFrame &&
      (m_vertexOffset < frameStart || m_vertexOffset > frameEnd)) {
    static bool loggedDesync = false;
    if (!loggedDesync) {
      LOG_ERROR() << "Renderer vertex offset desync healed (offset="
                  << m_vertexOffset << " frameIndex=" << m_currentFrameIndex
                  << " frameStart=" << frameStart << ")";
      loggedDesync = true;
    }
    m_vertexOffset = frameStart;
  }
  if (m_frameVertices.size() > MAX_VERTICES_PER_FRAME ||
      m_vertexOffset < frameStart ||
      m_vertexOffset + m_frameVertices.size() > frameEnd) {
    static bool loggedOverflow = false;
    if (!loggedOverflow) {
      LOG_ERROR() << "Renderer vertex budget overflow — dropping "
                  << m_frameVertices.size() << " verts (offset="
                  << m_vertexOffset << " frameIndex=" << m_currentFrameIndex
                  << " frameEnd=" << frameEnd
                  << " MAX/frame=" << MAX_VERTICES_PER_FRAME << ")";
      loggedOverflow = true;
    }
    m_frameVertices.clear();
    m_frameBatches.clear();
    return;
  }

  // 3. Upload vertex data
  // Ring-partitioned staging + vertex buffers (NUM_FRAMES slots). Always
  // cycle=false: Map/Upload with cycle=true mid-frame invalidates prior
  // Upload ops still recorded on this same cmdBuf (Argon offset==0 gate and
  // the later "always Map cycle" tweak both wedge GPU drivers / hard-lock).
  // Known-good pattern from before 526ba85.
  void *map =
      SDL_MapGPUTransferBuffer(m_impl->device, m_impl->transferBuffer, false);
  if (!map) {
    static bool loggedMapFail = false;
    if (!loggedMapFail) {
      LOG_ERROR() << "SDL_MapGPUTransferBuffer failed — dropping "
                  << m_frameVertices.size() << " verts";
      loggedMapFail = true;
    }
    m_frameVertices.clear();
    m_frameBatches.clear();
    return;
  }

  std::memcpy(static_cast<char *>(map) + (m_vertexOffset * sizeof(Vertex)),
              m_frameVertices.data(),
              m_frameVertices.size() * sizeof(Vertex));
  SDL_UnmapGPUTransferBuffer(m_impl->device, m_impl->transferBuffer);

  SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(m_impl->cmdBuf);
  SDL_GPUTransferBufferLocation srcLoc = {};
  srcLoc.transfer_buffer = m_impl->transferBuffer;
  srcLoc.offset = static_cast<Uint32>(m_vertexOffset * sizeof(Vertex));

  SDL_GPUBufferRegion dstReg = {};
  dstReg.buffer = m_impl->vertexBuffer;
  dstReg.offset = static_cast<Uint32>(m_vertexOffset * sizeof(Vertex));
  dstReg.size = static_cast<Uint32>(m_frameVertices.size() * sizeof(Vertex));

  SDL_UploadToGPUBuffer(copy, &srcLoc, &dstReg, false);
  SDL_EndGPUCopyPass(copy);

  // 4. Start render pass. If this is the first draw in this frame, use CLEAR. Otherwise LOAD.
  SDL_GPUColorTargetInfo colorTarget = {};
  colorTarget.texture = m_impl->currentRenderTarget ? m_impl->currentRenderTarget : m_impl->swapchainTexture;
  colorTarget.clear_color = {m_clearColor[0], m_clearColor[1], m_clearColor[2], m_clearColor[3]};
  colorTarget.load_op = m_hasClearedThisFrame ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
  colorTarget.store_op = SDL_GPU_STOREOP_STORE;
  m_impl->renderPass = SDL_BeginGPURenderPass(m_impl->cmdBuf, &colorTarget, 1, nullptr);
  if (!m_impl->renderPass) {
    static bool loggedPassFail = false;
    if (!loggedPassFail) {
      LOG_ERROR() << "SDL_BeginGPURenderPass failed: " << SDL_GetError();
      loggedPassFail = true;
    }
    m_frameVertices.clear();
    m_frameBatches.clear();
    return;
  }
  m_hasClearedThisFrame = true;

  // 5. Draw all accumulated batches inside the render pass.
  // Prefer the active RT size, then the acquired swapchain size (actual
  // drawable), then window pixels — keeps ortho in sync with VectorBatch /
  // SpriteBatch after resize.
  int target_w = m_impl->currentTargetWidth;
  int target_h = m_impl->currentTargetHeight;
  if (target_w <= 0 || target_h <= 0) {
    if (m_impl->swapchainWidth > 0 && m_impl->swapchainHeight > 0) {
      target_w = static_cast<int>(m_impl->swapchainWidth);
      target_h = static_cast<int>(m_impl->swapchainHeight);
    } else {
      SDL_GetWindowSizeInPixels(m_impl->window, &target_w, &target_h);
    }
  }
  float W_screen = static_cast<float>(target_w);
  float H_screen = static_cast<float>(target_h);

  SDL_GPUViewport viewport = {0.0f, 0.0f, W_screen, H_screen, 0.0f, 1.0f};
  SDL_SetGPUViewport(m_impl->renderPass, &viewport);

  Matrix4 ortho = Matrix4::createOrthographic(W_screen, H_screen);

  for (const auto& batch : m_frameBatches) {
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    if (batch.isVector) {
      pipeline = m_impl->vectorPipeline;
    } else if (batch.effect && batch.effect->m_impl && batch.effect->m_impl->pipeline) {
      pipeline = batch.effect->m_impl->pipeline;
    } else {
      pipeline = m_impl->spritePipeline;
    }
    if (!pipeline) {
      static bool loggedMissingPipeline = false;
      if (!loggedMissingPipeline) {
        LOG_ERROR() << "Graphics pipeline not available — skipping draws "
                       "(shader load or pipeline create failed). Prefer Vulkan "
                       "(SDL_GPU_DRIVER=vulkan) and ensure assets/shaders/*.spv exist.";
        loggedMissingPipeline = true;
      }
      continue;
    }
    SDL_BindGPUGraphicsPipeline(m_impl->renderPass, pipeline);

    SDL_GPUBufferBinding vertexBinding = {};
    vertexBinding.buffer = m_impl->vertexBuffer;
    vertexBinding.offset = (m_vertexOffset + batch.startVertex) * sizeof(Vertex);
    SDL_BindGPUVertexBuffers(m_impl->renderPass, 0, &vertexBinding, 1);

    if (!batch.isVector) {
      SDL_GPUTextureSamplerBinding samplerBinding = {};
      samplerBinding.texture = batch.texture->m_impl->texture;
      samplerBinding.sampler = (batch.texture->m_impl->linearFilter && m_impl->linearSampler)
                                   ? m_impl->linearSampler
                                   : m_impl->sampler;
      SDL_BindGPUFragmentSamplers(m_impl->renderPass, 0, &samplerBinding, 1);

      // Push fragment lighting constants to slot 0
      struct LightingConstants {
        float ambientColor[4];
        float ambientIntensity;
        int activeLightCount;
        float padding1[2];
        PointLight lights[10];
      } lc = {};

      if (batch.hasLighting) {
        std::memcpy(lc.ambientColor, batch.ambientColor, sizeof(lc.ambientColor));
        lc.ambientIntensity = batch.ambientIntensity;
        lc.activeLightCount = batch.activeLightCount;
        for (int i = 0; i < batch.activeLightCount && i < 10; ++i) {
          lc.lights[i] = batch.lights[i];
        }
      } else {
        lc.ambientColor[0] = 1.0f;
        lc.ambientColor[1] = 1.0f;
        lc.ambientColor[2] = 1.0f;
        lc.ambientColor[3] = 1.0f;
        lc.ambientIntensity = 1.0f;
        lc.activeLightCount = 0;
      }
      SDL_PushGPUFragmentUniformData(m_impl->cmdBuf, 0, &lc, sizeof(lc));
    }

    Matrix4 finalTransform = ortho * batch.transform;

    PushConstants pc = {};
    std::memcpy(pc.transform, finalTransform.m, sizeof(pc.transform));
    pc.r = 1.0f;
    pc.g = 1.0f;
    pc.b = 1.0f;
    pc.a = 1.0f;

    SDL_PushGPUVertexUniformData(m_impl->cmdBuf, 0, &pc, sizeof(pc));

    SDL_DrawGPUPrimitives(m_impl->renderPass, batch.vertexCount, 1, 0, 0);
  }

  // 6. End render pass
  SDL_EndGPURenderPass(m_impl->renderPass);
  m_impl->renderPass = nullptr;

  // 7. Advance offset and clear lists
  m_vertexOffset += m_frameVertices.size();
  m_slotUploadsThisFrame = true;
  m_frameVertices.clear();
  m_frameBatches.clear();
}

void Renderer::setRenderTarget(std::shared_ptr<Texture> texture) {
  // Flush any accumulated batches to the current render target first
  renderCurrentBatches();

  if (texture && texture->m_impl) {
    m_impl->currentRenderTarget = texture->m_impl->texture;
    m_impl->currentTargetWidth = texture->m_impl->width;
    m_impl->currentTargetHeight = texture->m_impl->height;
  } else {
    m_impl->currentRenderTarget = nullptr;
    m_impl->currentTargetWidth = 0;
    m_impl->currentTargetHeight = 0;
  }
  m_hasClearedThisFrame = false; // Reset clear flag for the new target
}

void Renderer::getActiveTargetPixelSize(int& outW, int& outH) const noexcept {
  outW = 0;
  outH = 0;
  if (!m_impl) {
    return;
  }
  if (m_impl->currentTargetWidth > 0 && m_impl->currentTargetHeight > 0) {
    outW = m_impl->currentTargetWidth;
    outH = m_impl->currentTargetHeight;
    return;
  }
  if (m_impl->swapchainWidth > 0 && m_impl->swapchainHeight > 0) {
    outW = static_cast<int>(m_impl->swapchainWidth);
    outH = static_cast<int>(m_impl->swapchainHeight);
    return;
  }
  if (m_impl->window) {
    SDL_GetWindowSizeInPixels(m_impl->window, &outW, &outH);
  }
}

bool Renderer::copyTextureToActiveColorTarget(const std::shared_ptr<Texture>& src) {
  if (!m_impl || !m_impl->cmdBuf || !src || !src->m_impl || !src->m_impl->texture) {
    return false;
  }
  renderCurrentBatches();
  if (m_impl->renderPass) {
    SDL_EndGPURenderPass(m_impl->renderPass);
    m_impl->renderPass = nullptr;
  }

  SDL_GPUTexture* dstTex = m_impl->currentRenderTarget ? m_impl->currentRenderTarget
                                                       : m_impl->swapchainTexture;
  if (!dstTex || dstTex == src->m_impl->texture) {
    return false;
  }

  int dstW = 0;
  int dstH = 0;
  getActiveTargetPixelSize(dstW, dstH);
  const int copyW = std::min(src->m_impl->width, dstW);
  const int copyH = std::min(src->m_impl->height, dstH);
  if (copyW <= 0 || copyH <= 0) {
    return false;
  }

  SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(m_impl->cmdBuf);
  if (!copyPass) {
    return false;
  }
  SDL_GPUTextureLocation srcLoc = {};
  srcLoc.texture = src->m_impl->texture;
  SDL_GPUTextureLocation dstLoc = {};
  dstLoc.texture = dstTex;
  SDL_CopyGPUTextureToTexture(copyPass, &srcLoc, &dstLoc,
                              static_cast<Uint32>(copyW), static_cast<Uint32>(copyH), 1, false);
  SDL_EndGPUCopyPass(copyPass);
  m_hasClearedThisFrame = true;
  return true;
}

void Renderer::flush() {
  renderCurrentBatches();
}

void Renderer::clear(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  m_clearColor[0] = static_cast<float>(r) / 255.0f;
  m_clearColor[1] = static_cast<float>(g) / 255.0f;
  m_clearColor[2] = static_cast<float>(b) / 255.0f;
  m_clearColor[3] = static_cast<float>(a) / 255.0f;
}

void Renderer::fillRect(const Vector2 &pos, const Vector2 &size,
                        const Color &color) {
  // Stubbed
  (void)pos;
  (void)size;
  (void)color;
}

void Renderer::registerEffect(int id, std::shared_ptr<SpriteEffect> effect) {
  m_Effects[id] = effect;
}

void Renderer::drawBatched(std::shared_ptr<Texture> texture,
                           const Vertex *vertices, size_t vertexCount,
                           std::shared_ptr<SpriteEffect> effect,
                           const Matrix4& transformMatrix) {
  if (!texture || vertexCount == 0)
    return;

  bool canMerge = false;
  if (!m_frameBatches.empty()) {
    auto& last = m_frameBatches.back();
    if (!last.isVector && last.texture == texture && last.effect == effect &&
        last.transform == transformMatrix) {
      auto basicEffect = std::dynamic_pointer_cast<BasicEffect>(effect);
      bool hasLighting = (basicEffect != nullptr);
      if (last.hasLighting == hasLighting) {
        canMerge = true;
      }
    }
  }

  // Flush if this packet would blow the pending CPU batch. After flush, skip
  // rather than wrap the ring or insert a >MAX single draw (hang/corruption).
  if (m_frameVertices.size() + vertexCount > MAX_VERTICES_PER_FRAME) {
    renderCurrentBatches();
    canMerge = false;
  }
  if (vertexCount > MAX_VERTICES_PER_FRAME) {
    static bool loggedHuge = false;
    if (!loggedHuge) {
      LOG_ERROR() << "drawBatched skipped oversized packet: " << vertexCount
                  << " > MAX_VERTICES_PER_FRAME";
      loggedHuge = true;
    }
    return;
  }
  {
    const size_t frameStart = m_currentFrameIndex * MAX_VERTICES_PER_FRAME;
    const size_t frameEnd = frameStart + MAX_VERTICES_PER_FRAME;
    if (!m_slotUploadsThisFrame &&
        (m_vertexOffset < frameStart || m_vertexOffset > frameEnd)) {
      m_vertexOffset = frameStart;
    }
    if (m_vertexOffset + m_frameVertices.size() + vertexCount > frameEnd) {
      renderCurrentBatches();
      canMerge = false;
      if (m_vertexOffset + vertexCount > frameEnd) {
        static bool loggedSlot = false;
        if (!loggedSlot) {
          LOG_ERROR() << "drawBatched skipped: frame ring slot exhausted ("
                      << vertexCount << " verts, offset=" << m_vertexOffset
                      << " frameIndex=" << m_currentFrameIndex << ")";
          loggedSlot = true;
        }
        return;
      }
    }
  }

  if (canMerge) {
    m_frameBatches.back().vertexCount += vertexCount;
  } else {
    RenderBatch batch{};
    batch.texture = texture;
    batch.startVertex = m_frameVertices.size();
    batch.vertexCount = vertexCount;
    batch.effect = effect;
    batch.transform = transformMatrix;
    batch.isVector = false;

    // Snapshot the BasicEffect lighting parameters
    auto basicEffect = std::dynamic_pointer_cast<BasicEffect>(effect);
    if (basicEffect) {
      batch.hasLighting = true;
      Color col = basicEffect->getAmbientColor();
      batch.ambientColor[0] = static_cast<float>(col.r) / 255.0f;
      batch.ambientColor[1] = static_cast<float>(col.g) / 255.0f;
      batch.ambientColor[2] = static_cast<float>(col.b) / 255.0f;
      batch.ambientColor[3] = static_cast<float>(col.a) / 255.0f;
      batch.ambientIntensity = basicEffect->getAmbientIntensity();

      const auto& effectLights = basicEffect->getPointLights();
      batch.activeLightCount = static_cast<int>(effectLights.size());
      for (size_t i = 0; i < effectLights.size() && i < 10; ++i) {
        batch.lights[i] = effectLights[i];
      }
    } else {
      batch.hasLighting = false;
    }
    m_frameBatches.push_back(batch);
  }

  m_frameVertices.insert(m_frameVertices.end(), vertices, vertices + vertexCount);
}

void Renderer::drawVectorBatched(const Vertex *vertices, size_t vertexCount,
                                 const Matrix4 &transformMatrix) {
  if (!vertices || vertexCount == 0)
    return;

  bool canMerge = false;
  if (!m_frameBatches.empty()) {
    auto &last = m_frameBatches.back();
    if (last.isVector && last.transform == transformMatrix) {
      canMerge = true;
    }
  }

  if (m_frameVertices.size() + vertexCount > MAX_VERTICES_PER_FRAME) {
    renderCurrentBatches();
    canMerge = false;
  }
  if (vertexCount > MAX_VERTICES_PER_FRAME) {
    static bool loggedHuge = false;
    if (!loggedHuge) {
      LOG_ERROR() << "drawVectorBatched skipped oversized packet: "
                  << vertexCount << " > MAX_VERTICES_PER_FRAME";
      loggedHuge = true;
    }
    return;
  }
  {
    const size_t frameStart = m_currentFrameIndex * MAX_VERTICES_PER_FRAME;
    const size_t frameEnd = frameStart + MAX_VERTICES_PER_FRAME;
    if (!m_slotUploadsThisFrame &&
        (m_vertexOffset < frameStart || m_vertexOffset > frameEnd)) {
      m_vertexOffset = frameStart;
    }
    if (m_vertexOffset + m_frameVertices.size() + vertexCount > frameEnd) {
      renderCurrentBatches();
      canMerge = false;
      if (m_vertexOffset + vertexCount > frameEnd) {
        static bool loggedSlot = false;
        if (!loggedSlot) {
          LOG_ERROR() << "drawVectorBatched skipped: frame ring slot exhausted ("
                      << vertexCount << " verts, offset=" << m_vertexOffset
                      << " frameIndex=" << m_currentFrameIndex << ")";
          loggedSlot = true;
        }
        return;
      }
    }
  }

  if (canMerge) {
    m_frameBatches.back().vertexCount += vertexCount;
  } else {
    RenderBatch batch{};
    batch.texture = nullptr;
    batch.startVertex = m_frameVertices.size();
    batch.vertexCount = vertexCount;
    batch.effect = nullptr;
    batch.transform = transformMatrix;
    batch.isVector = true;
    batch.hasLighting = false;
    batch.ambientIntensity = 1.0f;
    batch.activeLightCount = 0;
    m_frameBatches.push_back(batch);
  }

  m_frameVertices.insert(m_frameVertices.end(), vertices, vertices + vertexCount);
}

void Renderer::getWindowSizeInPixels(int &width, int &height) const {
  width = 0;
  height = 0;
  if (!m_impl) {
    return;
  }
  // Prefer the last acquired swapchain size so UI / cameras match the
  // surface we actually draw into (avoids logical-vs-drawable drift).
  if (m_impl->swapchainWidth > 0 && m_impl->swapchainHeight > 0) {
    width = static_cast<int>(m_impl->swapchainWidth);
    height = static_cast<int>(m_impl->swapchainHeight);
    return;
  }
  if (!m_impl->window) {
    return;
  }
  SDL_GetWindowSizeInPixels(m_impl->window, &width, &height);
}

namespace {

bool applyGpuPresentMode(SDL_GPUDevice *device, SDL_Window *window,
                         bool enabled, bool *outEnabled) {
  if (!device || !window || !outEnabled) {
    return false;
  }

  SDL_GPUPresentMode presentMode = SDL_GPU_PRESENTMODE_VSYNC;
  if (enabled) {
    presentMode = SDL_GPU_PRESENTMODE_VSYNC;
    LOG_INFO() << "Using VSYNC present mode";
  } else if (SDL_WindowSupportsGPUPresentMode(device, window,
                                              SDL_GPU_PRESENTMODE_IMMEDIATE)) {
    presentMode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    LOG_INFO() << "Using IMMEDIATE present mode (VSync disabled)";
  } else if (SDL_WindowSupportsGPUPresentMode(device, window,
                                              SDL_GPU_PRESENTMODE_MAILBOX)) {
    presentMode = SDL_GPU_PRESENTMODE_MAILBOX;
    LOG_INFO() << "Using MAILBOX present mode (VSync disabled)";
  } else {
    presentMode = SDL_GPU_PRESENTMODE_VSYNC;
    LOG_INFO() << "IMMEDIATE/MAILBOX unsupported; falling back to VSYNC";
    enabled = true;
  }

  // SetGPUSwapchainParameters recreates the swapchain (Vulkan). Drain in-flight
  // work first so exclusive/borderless fullscreen doesn't present stale images.
  if (!SDL_WaitForGPUIdle(device)) {
    LOG_WARN() << "SDL_WaitForGPUIdle failed before present-mode change: "
               << SDL_GetError();
  }

  if (!SDL_SetGPUSwapchainParameters(device, window,
                                     SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                     presentMode)) {
    LOG_WARN() << "Failed to set GPU present mode: " << SDL_GetError();
    return false;
  }

  *outEnabled = enabled;
  return true;
}

} // namespace

void Renderer::setVSync(bool enabled) {
  if (!m_impl || !m_impl->device || !m_impl->window) {
    return;
  }
  if (m_impl->cmdBuf) {
    LOG_WARN() << "setVSync ignored: command buffer is open (call between frames)";
    return;
  }

  bool applied = enabled;
  if (!applyGpuPresentMode(m_impl->device, m_impl->window, enabled, &applied)) {
    return;
  }
  m_impl->vsyncEnabled = applied;
  invalidateSwapchainSize();
}

bool Renderer::isVSyncEnabled() const noexcept {
  return m_impl && m_impl->vsyncEnabled;
}

void Renderer::invalidateSwapchainSize() {
  if (!m_impl) {
    return;
  }
  m_impl->swapchainTexture = nullptr;
  m_impl->swapchainWidth = 0;
  m_impl->swapchainHeight = 0;
}

void Renderer::notifySurfaceChanged() {
  if (!m_impl || !m_impl->device || !m_impl->window) {
    return;
  }

  invalidateSwapchainSize();

  if (m_impl->cmdBuf) {
    LOG_WARN()
        << "notifySurfaceChanged: command buffer open; present mode deferred";
    return;
  }

  // Re-assert present mode after fullscreen transitions; some drivers rebuild
  // the swapchain from defaults on exclusive mode switches.
  bool applied = m_impl->vsyncEnabled;
  if (!applyGpuPresentMode(m_impl->device, m_impl->window, m_impl->vsyncEnabled,
                           &applied)) {
    return;
  }
  m_impl->vsyncEnabled = applied;
}

void Renderer::registerTexture(const std::string& path, std::shared_ptr<Texture> texture) {
  m_loadedTextures[path] = texture;
}

std::shared_ptr<Texture> Renderer::getTexture(const std::string& path) const {
  auto it = m_loadedTextures.find(path);
  if (it != m_loadedTextures.end()) {
    return it->second;
  }
  return nullptr;
}

void Renderer::clearTextures() {
  m_loadedTextures.clear();
}

} // namespace thengine
