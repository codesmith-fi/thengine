#include "thengine/ui/UIFloatingCallout.h"
#include "thengine/graphics/VectorBatch.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace thengine::ui {

namespace {

constexpr std::size_t kTitleReserve = 64;
constexpr std::size_t kSubtitleReserve = 192;

[[nodiscard]] int subtitleLineCount(const std::string &text) noexcept {
  if (text.empty()) {
    return 0;
  }
  int lines = 1;
  for (char c : text) {
    if (c == '\n') {
      ++lines;
    }
  }
  return lines;
}

void assignReserved(std::string &dst, const char *src,
                    std::size_t reserveHint) noexcept {
  if (dst.capacity() < reserveHint) {
    dst.reserve(reserveHint);
  }
  if (!src || src[0] == '\0') {
    dst.clear();
    return;
  }
  dst.assign(src);
}

} // namespace

UIFloatingCallout::UIFloatingCallout() {
  m_title.reserve(kTitleReserve);
  m_subtitle.reserve(kSubtitleReserve);
  setTheme(Theme::Cyan);
}

UIFloatingCallout::UIFloatingCallout(std::string title, std::string subtitle)
    : m_title(std::move(title)), m_subtitle(std::move(subtitle)) {
  if (m_title.capacity() < kTitleReserve) {
    m_title.reserve(kTitleReserve);
  }
  if (m_subtitle.capacity() < kSubtitleReserve) {
    m_subtitle.reserve(kSubtitleReserve);
  }
  setTheme(Theme::Cyan);
}

void UIFloatingCallout::setTitleCStr(const char *title) noexcept {
  assignReserved(m_title, title, kTitleReserve);
}

void UIFloatingCallout::setSubtitleCStr(const char *subtitle) noexcept {
  assignReserved(m_subtitle, subtitle, kSubtitleReserve);
}

void UIFloatingCallout::setTitle(std::string title) {
  if (m_title.capacity() < kTitleReserve) {
    m_title.reserve(kTitleReserve);
  }
  m_title = std::move(title);
}

void UIFloatingCallout::setSubtitle(std::string subtitle) {
  if (m_subtitle.capacity() < kSubtitleReserve) {
    m_subtitle.reserve(kSubtitleReserve);
  }
  m_subtitle = std::move(subtitle);
}

void UIFloatingCallout::setBodyLines(std::vector<std::string> lines) {
  if (lines.empty()) {
    m_subtitle.clear();
    return;
  }
  std::ostringstream oss;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (i > 0) {
      oss << '\n';
    }
    oss << lines[i];
  }
  m_subtitle = oss.str();
}

std::vector<std::string> UIFloatingCallout::bodyLines() const {
  std::vector<std::string> out;
  if (m_subtitle.empty()) {
    return out;
  }
  std::string line;
  for (char c : m_subtitle) {
    if (c == '\n') {
      out.push_back(std::move(line));
      line.clear();
    } else {
      line.push_back(c);
    }
  }
  out.push_back(std::move(line));
  return out;
}

void UIFloatingCallout::setTextWithDelimiter(std::string_view combined,
                                             std::string_view delimiter) {
  const auto pos = combined.find(delimiter);
  if (pos != std::string_view::npos) {
    m_title = std::string(combined.substr(0, pos));
    m_subtitle = std::string(combined.substr(pos + delimiter.length()));
  } else {
    m_title = std::string(combined);
    m_subtitle.clear();
  }
}

float UIFloatingCallout::distanceAlpha(float playerDistance, float maxRange,
                                       float multiplier) noexcept {
  if (maxRange <= 0.0f || playerDistance >= maxRange) {
    return 0.0f;
  }
  if (playerDistance <= 0.0f) {
    return std::clamp(multiplier, 0.0f, 1.0f);
  }
  // Proximity 1 at contact → 0 at maxRange
  float u = 1.0f - (playerDistance / maxRange);
  u = std::clamp(u, 0.0f, 1.0f);
  // Perlin smootherstep: soft ease-in at the far edge (no hard pop)
  u = u * u * u * (u * (u * 6.0f - 15.0f) + 10.0f);
  return std::clamp(u * multiplier, 0.0f, 1.0f);
}

bool UIFloatingCallout::isScreenAnchorVisible(const Vector2 &originScreen,
                                              float screenW, float screenH,
                                              float margin) noexcept {
  if (screenW <= 0.0f || screenH <= 0.0f) {
    return true;
  }
  return !(originScreen.x < -margin || originScreen.x > screenW + margin ||
           originScreen.y < -margin || originScreen.y > screenH + margin);
}

void UIFloatingCallout::setAlpha(float alpha) noexcept {
  m_alphaTarget = std::clamp(alpha, 0.0f, 1.0f);
  m_alpha = m_alphaTarget; // instant — open/close & overlays
}

void UIFloatingCallout::setAlphaTarget(float alpha) noexcept {
  m_alphaTarget = std::clamp(alpha, 0.0f, 1.0f);
  if (m_alphaSmoothRate <= 0.0f) {
    m_alpha = m_alphaTarget;
  }
}

void UIFloatingCallout::setAlphaSmoothRate(float ratePerSec) noexcept {
  m_alphaSmoothRate = std::max(0.0f, ratePerSec);
  if (m_alphaSmoothRate <= 0.0f) {
    m_alpha = m_alphaTarget;
  }
}

void UIFloatingCallout::setDistanceFade(float playerDistance, float maxRange,
                                       float multiplier) noexcept {
  m_alphaTarget = distanceAlpha(playerDistance, maxRange, multiplier);
  if (m_alphaSmoothRate <= 0.0f) {
    m_alpha = m_alphaTarget;
  }
}

void UIFloatingCallout::applyNameplateStyle() noexcept {
  m_armLength = 26.0f;
  m_shelfExtension = 12.0f;
  m_boxWidth = 96.0f;
  m_singleRowHeight = 22.0f;
  m_dualRowHeight = 22.0f;
  m_titleScale = 8.5f;
  m_subtitleScale = 7.0f;
  m_letterSpacing = 1.20f;
  m_lineThickness = 1.15f;
  m_anchorRadius = 2.6f;
  m_perimeterRadius = 14.0f;
  m_autoWidth = true;
  m_autoFlip = true;
  m_drawAnchorDot = true;
  m_drawBackground = true;
  m_glow = false;
  m_armDirection = ArmDirection::TopRight;
  // Soft full-range distance response; temporal smooth is per-instance (Scene3D).
  setAlphaSmoothRate(0.0f);
  setSubtitleCStr("");
  setSubtitleAlpha(0.0f);
}

void UIFloatingCallout::setTheme(Theme theme) noexcept {
  m_theme = theme;
  switch (theme) {
  case Theme::Cyan:
    // Cyan HUD theme matching prompt specification
    m_baseLineColor = Color(51, 230, 255, 217);     // 0.2f, 0.9f, 1.0f, 0.85f
    m_baseAccentColor = Color(76, 255, 255, 255);    // 0.3f, 1.0f, 1.0f, 1.0f
    m_baseSubtitleColor = Color(153, 204, 230, 178); // 0.6f, 0.8f, 0.9f, 0.7f
    m_baseBackgroundColor = Color(6, 12, 20, 190);
    break;

  case Theme::Amber:
    // Salvage / cargo / caution theme
    m_baseLineColor = Color(245, 185, 45, 220);
    m_baseAccentColor = Color(255, 215, 80, 255);
    m_baseSubtitleColor = Color(230, 190, 120, 180);
    m_baseBackgroundColor = Color(20, 14, 6, 190);
    break;

  case Theme::Red:
    // Hostile target lock / threat alert theme
    m_baseLineColor = Color(255, 55, 50, 220);
    m_baseAccentColor = Color(255, 95, 90, 255);
    m_baseSubtitleColor = Color(240, 160, 160, 180);
    m_baseBackgroundColor = Color(24, 6, 6, 190);
    break;

  case Theme::Green:
    // Friendly / transit / waypoint / comm theme
    m_baseLineColor = Color(50, 230, 120, 220);
    m_baseAccentColor = Color(90, 255, 150, 255);
    m_baseSubtitleColor = Color(140, 220, 170, 180);
    m_baseBackgroundColor = Color(6, 20, 12, 190);
    break;

  case Theme::Custom:
    break;
  }
}

void UIFloatingCallout::setColors(Color line, Color accent, Color subtitle,
                                  Color bg) noexcept {
  m_baseLineColor = line;
  m_baseAccentColor = accent;
  m_baseSubtitleColor = subtitle;
  m_baseBackgroundColor = bg;
  m_theme = Theme::Custom;
}

void UIFloatingCallout::update(Input &/*input*/, float dt) {
  update(dt);
}

void UIFloatingCallout::update(float dt) {
  m_pulseTimer += dt;
  if (m_pulseTimer > 1000.0f) {
    m_pulseTimer = 0.0f;
  }
  if (m_alphaSmoothRate > 0.0f && dt > 0.0f) {
    const float t = 1.0f - std::exp(-m_alphaSmoothRate * dt);
    m_alpha += (m_alphaTarget - m_alpha) * t;
    if (std::fabs(m_alpha - m_alphaTarget) < 0.0005f) {
      m_alpha = m_alphaTarget;
    }
  }
}

void UIFloatingCallout::draw(VectorBatch &batch, const Camera2D &camera,
                            float screenW, float screenH) {
  if (m_alpha <= 0.001f) {
    return;
  }
  const Vector2 originScreen = camera.worldToScreen(m_worldAnchor, screenW, screenH);
  draw(batch, originScreen, screenW, screenH);
}

void UIFloatingCallout::draw(VectorBatch &batch, const Vector2 &originScreen,
                            float screenW, float screenH) {
  if (m_alpha <= 0.001f) {
    return;
  }

  if (!isScreenAnchorVisible(originScreen, screenW, screenH, 300.0f)) {
    return;
  }

  const bool hasSubtitle = (!m_subtitle.empty() && m_subtitleAlpha > 0.001f);
  const float expansionT = hasSubtitle ? m_subtitleAlpha : 0.0f;
  const int bodyLines = hasSubtitle ? subtitleLineCount(m_subtitle) : 0;
  // Single-line dual-row uses m_dualRowHeight; extra '\n' rows grow the box.
  constexpr float kBodyTopY = 28.0f;
  constexpr float kBottomPad = 10.0f;
  const float lineStep = m_subtitleScale * 1.45f;
  const float multiLineHeight =
      (bodyLines <= 1)
          ? m_dualRowHeight
          : (kBodyTopY + (static_cast<float>(bodyLines - 1) * lineStep) +
             m_subtitleScale + kBottomPad);
  const float expandedHeight =
      (bodyLines > 1) ? multiLineHeight : m_dualRowHeight;
  const float effectiveHeight =
      std::lerp(m_singleRowHeight, expandedHeight, expansionT);

  // Auto-width expansion to ensure text fits without clipping
  float effectiveWidth = m_boxWidth;
  if (m_autoWidth) {
    const float tW = batch.getTextWidth(m_title, m_titleScale, m_letterSpacing);
    const float sW = (expansionT > 0.75f)
                         ? batch.getTextWidth(m_subtitle, m_subtitleScale, m_letterSpacing)
                         : 0.0f;
    const float maxTextW = std::max(tW, sW);
    if (maxTextW + 20.0f > effectiveWidth) {
      effectiveWidth = maxTextW + 20.0f;
    }
  }

  // Direction determination with edge auto-flip
  float dirX = 1.0f;
  float dirY = -1.0f; // -Y is up in screen space
  switch (m_armDirection) {
  case ArmDirection::TopRight:
    dirX = 1.0f; dirY = -1.0f; break;
  case ArmDirection::TopLeft:
    dirX = -1.0f; dirY = -1.0f; break;
  case ArmDirection::BottomRight:
    dirX = 1.0f; dirY = 1.0f; break;
  case ArmDirection::BottomLeft:
    dirX = -1.0f; dirY = 1.0f; break;
  }

  constexpr float kDiag = 0.70710678f;

  if (m_autoFlip && screenW > 0.0f && screenH > 0.0f) {
    const float testRight = originScreen.x + (m_perimeterRadius + m_armLength) * kDiag + m_shelfExtension + effectiveWidth;
    const float testLeft = originScreen.x - (m_perimeterRadius + m_armLength) * kDiag - m_shelfExtension - effectiveWidth;
    if (dirX > 0.0f && testRight > screenW - 10.0f) {
      dirX = -1.0f;
    } else if (dirX < 0.0f && testLeft < 10.0f) {
      dirX = 1.0f;
    }

    const float testTop = originScreen.y - (m_perimeterRadius + m_armLength) * kDiag - effectiveHeight;
    const float testBottom = originScreen.y + (m_perimeterRadius + m_armLength) * kDiag + effectiveHeight;
    if (dirY < 0.0f && testTop < 10.0f) {
      dirY = 1.0f;
    } else if (dirY > 0.0f && testBottom > screenH - 10.0f) {
      dirY = -1.0f;
    }
  }

  // Leader line starts at the perimeter of the body and angles outward
  const Vector2 armDir(dirX * kDiag, dirY * kDiag);
  const Vector2 leaderStart = originScreen + armDir * m_perimeterRadius;
  const Vector2 elbowScreen = leaderStart + armDir * m_armLength;

  Vector2 boxTopLeft;
  if (dirX > 0.0f) {
    boxTopLeft.x = elbowScreen.x + m_shelfExtension;
  } else {
    boxTopLeft.x = elbowScreen.x - m_shelfExtension - effectiveWidth;
  }

  if (dirY < 0.0f) {
    boxTopLeft.y = elbowScreen.y - effectiveHeight;
  } else {
    boxTopLeft.y = elbowScreen.y;
  }

  const Vector2 boxBottomRight(boxTopLeft.x + effectiveWidth, boxTopLeft.y + effectiveHeight);

  // Dynamic alpha-blended theme colors
  const Color lineCol(m_baseLineColor.r, m_baseLineColor.g, m_baseLineColor.b,
                      static_cast<uint8_t>(m_baseLineColor.a * m_alpha));
  const Color accentCol(m_baseAccentColor.r, m_baseAccentColor.g, m_baseAccentColor.b,
                        static_cast<uint8_t>(m_baseAccentColor.a * m_alpha));
  const Color subCol(m_baseSubtitleColor.r, m_baseSubtitleColor.g, m_baseSubtitleColor.b,
                     static_cast<uint8_t>(m_baseSubtitleColor.a * m_alpha));
  const Color bgCol(m_baseBackgroundColor.r, m_baseBackgroundColor.g, m_baseBackgroundColor.b,
                    static_cast<uint8_t>(m_baseBackgroundColor.a * m_alpha));

  // 1. Anchor indicator on perimeter
  if (m_drawAnchorDot) {
    batch.drawCircle(leaderStart, m_anchorRadius, m_lineThickness, accentCol);
    batch.fillCircle(leaderStart, m_anchorRadius * 0.5f, accentCol);
  }

  // 2. Angled leader line from perimeter to elbow
  batch.drawLine(leaderStart, elbowScreen, m_lineThickness, lineCol);

  // 3. Horizontal shelf line supporting the box base
  if (dirX > 0.0f) {
    batch.drawLine(elbowScreen, Vector2(boxBottomRight.x, elbowScreen.y),
                   m_lineThickness, lineCol);
  } else {
    batch.drawLine(elbowScreen, Vector2(boxTopLeft.x, elbowScreen.y),
                   m_lineThickness, lineCol);
  }

  // 4. CAD background & frame
  if (m_drawBackground) {
    batch.fillRect(boxTopLeft, boxBottomRight, bgCol);
  }
  batch.drawRect(boxTopLeft, boxBottomRight, m_lineThickness, lineCol);

  // Cyber corner accents for high-tech CAD aesthetic
  constexpr float cLen = 4.0f;
  batch.drawLine(boxTopLeft, Vector2(boxTopLeft.x + cLen, boxTopLeft.y), m_lineThickness, accentCol);
  batch.drawLine(boxTopLeft, Vector2(boxTopLeft.x, boxTopLeft.y + cLen), m_lineThickness, accentCol);
  batch.drawLine(Vector2(boxBottomRight.x - cLen, boxTopLeft.y), Vector2(boxBottomRight.x, boxTopLeft.y), m_lineThickness, accentCol);
  batch.drawLine(Vector2(boxBottomRight.x, boxTopLeft.y), Vector2(boxBottomRight.x, boxTopLeft.y + cLen), m_lineThickness, accentCol);
  batch.drawLine(Vector2(boxTopLeft.x, boxBottomRight.y - cLen), Vector2(boxTopLeft.x, boxBottomRight.y), m_lineThickness, accentCol);
  batch.drawLine(Vector2(boxTopLeft.x, boxBottomRight.y), Vector2(boxTopLeft.x + cLen, boxBottomRight.y), m_lineThickness, accentCol);
  batch.drawLine(Vector2(boxBottomRight.x - cLen, boxBottomRight.y), boxBottomRight, m_lineThickness, accentCol);
  batch.drawLine(Vector2(boxBottomRight.x, boxBottomRight.y - cLen), boxBottomRight, m_lineThickness, accentCol);

  // 5. Vector Texts
  constexpr float kPadX = 10.0f;
  if (expansionT <= 0.001f) {
    const float textY = boxTopLeft.y + (effectiveHeight - m_titleScale) * 0.5f;
    batch.drawVectorText(m_title, Vector2(boxTopLeft.x + kPadX, textY),
                         m_titleScale, accentCol, m_letterSpacing, m_glow);
  } else {
    // Row 1: Body name glides smoothly from center to top line
    const float y0 = (m_singleRowHeight - m_titleScale) * 0.5f;
    const float y1 = 11.0f;
    const float titleY = boxTopLeft.y + std::lerp(y0, y1, expansionT);
    batch.drawVectorText(m_title,
                         Vector2(boxTopLeft.x + kPadX, titleY),
                         m_titleScale, accentCol, m_letterSpacing, m_glow);

    // Row 2: DOCK action prompt fades in only when the frame expansion is almost complete (> 0.75f)
    if (expansionT > 0.75f) {
      const float textAlpha = (expansionT - 0.75f) / 0.25f; // 0.0f -> 1.0f
      Color promptColor = m_baseSubtitleColor;
      promptColor.a = static_cast<uint8_t>(m_baseSubtitleColor.a * m_alpha * textAlpha);

      batch.drawVectorText(m_subtitle,
                           Vector2(boxTopLeft.x + kPadX, boxTopLeft.y + 28.0f),
                           m_subtitleScale, promptColor, m_letterSpacing,
                           /*glow=*/(promptColor.a > 10));
    }
  }
}

// --- Standalone Helper Functions ---

void renderFloatingCallout(VectorBatch &batch, const Camera2D &camera,
                           float screenW, float screenH,
                           const Vector2 &worldAnchor,
                           const std::string &title,
                           const std::string &subtitle,
                           float playerDistance, float maxRange,
                           UIFloatingCallout::Theme theme) {
  if (playerDistance > maxRange) {
    return;
  }
  UIFloatingCallout callout(title, subtitle);
  callout.setTheme(theme);
  callout.setAnchorWorldPos(worldAnchor);
  callout.setDistanceFade(playerDistance, maxRange);
  callout.draw(batch, camera, screenW, screenH);
}

void drawAnchoredNameplate(VectorBatch &batch, UIFloatingCallout &callout,
                           const Vector2 &screenOrigin, float screenW,
                           float screenH, const char *name, float playerDistance,
                           float maxRange, UIFloatingCallout::Theme theme) {
  if (!name || name[0] == '\0') {
    return;
  }
  if (!UIFloatingCallout::isScreenAnchorVisible(screenOrigin, screenW, screenH)) {
    return;
  }
  callout.applyNameplateStyle();
  callout.setTheme(theme);
  callout.setTitleCStr(name);
  // multiplier 1.0 → soft full-range fade (no sudden full-opaque pop at mid-range)
  callout.setDistanceFade(playerDistance, maxRange, 1.0f);
  if (callout.alpha() <= 0.001f) {
    return;
  }
  callout.draw(batch, screenOrigin, screenW, screenH);
}

void renderFloatingDockPrompt(VectorBatch &batch, const Camera2D &camera,
                              float screenW, float screenH,
                              const Vector2 &stationWorldPos,
                              const std::string &stationName,
                              float playerDistance, float maxDockRange) {
  renderFloatingCallout(batch, camera, screenW, screenH, stationWorldPos,
                        "[F] / [A]  DOCK FACILITY", stationName,
                        playerDistance, maxDockRange,
                        UIFloatingCallout::Theme::Cyan);
}

} // namespace thengine::ui
