#pragma once

#include <cstdint>
#include <memory>

namespace thengine {

class Renderer;

/** The looks ScreenEffect can put on a picture. */
enum class ScreenLook : std::uint8_t {
  None = 0,
  CrtTube = 1,
  BlackAndWhite = 2,
  GreenTerminal = 3,
};

/**
 * Full-screen CRT tube, black and white film and green terminal looks. Whatever
 * is drawn between begin() and end() goes through one full-resolution pass.
 * Bloom is separate: a PostProcessBloom used inside works as usual.
 *
 *   thengine::ScreenEffect screen(renderer);
 *   screen.begin(thengine::ScreenLook::CrtTube, 1.0f);
 *   // draw the frame
 *   screen.end(seconds);
 *
 * Needs assets/shaders/screen_effect.frag. Create it at load time and keep it.
 * The offscreen target is made on the first use and again when the size changes.
 */
class ScreenEffect {
public:
  explicit ScreenEffect(Renderer &renderer);
  ~ScreenEffect();

  ScreenEffect(const ScreenEffect &) = delete;
  ScreenEffect &operator=(const ScreenEffect &) = delete;
  ScreenEffect(ScreenEffect &&) = delete;
  ScreenEffect &operator=(ScreenEffect &&) = delete;

  /** False where the shader could not be loaded; pictures then stay as they are. */
  [[nodiscard]] bool isAvailable() const noexcept;

  /**
   * Redirect the following draws into the effect's target. strength, 0..1,
   * scales the distortions (curvature, scanlines, jitter, grain, vignette); the
   * two one-colour looks keep their colours at 0.
   *
   * Returns false, leaving draws where they were, for ScreenLook::None, for a
   * CrtTube at strength 0 and when the effect is not available.
   */
  bool begin(ScreenLook look, float strength);

  /**
   * Draw the captured picture with the look onto the target that was active at
   * begin(). seconds is the game's running clock, for the animated parts. Does
   * nothing when begin() returned false.
   */
  void end(float seconds);

private:
  struct Impl;

  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
