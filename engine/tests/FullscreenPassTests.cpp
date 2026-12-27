// GPU tests for render target push/pop, PostProcessBloom target restore and
// FullscreenPass. Draws offscreen and reads pixels back. Skipped (exit code 77)
// when the machine has no usable GPU device.
#include "../src/graphics/GpuPimpl.h"
#include "thengine/Game.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/FullscreenPass.h"
#include "thengine/graphics/PostProcessBloom.h"
#include "thengine/graphics/RenderTarget.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/Texture.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace thengine;

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "Line %d: %s (%s)\n", __LINE__, #expr, SDL_GetError()); \
    std::exit(1); } } while (false)

// Reach the private implementation for pixel readback without widening the
// public API: explicit instantiation may name private members.
auto implOf(Renderer& r);
auto implOf(Texture& t);
template <auto Member> struct RendererAccess {
    friend auto implOf(Renderer& r) { return (r.*Member).get(); }
};
template <auto Member> struct TextureAccess {
    friend auto implOf(Texture& t) { return (t.*Member).get(); }
};
template struct RendererAccess<&Renderer::m_impl>;
template struct TextureAccess<&Texture::m_impl>;

namespace {

struct Rgb { int r, g, b; };

// Reads one pixel; call between frames only.
Rgb readPixel(Renderer& renderer, Texture& texture, int x, int y) {
    auto* ri = implOf(renderer);
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = 4;
    SDL_GPUTransferBuffer* buffer = SDL_CreateGPUTransferBuffer(ri->device, &info);
    CHECK(buffer);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(ri->device);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion region = {};
    region.texture = implOf(texture)->texture;
    region.x = static_cast<Uint32>(x);
    region.y = static_cast<Uint32>(y);
    region.w = region.h = region.d = 1;
    SDL_GPUTextureTransferInfo dst = {};
    dst.transfer_buffer = buffer;
    SDL_DownloadFromGPUTexture(copy, &region, &dst);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    CHECK(fence && SDL_WaitForGPUFences(ri->device, true, &fence, 1));
    SDL_ReleaseGPUFence(ri->device, fence);
    const auto* p = static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(ri->device, buffer, false));
    CHECK(p);
    const SDL_GPUTextureFormat format = SDL_GetGPUSwapchainTextureFormat(ri->device, ri->window);
    const bool bgr = format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    const Rgb out = bgr ? Rgb{p[2], p[1], p[0]} : Rgb{p[0], p[1], p[2]};
    SDL_UnmapGPUTransferBuffer(ri->device, buffer);
    SDL_ReleaseGPUTransferBuffer(ri->device, buffer);
    return out;
}

bool near(Rgb a, Rgb b) {
    const bool ok = std::abs(a.r - b.r) <= 2 && std::abs(a.g - b.g) <= 2 && std::abs(a.b - b.b) <= 2;
    if (!ok) {
        std::fprintf(stderr, "got %d,%d,%d expected %d,%d,%d\n", a.r, a.g, a.b, b.r, b.g, b.b);
    }
    return ok;
}

using Params = std::array<std::array<float, 4>, 32>;
static_assert(sizeof(Params) == 512);

Params tint(float r, float g, float b, float a = 1.0f) {
    Params p = {};
    p[31] = {r, g, b, a};
    return p;
}

class TestGame : public Game {
public:
    explicit TestGame(std::string shaderPath)
        : Game("fullscreen pass tests", 64, 48), m_shaderPath(std::move(shaderPath)) {}
    bool finished = false;

protected:
    void onLoadContent() override {
        Renderer& r = getRenderer();
        auto frag = Shader::loadFromFile(r, m_shaderPath, 4, 1);
        CHECK(frag);
        m_opaque = FullscreenPass::create(r, frag);
        m_alpha = FullscreenPass::create(r, frag, {.blendMode = BlendMode::Alpha});
        m_additive = FullscreenPass::create(r, frag, {.blendMode = BlendMode::Additive});
        CHECK(m_opaque && m_alpha && m_additive);

        // Shaders that do not fit the pass interface are refused.
        CHECK(!FullscreenPass::create(r, nullptr));
        CHECK(!FullscreenPass::create(r, Shader::loadFromFile(r, "assets/shaders/fullscreen.vert", 0, 0)));

        const std::vector<std::uint8_t> gray(4 * 4 * 4, 51); // 4 inputs sum to 204 = 0.8
        m_gray = Texture::createFromRGBA(r, gray.data(), 4, 4);
        m_outer = RenderTarget::create(r, 64, 48);
        m_nested = RenderTarget::create(r, 32, 24);
        m_blend = RenderTarget::create(r, 16, 16);
        m_bloomOut = RenderTarget::create(r, 64, 48);
        CHECK(m_gray && m_outer && m_nested && m_blend && m_bloomOut);
        m_bloom = std::make_unique<PostProcessBloom>(r);
        m_bloom->setIntensity(0.0f); // passthrough composite

        // No frame is open yet.
        const Params p = tint(1, 1, 1);
        CHECK(!fill(*m_opaque, p));
    }

    bool onUpdate(float) override {
        if (!finished) {
            return true;
        }
        Renderer& r = getRenderer();
        // Outer content survived the nested pass, at every corner.
        for (auto [x, y] : {std::pair{0, 0}, {63, 0}, {0, 47}, {63, 47}, {32, 24}}) {
            CHECK(near(readPixel(r, *m_outer->getTexture(), x, y), {204, 0, 0}));
        }
        // The half-size target was covered completely.
        for (auto [x, y] : {std::pair{0, 0}, {31, 0}, {0, 23}, {31, 23}}) {
            CHECK(near(readPixel(r, *m_nested->getTexture(), x, y), {0, 204, 0}));
        }
        // opaque (0.4,0,0), alpha 50% of green 0.8, additive blue 0.4.
        CHECK(near(readPixel(r, *m_blend->getTexture(), 8, 8), {51, 102, 102}));
        // Bloom composited into the offscreen target that was active at begin().
        CHECK(near(readPixel(r, *m_bloomOut->getTexture(), 32, 24), {0, 0, 204}));
        return false;
    }

    void onRender(float) override {
        Renderer& r = getRenderer();
        CHECK(r.getRenderTarget() == nullptr);
        r.clear(255, 255, 255, 255); // any unwanted re-clear shows up as white

        r.pushRenderTarget(m_outer->getTexture());
        CHECK(r.getRenderTarget() == m_outer->getTexture());
        CHECK(fill(*m_opaque, tint(1, 0, 0)));

        r.pushRenderTarget(m_nested->getTexture());
        int w = 0, h = 0;
        r.getActiveTargetPixelSize(w, h);
        CHECK(w == 32 && h == 24);
        CHECK(fill(*m_opaque, tint(0, 1, 0)));
        r.popRenderTarget();
        CHECK(r.getRenderTarget() == m_outer->getTexture());

        // Adding nothing must leave the outer content alone, not clear it.
        CHECK(fill(*m_additive, tint(0, 0, 0, 0)));

        // Invalid draws are refused.
        const Params p = tint(1, 1, 1);
        auto self = m_outer->getTexture();
        CHECK(!m_opaque->draw({m_gray, m_gray, self, m_gray}, &p, sizeof(p)));
        CHECK(!m_opaque->draw({m_gray}, &p, sizeof(p)));
        CHECK(!m_opaque->draw({m_gray, m_gray, m_gray, nullptr}, &p, sizeof(p)));
        CHECK(!m_opaque->draw({m_gray, m_gray, m_gray, m_gray}, &p, 8192));
        r.popRenderTarget();
        CHECK(r.getRenderTarget() == nullptr);
        r.popRenderTarget(); // unmatched: ignored
        CHECK(r.getRenderTarget() == nullptr);

        r.pushRenderTarget(m_blend->getTexture());
        CHECK(fill(*m_opaque, tint(0.5f, 0, 0)));
        CHECK(fill(*m_alpha, tint(0, 1, 0, 0.5f)));
        CHECK(fill(*m_additive, tint(0, 0, 0.5f, 1)));
        r.popRenderTarget();

        // Bloom returns to the active target and nests with push/pop.
        r.pushRenderTarget(m_bloomOut->getTexture());
        m_bloom->begin();
        CHECK(r.getRenderTarget() != m_bloomOut->getTexture());
        CHECK(fill(*m_opaque, tint(0, 0, 1)));
        m_bloom->end();
        CHECK(r.getRenderTarget() == m_bloomOut->getTexture());
        // endFrame() unwinds this push on purpose; the next frame checks it.
        finished = ++m_frames >= 2;
    }

    void onReleaseContent() override {}

private:
    bool fill(FullscreenPass& pass, const Params& p) {
        return pass.draw({m_gray, m_gray, m_gray, m_gray}, &p, sizeof(p));
    }

    std::string m_shaderPath;
    int m_frames = 0;
    std::shared_ptr<FullscreenPass> m_opaque, m_alpha, m_additive;
    std::shared_ptr<Texture> m_gray;
    std::shared_ptr<RenderTarget> m_outer, m_nested, m_blend, m_bloomOut;
    std::unique_ptr<PostProcessBloom> m_bloom;
};

bool gpuAvailable(const char* videoDriver) {
    if (videoDriver) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, videoDriver);
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return false;
    }
    SDL_GPUDevice* device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL,
                                                false, nullptr);
    SDL_Window* window = SDL_CreateWindow("probe", 64, 48, SDL_WINDOW_HIDDEN);
    const bool ok = device && window && SDL_ClaimWindowForGPUDevice(device, window);
    if (ok) {
        SDL_ReleaseWindowFromGPUDevice(device, window);
    }
    SDL_DestroyWindow(window);
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    // Prefer no window at all; some GPU drivers cannot present without one, so
    // fall back to the desktop (a small window shows for a moment).
    if (gpuAvailable("offscreen")) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen"); // SDL_Quit cleared it
    } else if (!gpuAvailable(nullptr)) {
        std::puts("SKIP: no usable GPU device");
        return 77;
    }
    TestGame game(argv[1]);
    CHECK(game.run() == 0);
    CHECK(game.finished);
    std::puts("fullscreen pass tests OK");
    return 0;
}
