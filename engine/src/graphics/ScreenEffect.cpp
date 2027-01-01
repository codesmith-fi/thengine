#include "thengine/graphics/ScreenEffect.h"

#include "thengine/Renderer.h"
#include "thengine/graphics/FullscreenPass.h"
#include "thengine/graphics/RenderTarget.h"
#include "thengine/graphics/Shader.h"

#include <algorithm>
#include <cmath>

namespace thengine {

namespace {

/** The shader's clock starts over here, before a float loses its precision. */
constexpr float kClockSeconds = 600.0f;

struct Uniforms {
  float screen[4];
  float look[4];
};

} // namespace

struct ScreenEffect::Impl {
  Renderer &renderer;
  std::shared_ptr<FullscreenPass> pass;
  std::shared_ptr<RenderTarget> target;
  ScreenLook look = ScreenLook::None;
  float strength = 0.0f;
  bool capturing = false;
};

ScreenEffect::ScreenEffect(Renderer &renderer)
    : m_impl(new Impl{renderer, nullptr, nullptr}) {
  const auto shader =
      Shader::loadFromFile(renderer, "assets/shaders/screen_effect.frag");
  if (shader) {
    m_impl->pass = FullscreenPass::create(renderer, shader);
  }
}

ScreenEffect::~ScreenEffect() = default;

bool ScreenEffect::isAvailable() const noexcept {
  return m_impl->pass != nullptr;
}

bool ScreenEffect::begin(ScreenLook look, float strength) {
  Impl &impl = *m_impl;
  if (impl.capturing || !impl.pass || look == ScreenLook::None ||
      (look == ScreenLook::CrtTube && strength <= 0.0f)) {
    return false;
  }
  int width = 0;
  int height = 0;
  impl.renderer.getActiveTargetPixelSize(width, height);
  if (width <= 0 || height <= 0) {
    return false;
  }
  if (!impl.target || impl.target->getWidth() != width ||
      impl.target->getHeight() != height) {
    impl.target = RenderTarget::create(impl.renderer, width, height);
    if (!impl.target) {
      return false;
    }
  }
  impl.look = look;
  impl.strength = std::clamp(strength, 0.0f, 1.0f);
  impl.renderer.pushRenderTarget(impl.target->getTexture());
  impl.capturing = true;
  return true;
}

void ScreenEffect::end(float seconds) {
  Impl &impl = *m_impl;
  if (!impl.capturing) {
    return;
  }
  impl.capturing = false;
  impl.renderer.popRenderTarget();
  const Uniforms uniforms{{static_cast<float>(impl.target->getWidth()),
                           static_cast<float>(impl.target->getHeight()),
                           std::fmod(seconds, kClockSeconds), impl.strength},
                          {static_cast<float>(impl.look), 0.0f, 0.0f, 0.0f}};
  impl.pass->draw({impl.target->getTexture()}, &uniforms, sizeof uniforms);
}

} // namespace thengine
