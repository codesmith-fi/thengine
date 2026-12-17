#include "thengine/ui/UIAnchoredCallout.h"

namespace thengine::ui {

UIAnchoredCallout::UIAnchoredCallout() {
  m_callout.setThemeCyan();
  // Tutorial tips read a bit larger than dense body-name callouts.
  m_callout.setTitleScale(11.0f);
  m_callout.setSubtitleScale(8.5f);
  m_callout.setAutoWidth(true);
  m_callout.setAutoFlip(true);
  m_callout.setAlpha(0.0f);
}

UIAnchoredCallout::UIAnchoredCallout(std::string title, std::string subtitle)
    : UIAnchoredCallout() {
  setText(std::move(title), std::move(subtitle));
}

void UIAnchoredCallout::open() noexcept { setOpen(true); }

void UIAnchoredCallout::close() noexcept { setOpen(false); }

void UIAnchoredCallout::setOpen(bool open) noexcept {
  m_open = open;
  m_callout.setAlpha(open ? 1.0f : 0.0f);
}

void UIAnchoredCallout::setText(std::string title, std::string subtitle) {
  m_callout.setText(std::move(title), std::move(subtitle));
}

void UIAnchoredCallout::setText(std::string title,
                                std::vector<std::string> bodyLines) {
  m_callout.setText(std::move(title), std::move(bodyLines));
}

void UIAnchoredCallout::setTitle(std::string title) {
  m_callout.setTitle(std::move(title));
}

void UIAnchoredCallout::setSubtitle(std::string subtitle) {
  m_callout.setSubtitle(std::move(subtitle));
}

void UIAnchoredCallout::setBodyLines(std::vector<std::string> lines) {
  m_callout.setBodyLines(std::move(lines));
}

const std::string &UIAnchoredCallout::title() const noexcept {
  return m_callout.title();
}

const std::string &UIAnchoredCallout::subtitle() const noexcept {
  return m_callout.subtitle();
}

std::vector<std::string> UIAnchoredCallout::bodyLines() const {
  return m_callout.bodyLines();
}

void UIAnchoredCallout::setAnchor(const Vector2 &worldPos,
                                  float perimeterRadius) noexcept {
  m_callout.setAnchorWorldPos(worldPos);
  m_callout.setPerimeterRadius(perimeterRadius);
}

void UIAnchoredCallout::setAnchorWorldPos(const Vector2 &pos) noexcept {
  m_callout.setAnchorWorldPos(pos);
}

void UIAnchoredCallout::setPerimeterRadius(float radius) noexcept {
  m_callout.setPerimeterRadius(radius);
}

Vector2 UIAnchoredCallout::anchorWorldPos() const noexcept {
  return m_callout.anchorWorldPos();
}

float UIAnchoredCallout::perimeterRadius() const noexcept {
  return m_callout.perimeterRadius();
}

void UIAnchoredCallout::setTheme(Theme theme) noexcept {
  m_callout.setTheme(theme);
}

void UIAnchoredCallout::setArmDirection(ArmDirection dir) noexcept {
  m_callout.setArmDirection(dir);
}

void UIAnchoredCallout::setAlpha(float alpha) noexcept {
  m_callout.setAlpha(alpha);
}

float UIAnchoredCallout::alpha() const noexcept { return m_callout.alpha(); }

void UIAnchoredCallout::update(Input & /*input*/, float dt) { update(dt); }

void UIAnchoredCallout::update(float dt) {
  if (!m_open) {
    return;
  }
  m_callout.update(dt);
}

void UIAnchoredCallout::draw(VectorBatch &batch, const Camera2D &camera,
                             float screenW, float screenH) {
  if (!m_open) {
    return;
  }
  m_callout.draw(batch, camera, screenW, screenH);
}

} // namespace thengine::ui
