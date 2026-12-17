#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/ui/UIComponent.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace thengine {
class VectorBatch;
namespace audio {
class AudioManager;
}
} // namespace thengine

namespace thengine::ui {

/**
 * Instant high-priority HUD flash — single slot, zero queue.
 * New `show()` replaces any active alert (visual + dedicated HUD alert SFX).
 *
 * Lifecycle default: ~1.0s hold + ~0.2s fade-out (total ≈ 1.2s).
 * Audio fires synchronously inside `show()` (frame 0), never deferred.
 */
/**
 * Severity for ShowAlert(text, HUDAlertSeverity) / UIHUDAlert::show().
 * Maps 1:1 to dedicated HUD-alert SFX on AudioManager.
 */
enum class HUDAlertSeverity : uint8_t {
  ActionDenied, // Low double-buzz — fuel empty, cargo full, invalid target
  Warning,      // Sharp high-pitch beep — proximity/collision, shields low
  Critical,     // Urgent klaxon — hull critical, reactor overload
};

/** @deprecated Prefer HUDAlertSeverity — kept as a short alias. */
using AlertType = HUDAlertSeverity;

class UIHUDAlert : public UIComponent {
public:
  static constexpr float kDefaultDuration = 1.2f;
  static constexpr float kFadeOutSec = 0.20f;

  UIHUDAlert();

  /** Bind AudioManager for SFX; null = visuals only. */
  void setAudio(audio::AudioManager *audio) noexcept { m_audio = audio; }
  [[nodiscard]] audio::AudioManager *audio() const noexcept { return m_audio; }

  /**
   * Instant overwrite show — call style:
   *   showAlert("NOT ENOUGH FUEL TO JUMP", HUDAlertSeverity::ActionDenied);
   * Stops prior HUD-alert SFX on the dedicated bus, plays mapped tone on
   * frame 0, then resets the visual lifecycle (~1.2s default).
   */
  void show(std::string text, HUDAlertSeverity severity,
            float duration = kDefaultDuration);

  /**
   * In-place replacement when an alert whose text starts with `keyPrefix` is
   * already visible: overwrite text, reset hold/fade timer, skip SFX replay.
   * Returns false if inactive or prefix mismatch (caller should `show()`).
   */
  [[nodiscard]] bool coalesce(std::string_view keyPrefix, std::string text,
                              HUDAlertSeverity severity,
                              float duration = kDefaultDuration);

  void clear();

  /** Clear only when the active alert text starts with `keyPrefix`. */
  bool clearIfPrefix(std::string_view keyPrefix);

  void setScreenSize(float width, float height) noexcept;
  [[nodiscard]] bool isShowing() const noexcept {
    return m_phase != Phase::Inactive;
  }
  [[nodiscard]] HUDAlertSeverity activeSeverity() const noexcept {
    return m_severity;
  }
  [[nodiscard]] const std::string &activeText() const noexcept { return m_text; }

  void update(Input &input, float dt) override;
  /** Shadows UIComponent::update(float); call via UIHUDAlert& from HudLayer. */
  void update(float dt);
  [[nodiscard]] bool shouldUpdate() const override { return true; }

  using UIComponent::draw;
  void draw(VectorBatch &batch);

private:
  enum class Phase : uint8_t { Inactive, Hold, FadeOut };

  void playAlertSound(HUDAlertSeverity severity);
  void layout();
  [[nodiscard]] static Color textColorFor(HUDAlertSeverity severity) noexcept;
  [[nodiscard]] static Color borderColorFor(HUDAlertSeverity severity) noexcept;
  [[nodiscard]] static Color scaleAlpha(Color c, float a) noexcept;

  audio::AudioManager *m_audio = nullptr;
  std::string m_text;
  HUDAlertSeverity m_severity = HUDAlertSeverity::ActionDenied;
  Phase m_phase = Phase::Inactive;
  float m_holdSec = 1.0f;
  float m_timer = 0.0f;
  float m_alpha = 0.0f;
  float m_screenW = 0.0f;
  float m_screenH = 0.0f;
  float m_textScale = 12.0f;
  float m_letterSpacing = 1.30f;
  float m_paddingX = 22.0f;
  float m_paddingY = 10.0f;
  /** Priority of the last played HUD alert SFX (for stop-on-overwrite). */
  int m_lastAudioPriority = -1;
};

} // namespace thengine::ui
