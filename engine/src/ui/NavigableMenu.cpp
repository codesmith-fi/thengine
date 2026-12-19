#include "thengine/ui/NavigableMenu.h"
#include "thengine/Input.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIVectorFrame.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string_view>
#include <utility>

namespace thengine::ui {
namespace {

constexpr float kDefaultStickDeadzone = 0.55f;
constexpr float kDefaultStickCooldown = 0.22f;
constexpr float kDefaultItemHeight = 34.0f;
constexpr float kDefaultTextScale = 13.0f;
constexpr float kDefaultLetterSpacing = 1.35f;
constexpr float kScrollIndicatorH = 16.0f;
constexpr float kScrollbarW = 6.0f;
constexpr float kScrollbarPad = 4.0f;
constexpr float kMinThumbH = 14.0f;

constexpr float kDefaultDialogWidth = 720.0f;
/** Left list column — wide enough for common mission titles (e.g. BOUNTY: PIRATES). */
constexpr float kDefaultListColW = 328.0f;
constexpr float kDefaultDetailColW = 352.0f;
constexpr float kDialogPadX = 18.0f;
constexpr float kDialogPadY = 16.0f;
constexpr float kDialogHeaderH = 44.0f;
/** Minimum reserved footer band (single short line). */
constexpr float kDialogFooterMinH = 36.0f;
/** Extra clearance so footer glyphs clear bottom chamfer / corner brackets. */
constexpr float kDialogFooterBottomClearance = 8.0f;
constexpr float kColumnGap = 14.0f;
constexpr float kDetailPad = 12.0f;
/** Near-opaque panel fill — blocks stars/planets/grid behind menu text. */
const Color kDialogPanelFill(4, 8, 14, 245);
/** Slightly darker fill for TwoColumnDialog mission-briefing sub-panel. */
const Color kDialogDetailFill(2, 4, 8, 252);
constexpr float kStatusScaleFactor = 0.72f;
constexpr float kDetailBodyScaleFactor = 0.78f;
constexpr float kDetailTagScaleFactor = 0.55f;
/** Fixed TwoColumnDialog detail reservation — not driven by selected text. */
constexpr float kReservedDetailMinH = 200.0f;
constexpr float kListTextPadX = 8.0f;
/** Gap between selection caret ">" and label text inside the highlight bar. */
constexpr float kSelectorLabelGap = 5.0f;
constexpr std::string_view kSelectorCaret = ">";

constexpr float kChamferPx = 10.0f;
constexpr float kOuterGlowPx = 1.5f;
constexpr float kOuterBorderThickness = 2.0f;
constexpr float kInnerBorderThickness = 1.75f;
constexpr float kBracketSize = 7.0f;
constexpr float kBracketThickness = 2.0f;

constexpr const char *kDefaultFooter =
    "[ARROWS/STICK] NAVIGATE   [A/ENTER] SELECT   [B/ESC] BACK";
constexpr const char *kBriefingTag = "/// MISSION BRIEFING";

Color withAlpha(Color c, uint8_t a) {
  return Color(c.r, c.g, c.b, a);
}

Color scaleAlpha(Color c, float factor) {
  const float f = std::clamp(factor, 0.0f, 1.0f);
  return withAlpha(
      c, static_cast<uint8_t>(std::clamp(static_cast<float>(c.a) * f, 0.0f,
                                         255.0f)));
}

/** Longest line width; mirrors VectorBatch::getTextWidth (incl. newline handling). */
float measureLabelWidth(std::string_view text, float scale,
                        float letterSpacing) noexcept {
  float width = 0.0f;
  float lineW = 0.0f;
  for (char c : text) {
    if (c == '\n') {
      width = std::max(width, lineW);
      lineW = 0.0f;
      continue;
    }
    lineW += scale * letterSpacing;
  }
  return std::max(width, lineW);
}

int countLines(std::string_view text) noexcept {
  int n = 1;
  for (char c : text) {
    if (c == '\n') {
      ++n;
    }
  }
  return n;
}

/** Split on explicit newlines (keeps empty segments only if alone). */
std::vector<std::string> splitExplicitLines(std::string_view text) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(std::move(cur));
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  lines.push_back(std::move(cur));
  return lines;
}

/**
 * Split control-hint groups separated by 3+ spaces
 * (e.g. "[A/ENTER] SELECT   [B/ESC] BACK").
 */
std::vector<std::string> splitControlGroups(std::string_view text) {
  std::vector<std::string> groups;
  size_t start = 0;
  const size_t n = text.size();
  while (start < n) {
    while (start < n && text[start] == ' ') {
      ++start;
    }
    if (start >= n) {
      break;
    }
    size_t i = start;
    size_t groupEnd = n;
    while (i < n) {
      if (text[i] != ' ') {
        ++i;
        continue;
      }
      size_t j = i;
      while (j < n && text[j] == ' ') {
        ++j;
      }
      if (j - i >= 3) {
        groupEnd = i;
        i = j;
        break;
      }
      i = j;
    }
    std::string_view part = text.substr(start, groupEnd - start);
    while (!part.empty() && part.back() == ' ') {
      part.remove_suffix(1);
    }
    if (!part.empty()) {
      groups.emplace_back(part);
    }
    start = (groupEnd < n) ? i : n;
  }
  return groups;
}

/**
 * Footer layout: honor explicit newlines; otherwise keep one line when it fits,
 * else pack control groups (split on 3+ spaces) into as few lines as fit
 * maxWidth. Falls back to word-wrap when a single group is still too wide.
 */
std::vector<std::string> layoutFooterLines(std::string_view text, float maxWidth,
                                           float scale, float letterSpacing) {
  std::vector<std::string> out;
  if (text.empty()) {
    return out;
  }
  const auto paragraphs = splitExplicitLines(text);
  for (const auto &para : paragraphs) {
    if (para.empty()) {
      continue;
    }
    if (measureLabelWidth(para, scale, letterSpacing) <= maxWidth) {
      out.push_back(para);
      continue;
    }
    const auto groups = splitControlGroups(para);
    if (groups.size() <= 1) {
      for (auto &ln :
           NavigableMenu::wrapText(para, maxWidth, scale, letterSpacing)) {
        out.push_back(std::move(ln));
      }
      continue;
    }
    // Prefer: line1 = navigate group, line2 = select + back/launch.
    // Start packing from group 1 after placing group 0 alone when needed.
    const float sepW = measureLabelWidth("   ", scale, letterSpacing);
    size_t startIdx = 0;
    if (groups.size() >= 2) {
      const float g0 = measureLabelWidth(groups[0], scale, letterSpacing);
      if (g0 <= maxWidth) {
        out.push_back(groups[0]);
        startIdx = 1;
      }
    }
    std::string line = groups[startIdx];
    float lineW = measureLabelWidth(line, scale, letterSpacing);
    for (size_t i = startIdx + 1; i < groups.size(); ++i) {
      const float gW = measureLabelWidth(groups[i], scale, letterSpacing);
      if (lineW + sepW + gW <= maxWidth) {
        line += "   ";
        line += groups[i];
        lineW += sepW + gW;
      } else {
        out.push_back(std::move(line));
        line = groups[i];
        lineW = gW;
      }
    }
    out.push_back(std::move(line));
  }
  if (out.empty()) {
    out.emplace_back(std::string(text));
  }
  return out;
}

float rowSlotHeight(float itemHeight, float textScale, std::string_view label,
                    std::string_view status, bool twoCol) noexcept {
  if (!twoCol) {
    if (!status.empty()) {
      const float statusScale = textScale * kStatusScaleFactor;
      return std::max(itemHeight, textScale + statusScale * 1.35f + 14.0f);
    }
    const int lines = countLines(label);
    if (lines <= 1) {
      return itemHeight;
    }
    const float lineStep = textScale * 1.45f;
    const float textDepth = textScale * 1.2f;
    const float contentH =
        static_cast<float>(lines - 1) * lineStep + textDepth;
    return std::max(itemHeight, contentH);
  }
  float h = itemHeight;
  if (!status.empty()) {
    const float statusScale = textScale * kStatusScaleFactor;
    h += statusScale * 1.25f + 4.0f;
  }
  return h;
}

/** Truncate to maxWidth with "..." so list text cannot bleed into the detail pane.
 * Prefer a word boundary when enough of the label remains visible. */
std::string ellipsizeToWidth(std::string_view text, float maxWidth, float scale,
                             float letterSpacing) {
  if (maxWidth <= 0.0f || text.empty()) {
    return std::string(text);
  }
  if (measureLabelWidth(text, scale, letterSpacing) <= maxWidth) {
    return std::string(text);
  }
  constexpr std::string_view kEllipsis = "...";
  const float ellipsisW =
      measureLabelWidth(kEllipsis, scale, letterSpacing);
  if (ellipsisW >= maxWidth) {
    return std::string(kEllipsis);
  }
  const float budget = maxWidth - ellipsisW;
  std::string out;
  out.reserve(text.size());
  float w = 0.0f;
  for (char c : text) {
    if (c == '\n') {
      break;
    }
    const float advance = scale * letterSpacing;
    if (w + advance > budget) {
      break;
    }
    out.push_back(c);
    w += advance;
  }
  // Prefer cutting on a space so we get "PIRATE..." not "PIRATE ERADICA...".
  const std::size_t lastSpace = out.find_last_of(' ');
  if (lastSpace != std::string::npos && lastSpace + 1 >= 4 &&
      lastSpace + 1 <= out.size() * 3 / 4) {
    out.resize(lastSpace);
  }
  while (!out.empty() && out.back() == ' ') {
    out.pop_back();
  }
  out.append(kEllipsis);
  return out;
}

/** Width consumed by selection caret + breathing room before the label. */
float selectorPrefixWidth(float scale, float letterSpacing) noexcept {
  return measureLabelWidth(kSelectorCaret, scale, letterSpacing) +
         kSelectorLabelGap;
}

struct Rect {
  float x = 0.0f;
  float y = 0.0f;
  float w = 0.0f;
  float h = 0.0f;

  [[nodiscard]] bool contains(float px, float py) const noexcept {
    return px >= x && py >= y && px < x + w && py < y + h;
  }
};

void drawChevron(VectorBatch &batch, float cx, float cy, float size, bool up,
                 Color color, bool glow) {
  const float half = size * 0.5f;
  const float tipY = up ? (cy - half * 0.55f) : (cy + half * 0.55f);
  const float baseY = up ? (cy + half * 0.35f) : (cy - half * 0.35f);
  const Vector2 tip(cx, tipY);
  const Vector2 left(cx - half, baseY);
  const Vector2 right(cx + half, baseY);
  if (glow) {
    batch.drawLine(tip, left, 3.2f, withAlpha(color, 90));
    batch.drawLine(tip, right, 3.2f, withAlpha(color, 90));
    batch.drawLine(tip, left, 1.4f, color);
    batch.drawLine(tip, right, 1.4f, color);
  } else {
    batch.drawLine(tip, left, 1.2f, color);
    batch.drawLine(tip, right, 1.2f, color);
  }
}

void drawChamferFrame(VectorBatch &batch, float x0, float y0, float x1,
                      float y1, Color fill, Color border, float pulse) {
  const float w = x1 - x0;
  const float h = y1 - y0;
  const float C = std::min(kChamferPx, std::min(w, h) * 0.25f);

  UIVectorFrame frame{};
  frame.x = x0;
  frame.y = y0;
  frame.w = w;
  frame.h = h;
  frame.chamfer = kChamferPx;
  frame.borderThickness = kInnerBorderThickness;
  frame.outerGlowPx = kOuterGlowPx;
  frame.outerGlowThickness = kOuterBorderThickness;
  frame.outerGlowColor = scaleAlpha(border, 0.25f * pulse);
  frame.bracketSize = kBracketSize;
  frame.bracketThickness = kBracketThickness;
  frame.bracketInset = std::max(4.0f, C * 0.55f + 3.0f);
  frame.drawBrackets = true;
  frame.fill = fill;
  frame.border = scaleAlpha(border, pulse);
  frame.bracket = scaleAlpha(Color(210, 248, 255, 255), 0.85f * pulse);
  frame.draw(batch);
}

void drawSeparator(VectorBatch &batch, float x0, float x1, float y,
                   Color color) {
  batch.drawLine(Vector2(x0, y), Vector2(x1, y), 1.2f, color);
}

} // namespace

struct NavigableMenu::Impl {
  struct ItemHit {
    Rect rect;
    Rect leftArrowRect;
    Rect rightArrowRect;
    bool hasArrowHits = false;
    int index = 0;
  };

  std::vector<MenuItem> items;
  int selected = 0;
  int gamepadIndex = 0;

  float stickDeadzone = kDefaultStickDeadzone;
  float stickCooldownSec = kDefaultStickCooldown;
  float stickCooldownRemain = 0.0f;

  bool confirm = false;
  bool cancel = false;
  bool left = false;
  bool right = false;
  bool selectionChanged = false;

  SoundCallback navigateSound;
  SoundCallback confirmSound;
  SoundCallback cancelSound;

  float itemHeight = kDefaultItemHeight;
  float textScale = kDefaultTextScale;
  float letterSpacing = kDefaultLetterSpacing;
  bool centerAligned = true;
  bool showSelectorPrefix = false;
  bool showSelectionBar = false;
  float blinkPhase = 0.0f;

  int maxVisibleItems = 0; // 0 = uncapped
  int scrollOffset = 0;
  float layoutWidth = 0.0f;

  NavigableMenuChrome chrome = NavigableMenuChrome::None;
  std::string headerText;
  std::string footerText;
  float dialogWidth = kDefaultDialogWidth;
  float listColumnWidth = kDefaultListColW;
  float detailColumnWidth = kDefaultDetailColW;

  Color selectedColor{160, 255, 220, 255};
  Color dimColor{140, 170, 190, 200};
  Color disabledColor{90, 100, 110, 140};
  Color accentColor{80, 230, 255, 230};
  Color rewardColor{255, 200, 110, 240};
  Color borderColor{80, 230, 255, 200};

  // Cached from last draw() for mouse hit-tests / scrollbar drag.
  mutable std::vector<ItemHit> itemHits;
  mutable Rect listBounds{};
  mutable Rect trackRect{};
  mutable Rect thumbRect{};
  mutable bool hasScrollChrome = false;

  bool draggingScrollbar = false;
  float dragGrabOffsetY = 0.0f; // mouseY - thumb.y at drag start

  // Hover only reapplies when the cursor moves — parked mouse must not
  // override keyboard / gamepad selection every frame.
  bool haveLastMouse = false;
  float lastMouseX = 0.0f;
  float lastMouseY = 0.0f;

  void markSelectionChanged() {
    selectionChanged = true;
    if (navigateSound) {
      navigateSound();
    }
  }

  [[nodiscard]] bool anyEnabled() const noexcept {
    for (const auto &it : items) {
      if (it.enabled) {
        return true;
      }
    }
    return false;
  }

  void clampSelection(bool preferEnabled) {
    const int n = static_cast<int>(items.size());
    if (n <= 0) {
      selected = 0;
      return;
    }
    selected = std::clamp(selected, 0, n - 1);
    if (!preferEnabled || !anyEnabled()) {
      return;
    }
    if (items[static_cast<size_t>(selected)].enabled) {
      return;
    }
    for (int i = 0; i < n; ++i) {
      const int idx = (selected + i) % n;
      if (items[static_cast<size_t>(idx)].enabled) {
        selected = idx;
        return;
      }
    }
  }

  [[nodiscard]] int visibleCountValue() const noexcept {
    const int n = static_cast<int>(items.size());
    if (n <= 0) {
      return 0;
    }
    if (maxVisibleItems <= 0) {
      return n;
    }
    return std::min(maxVisibleItems, n);
  }

  [[nodiscard]] bool scrollable() const noexcept {
    return maxVisibleItems > 0 &&
           static_cast<int>(items.size()) > maxVisibleItems;
  }

  [[nodiscard]] int maxScroll() const noexcept {
    const int n = static_cast<int>(items.size());
    const int vis = visibleCountValue();
    return std::max(0, n - vis);
  }

  void clampScroll() noexcept {
    scrollOffset = std::clamp(scrollOffset, 0, maxScroll());
  }

  void ensureVisible() noexcept {
    if (!scrollable()) {
      scrollOffset = 0;
      return;
    }
    const int vis = visibleCountValue();
    if (selected < scrollOffset) {
      scrollOffset = selected;
    } else if (selected >= scrollOffset + vis) {
      scrollOffset = selected - vis + 1;
    }
    clampScroll();
  }

  void moveBy(int delta) {
    const int n = static_cast<int>(items.size());
    if (n <= 0 || delta == 0) {
      return;
    }
    const int start = selected;
    const bool skipDisabled = anyEnabled();
    int steps = 0;
    do {
      selected = (selected + delta % n + n) % n;
      ++steps;
      if (!skipDisabled || items[static_cast<size_t>(selected)].enabled) {
        if (selected != start) {
          markSelectionChanged();
          ensureVisible();
        }
        return;
      }
    } while (steps < n);
    selected = start;
  }

  void setScroll(int offset) noexcept {
    scrollOffset = offset;
    clampScroll();
  }

  /** Map a Y within the track to a scrollOffset (thumb-centered). */
  void scrollFromTrackY(float mouseY) noexcept {
    if (!scrollable() || trackRect.h <= 1.0f) {
      return;
    }
    const int vis = visibleCountValue();
    const int n = static_cast<int>(items.size());
    const float thumbH =
        std::max(kMinThumbH, trackRect.h * static_cast<float>(vis) /
                                 static_cast<float>(n));
    const float travel = std::max(1.0f, trackRect.h - thumbH);
    float rel = mouseY - trackRect.y - dragGrabOffsetY;
    rel = std::clamp(rel, 0.0f, travel);
    const float t = rel / travel;
    setScroll(static_cast<int>(std::round(t * static_cast<float>(maxScroll()))));
  }

  void fireConfirm() {
    confirm = true;
    if (confirmSound) {
      confirmSound();
    }
  }

  [[nodiscard]] float rowWidth(float fallback) const noexcept {
    if (layoutWidth > 1.0f) {
      return layoutWidth;
    }
    return std::max(fallback, 120.0f);
  }

  [[nodiscard]] float rowOriginX(float menuX, float width) const noexcept {
    return centerAligned ? (menuX - width * 0.5f) : menuX;
  }

  [[nodiscard]] bool usesChrome() const noexcept {
    return chrome != NavigableMenuChrome::None;
  }

  [[nodiscard]] bool usesTwoColumn() const noexcept {
    return chrome == NavigableMenuChrome::TwoColumnDialog;
  }

  [[nodiscard]] const std::string &resolvedFooter() const noexcept {
    static const std::string kDefault(kDefaultFooter);
    return footerText.empty() ? kDefault : footerText;
  }

  [[nodiscard]] float footerTextScale() const noexcept {
    return textScale * 0.72f;
  }

  [[nodiscard]] float footerContentWidth() const noexcept {
    return std::max(40.0f, dialogWidth - kDialogPadX * 2.0f);
  }

  mutable std::vector<std::string> cachedFooterLines;
  mutable std::string cachedFooterSource;
  mutable float cachedFooterW = -1.0f;
  mutable float cachedFooterScale = -1.0f;
  mutable float cachedFooterSpacing = -1.0f;

  mutable std::vector<std::string> cachedDetailLines;
  mutable std::string cachedDetailSource;
  mutable float cachedDetailW = -1.0f;
  mutable float cachedDetailScale = -1.0f;
  mutable float cachedDetailSpacing = -1.0f;

  mutable std::string scratchLine;

  /** Wrapped / split footer lines that fit inside the dialog content width (cached). */
  [[nodiscard]] const std::vector<std::string> &footerLines() const {
    const std::string &src = resolvedFooter();
    const float w = footerContentWidth();
    const float sc = footerTextScale();
    if (cachedFooterW != w || cachedFooterScale != sc ||
        cachedFooterSpacing != letterSpacing || cachedFooterSource != src) {
      cachedFooterLines = layoutFooterLines(src, w, sc, letterSpacing);
      cachedFooterSource = src;
      cachedFooterW = w;
      cachedFooterScale = sc;
      cachedFooterSpacing = letterSpacing;
    }
    return cachedFooterLines;
  }

  [[nodiscard]] const std::vector<std::string> &detailLines(
      const std::string &desc, float wrapW, float bodyScale) const {
    if (cachedDetailW != wrapW || cachedDetailScale != bodyScale ||
        cachedDetailSpacing != letterSpacing || cachedDetailSource != desc) {
      cachedDetailLines =
          NavigableMenu::wrapText(desc, wrapW, bodyScale, letterSpacing);
      cachedDetailSource = desc;
      cachedDetailW = wrapW;
      cachedDetailScale = bodyScale;
      cachedDetailSpacing = letterSpacing;
    }
    return cachedDetailLines;
  }

  [[nodiscard]] float footerBlockHeight() const noexcept {
    if (!usesChrome()) {
      return 0.0f;
    }
    const auto &lines = footerLines();
    const int n = std::max(1, static_cast<int>(lines.size()));
    const float scale = footerTextScale();
    const float lineStep = scale * 1.45f;
    // Glyph depth of last line + inter-line steps + clearance above bottom pad.
    const float content =
        scale * 1.15f +
        static_cast<float>(n - 1) * lineStep + kDialogFooterBottomClearance;
    return std::max(kDialogFooterMinH, content + 10.0f);
  }

  [[nodiscard]] float listContentHeight() const noexcept {
    const int vis = visibleCountValue();
    if (vis <= 0) {
      return 0.0f;
    }
    const int n = static_cast<int>(items.size());
    const int first = scrollOffset;
    const bool twoCol = usesTwoColumn();
    float h = 0.0f;
    for (int i = 0; i < vis; ++i) {
      const int idx = first + i;
      if (idx < 0 || idx >= n) {
        break;
      }
      const auto &it = items[static_cast<size_t>(idx)];
      h += rowSlotHeight(itemHeight, textScale, it.label, it.status, twoCol);
    }
    if (scrollable()) {
      h += kScrollIndicatorH * 2.0f;
    }
    return h;
  }

  /**
   * Fixed detail-pane reservation for TwoColumnDialog. Intentionally ignores
   * selected-item text length so navigating rows does not resize the chrome.
   */
  [[nodiscard]] float reservedDetailHeight() const noexcept {
    if (!usesTwoColumn()) {
      return 0.0f;
    }
    return kReservedDetailMinH;
  }

  [[nodiscard]] float headerBlockHeight() const noexcept {
    if (!usesChrome()) {
      return 0.0f;
    }
    if (headerText.empty()) {
      return kDialogHeaderH * 0.55f;
    }
    const int lines = countLines(headerText);
    const float scale = textScale * 0.95f;
    const float content =
        scale + static_cast<float>(std::max(0, lines - 1)) * (scale * 1.45f);
    return std::max(kDialogHeaderH, content + 20.0f);
  }

  [[nodiscard]] float computeDialogHeight() const noexcept {
    if (!usesChrome()) {
      return listContentHeight();
    }
    const float listH = listContentHeight();
    float bodyH = listH;
    if (usesTwoColumn()) {
      bodyH = std::max(listH, reservedDetailHeight());
    }
    return kDialogPadY * 2.0f + headerBlockHeight() + bodyH +
           footerBlockHeight();
  }
};

NavigableMenu::NavigableMenu() : m_impl(std::make_unique<Impl>()) {}

NavigableMenu::~NavigableMenu() = default;

void NavigableMenu::clearItems() {
  m_impl->items.clear();
  m_impl->selected = 0;
  m_impl->scrollOffset = 0;
  m_impl->itemHits.clear();
  m_impl->draggingScrollbar = false;
  m_impl->haveLastMouse = false;
}

void NavigableMenu::setItems(std::vector<MenuItem> items) {
  m_impl->items = std::move(items);
  m_impl->clampSelection(true);
  m_impl->ensureVisible();
}

void NavigableMenu::addItem(MenuItem item) {
  m_impl->items.push_back(std::move(item));
  m_impl->clampSelection(true);
  m_impl->ensureVisible();
}

void NavigableMenu::setItemEnabled(int index, bool enabled) {
  if (index < 0 || index >= static_cast<int>(m_impl->items.size())) {
    return;
  }
  m_impl->items[static_cast<size_t>(index)].enabled = enabled;
  m_impl->clampSelection(true);
  m_impl->ensureVisible();
}

void NavigableMenu::setItemLabel(int index, std::string label) {
  if (index < 0 || index >= static_cast<int>(m_impl->items.size())) {
    return;
  }
  m_impl->items[static_cast<size_t>(index)].label = std::move(label);
}

void NavigableMenu::setItemStatus(int index, std::string status) {
  if (index < 0 || index >= static_cast<int>(m_impl->items.size())) {
    return;
  }
  m_impl->items[static_cast<size_t>(index)].status = std::move(status);
}

void NavigableMenu::setItemDetail(int index, MenuItemDetail detail) {
  if (index < 0 || index >= static_cast<int>(m_impl->items.size())) {
    return;
  }
  m_impl->items[static_cast<size_t>(index)].detail = std::move(detail);
}

int NavigableMenu::itemCount() const noexcept {
  return static_cast<int>(m_impl->items.size());
}

const MenuItem &NavigableMenu::item(int index) const {
  return m_impl->items.at(static_cast<size_t>(index));
}

const std::vector<MenuItem> &NavigableMenu::items() const noexcept {
  return m_impl->items;
}

int NavigableMenu::selectedIndex() const noexcept { return m_impl->selected; }

void NavigableMenu::setSelectedIndex(int index) {
  const int prev = m_impl->selected;
  m_impl->selected = index;
  m_impl->clampSelection(true);
  if (m_impl->selected != prev) {
    m_impl->selectionChanged = true;
  }
  m_impl->ensureVisible();
}

int NavigableMenu::selectedId() const noexcept {
  if (m_impl->items.empty()) {
    return 0;
  }
  return m_impl->items[static_cast<size_t>(m_impl->selected)].id;
}

void NavigableMenu::moveSelection(int delta) { m_impl->moveBy(delta); }

void NavigableMenu::update(Input & /*input*/, float dt) {
  if (!shouldUpdate() || !m_focused) {
    m_impl->draggingScrollbar = false;
    return;
  }

  Impl &impl = *m_impl;
  if (impl.stickCooldownRemain > 0.0f) {
    impl.stickCooldownRemain =
        std::max(0.0f, impl.stickCooldownRemain - std::max(dt, 0.0f));
  }

  float mx = 0.0f;
  float my = 0.0f;
  Input::getMousePosition(&mx, &my);
  const bool lmbDown = Input::isMouseButtonPressed(MouseButton::Left);
  const bool lmbJust = Input::isMouseButtonJustPressed(MouseButton::Left);

  // --- Scrollbar drag (before row confirm so thumb clicks don't activate) ---
  if (impl.draggingScrollbar) {
    if (!lmbDown) {
      impl.draggingScrollbar = false;
    } else {
      impl.scrollFromTrackY(my);
    }
  } else if (impl.scrollable() && impl.hasScrollChrome && lmbJust) {
    if (impl.thumbRect.contains(mx, my) || impl.trackRect.contains(mx, my)) {
      impl.draggingScrollbar = true;
      if (impl.thumbRect.contains(mx, my)) {
        impl.dragGrabOffsetY = my - impl.thumbRect.y;
      } else {
        // Track click: jump thumb center under cursor, then drag.
        const int vis = impl.visibleCountValue();
        const int n = static_cast<int>(impl.items.size());
        const float thumbH =
            std::max(kMinThumbH, impl.trackRect.h * static_cast<float>(vis) /
                                     static_cast<float>(n));
        impl.dragGrabOffsetY = thumbH * 0.5f;
        impl.scrollFromTrackY(my);
      }
    }
  }

  // --- Mouse wheel over list ---
  const float wheel = Input::getMouseWheelDelta();
  if (!impl.draggingScrollbar && std::fabs(wheel) > 0.01f) {
    const bool overList = impl.listBounds.contains(mx, my);
    const bool overScroll = impl.trackRect.contains(mx, my);
    if (impl.scrollable() && (overList || overScroll)) {
      // Scroll the window; selection unchanged (keyboard/gamepad still move it).
      // SDL wheel.y: positive = scroll up / away from user → earlier items.
      const int steps = static_cast<int>(std::lround(wheel));
      if (steps != 0) {
        impl.setScroll(impl.scrollOffset - steps);
      }
    } else if (!impl.scrollable() && !impl.items.empty() && overList) {
      // Short lists (e.g. pause/settings with maxVisible ≥ itemCount): wheel
      // moves the highlight vertically instead of zooming the scene behind.
      const int steps = static_cast<int>(std::lround(wheel));
      if (steps != 0) {
        impl.moveBy(-steps);
      }
    }
  }

  // --- Hover selection + LMB confirm (skip while dragging scrollbar) ---
  constexpr float kMouseMoveEps = 0.5f;
  const bool mouseMoved =
      !impl.haveLastMouse ||
      std::fabs(mx - impl.lastMouseX) > kMouseMoveEps ||
      std::fabs(my - impl.lastMouseY) > kMouseMoveEps;
  impl.haveLastMouse = true;
  impl.lastMouseX = mx;
  impl.lastMouseY = my;

  const Impl::ItemHit *hoverHit = nullptr;
  for (const auto &hit : impl.itemHits) {
    if (hit.rect.contains(mx, my)) {
      hoverHit = &hit;
      break;
    }
  }
  const int hoverIndex = hoverHit ? hoverHit->index : -1;

  if (!impl.draggingScrollbar) {
    // Hover updates selection only on cursor motion so UP/DOWN + stick keep
    // working while the mouse sits still over an old row.
    if (mouseMoved && hoverIndex >= 0 && hoverIndex != impl.selected) {
      impl.selected = hoverIndex;
      impl.markSelectionChanged();
    }
    if (lmbJust && hoverHit) {
      if (hoverIndex != impl.selected) {
        impl.selected = hoverIndex;
        impl.markSelectionChanged();
      }
      if (impl.items[static_cast<size_t>(hoverIndex)].enabled) {
        if (hoverHit->hasArrowHits && hoverHit->leftArrowRect.contains(mx, my)) {
          impl.left = true;
          if (impl.navigateSound) {
            impl.navigateSound();
          }
        } else if (hoverHit->hasArrowHits &&
                   hoverHit->rightArrowRect.contains(mx, my)) {
          impl.right = true;
          if (impl.navigateSound) {
            impl.navigateSound();
          }
        } else {
          impl.fireConfirm();
        }
      }
    }
  }

  const int pad = impl.gamepadIndex;

  const bool up =
      Input::isKeyJustPressed(Key::Up) || Input::isKeyJustPressed(Key::W) ||
      Input::isGamepadButtonJustPressed(GamepadButton::DpadUp, pad);
  const bool down =
      Input::isKeyJustPressed(Key::Down) || Input::isKeyJustPressed(Key::S) ||
      Input::isGamepadButtonJustPressed(GamepadButton::DpadDown, pad);
  const bool leftKey =
      Input::isKeyJustPressed(Key::Left) || Input::isKeyJustPressed(Key::A) ||
      Input::isGamepadButtonJustPressed(GamepadButton::DpadLeft, pad);
  const bool rightKey =
      Input::isKeyJustPressed(Key::Right) || Input::isKeyJustPressed(Key::D) ||
      Input::isGamepadButtonJustPressed(GamepadButton::DpadRight, pad);

  if (up) {
    impl.moveBy(-1);
  }
  if (down) {
    impl.moveBy(1);
  }
  if (leftKey) {
    impl.left = true;
  }
  if (rightKey) {
    impl.right = true;
  }

  // Analog sticks: extra deadzone on top of Input's axis filter; repeat while
  // held uses stickCooldown. Vertical = left stick Y (selection + scroll).
  // Horizontal option cycle = left stick X, with right stick X as extra.
  const float stickY = Input::getGamepadAxis(GamepadAxis::LeftY, pad);
  const float stickX = Input::getGamepadAxis(GamepadAxis::LeftX, pad);
  const float stickRX = Input::getGamepadAxis(GamepadAxis::RightX, pad);
  const float dz = impl.stickDeadzone;

  if (impl.stickCooldownRemain <= 0.0f) {
    if (stickY <= -dz) {
      impl.moveBy(-1);
      impl.stickCooldownRemain = impl.stickCooldownSec;
    } else if (stickY >= dz) {
      impl.moveBy(1);
      impl.stickCooldownRemain = impl.stickCooldownSec;
    } else if (stickX <= -dz || stickRX <= -dz) {
      impl.left = true;
      impl.stickCooldownRemain = impl.stickCooldownSec;
    } else if (stickX >= dz || stickRX >= dz) {
      impl.right = true;
      impl.stickCooldownRemain = impl.stickCooldownSec;
    }
  }

  if (Input::isKeyJustPressed(Key::Enter) ||
      Input::isKeyJustPressed(Key::Space) ||
      Input::isGamepadButtonJustPressed(GamepadButton::A, pad)) {
    if (!impl.items.empty() &&
        impl.items[static_cast<size_t>(impl.selected)].enabled) {
      impl.fireConfirm();
    }
  }

  if (Input::isKeyJustPressed(Key::Escape) ||
      Input::isGamepadButtonJustPressed(GamepadButton::B, pad)) {
    impl.cancel = true;
    if (impl.cancelSound) {
      impl.cancelSound();
    }
  }
}

void NavigableMenu::draw(VectorBatch &batch) const {
  // Hit-rects / scrollbar geometry are caches for the next update().
  Impl &impl = const_cast<Impl &>(*m_impl);
  impl.itemHits.clear();
  impl.hasScrollChrome = false;
  impl.listBounds = {};
  impl.trackRect = {};
  impl.thumbRect = {};

  if (!m_visible) {
    return;
  }

  const int n = static_cast<int>(impl.items.size());
  const int vis = impl.visibleCountValue();
  if (n <= 0 || vis <= 0) {
    return;
  }

  impl.clampScroll();
  const int first = impl.scrollOffset;
  const bool scrolling = impl.scrollable();
  const float indicatorH = scrolling ? kScrollIndicatorH : 0.0f;
  const bool twoCol = impl.usesTwoColumn();
  const bool chrome = impl.usesChrome();

  const float pulse = 0.75f + 0.25f * std::sin(impl.blinkPhase * 6.0f);
  const Color chevronHot = withAlpha(
      impl.selectedColor,
      static_cast<uint8_t>(std::clamp(static_cast<int>(220 * pulse), 0, 255)));
  const Color chevronDim = withAlpha(impl.dimColor, 100);

  float frameX = m_x;
  float frameY = m_y;
  float frameW = chrome ? impl.dialogWidth : 0.0f;
  float contentLeft = m_x;
  float listTop = m_y + indicatorH;
  float listColW = 0.0f;
  float detailX = 0.0f;
  float detailY = 0.0f;
  float detailW = 0.0f;
  float detailH = 0.0f;

  if (chrome) {
    frameW = impl.dialogWidth;
    const float frameH = impl.computeDialogHeight();

    drawChamferFrame(batch, frameX, frameY, frameX + frameW, frameY + frameH,
                     kDialogPanelFill, impl.borderColor, pulse);

    const float headerBlockH = impl.headerBlockHeight();
    float headerX = frameX + kDialogPadX;
    if (impl.centerAligned && !twoCol && !impl.headerText.empty()) {
      const float hw = measureLabelWidth(
          impl.headerText, impl.textScale * 0.95f, impl.letterSpacing);
      headerX = frameX + (frameW - hw) * 0.5f;
    }
    const float headerY = frameY + kDialogPadY;
    if (!impl.headerText.empty()) {
      batch.drawVectorText(impl.headerText, Vector2(headerX, headerY),
                           impl.textScale * 0.95f, impl.selectedColor,
                           impl.letterSpacing, true);
    }
    const float sepY = headerY + headerBlockH - 12.0f;
    drawSeparator(batch, frameX + kDialogPadX, frameX + frameW - kDialogPadX,
                  sepY, withAlpha(impl.accentColor, 120));

    contentLeft = frameX + kDialogPadX;
    listTop = frameY + kDialogPadY + headerBlockH + indicatorH;

    if (twoCol) {
      listColW = impl.listColumnWidth;
      detailW = impl.detailColumnWidth;
      detailX = contentLeft + listColW + kColumnGap;
      detailY = frameY + kDialogPadY + headerBlockH;
      detailH =
          std::max(impl.listContentHeight(), impl.reservedDetailHeight());
    } else {
      listColW = frameW - kDialogPadX * 2.0f;
    }
    // Hit-strip width for mouse tests (cache only).
    impl.layoutWidth = listColW;
    (void)frameH;
  }

  // Fallback width from visible labels so hit-tests work before layoutWidth.
  float maxLabelW = 0.0f;
  for (int i = 0; i < vis; ++i) {
    const int idx = first + i;
    if (idx < 0 || idx >= n) {
      break;
    }
    const MenuItem &hitItem = impl.items[static_cast<size_t>(idx)];
    float labelW = measureLabelWidth(hitItem.label, impl.textScale,
                                     impl.letterSpacing);
    if (!hitItem.columns.empty()) {
      for (const auto &col : hitItem.columns) {
        labelW = std::max(
            labelW, col.x + measureLabelWidth(col.text, impl.textScale,
                                              impl.letterSpacing));
      }
    } else if (impl.showSelectorPrefix) {
      labelW += selectorPrefixWidth(impl.textScale, impl.letterSpacing);
    }
    maxLabelW = std::max(maxLabelW, labelW);
  }

  const float rowW =
      chrome ? listColW : impl.rowWidth(maxLabelW + 24.0f);
  const float rowX =
      chrome ? contentLeft : impl.rowOriginX(m_x, rowW);
  if (!chrome) {
    listTop = m_y + indicatorH;
  }

  float listH = 0.0f;
  for (int i = 0; i < vis; ++i) {
    const int idx = first + i;
    if (idx < 0 || idx >= n) {
      break;
    }
    const MenuItem &slot = impl.items[static_cast<size_t>(idx)];
    listH += rowSlotHeight(impl.itemHeight, impl.textScale, slot.label,
                           slot.status, twoCol);
  }

  impl.listBounds = {rowX, chrome ? (listTop - indicatorH) : m_y, rowW,
                     indicatorH + listH + indicatorH};

  const float chevronCx = chrome ? (rowX + rowW * 0.5f) : m_x;
  if (scrolling) {
    drawChevron(batch, chevronCx, listTop - indicatorH * 0.5f, 12.0f, true,
                first > 0 ? chevronHot : chevronDim, first > 0);
  }

  float rowY = listTop;
  for (int i = 0; i < vis; ++i) {
    const int idx = first + i;
    if (idx < 0 || idx >= n) {
      break;
    }
    const MenuItem &it = impl.items[static_cast<size_t>(idx)];
    const bool sel = (idx == impl.selected);
    const bool glow = sel && it.enabled;
    const bool hasFixedColumns = !it.columns.empty();
    // Fixed-column rows own their caret inside a column cell — never shift
    // the whole line with the menu-level selector prefix.
    const bool drawCaret =
        impl.showSelectorPrefix && sel && !hasFixedColumns;

    std::string label = it.label;

    Color color;
    if (!it.enabled) {
      color = impl.disabledColor;
    } else if (sel) {
      const uint8_t a = static_cast<uint8_t>(std::clamp(
          static_cast<int>(impl.selectedColor.a * pulse), 0, 255));
      color = withAlpha(impl.selectedColor, a);
    } else {
      color = impl.dimColor;
    }

    const float slotH = rowSlotHeight(impl.itemHeight, impl.textScale, it.label,
                                      it.status, twoCol);

    if ((impl.showSelectionBar || twoCol) && sel) {
      const Color bar = withAlpha(impl.accentColor,
                                  static_cast<uint8_t>(28 + 22 * pulse));
      batch.fillRect(Vector2(rowX, rowY - 2.0f),
                     Vector2(rowX + rowW, rowY + slotH - 2.0f), bar);
    }

    float textX = m_x;
    if (!impl.centerAligned ||
        (chrome && (twoCol || !it.status.empty() || hasFixedColumns))) {
      textX = rowX + kListTextPadX;
    } else {
      float w = batch.getTextWidth(label, impl.textScale, impl.letterSpacing);
      if (drawCaret) {
        w += selectorPrefixWidth(impl.textScale, impl.letterSpacing);
      }
      const float centerX = chrome ? (rowX + rowW * 0.5f) : m_x;
      textX = centerX - w * 0.5f;
    }

    const float caretReserve =
        drawCaret ? selectorPrefixWidth(impl.textScale, impl.letterSpacing)
                  : 0.0f;

    // Two-column list: ellipsize so labels/status never cross into the detail
    // pane (no GPU scissor available on VectorBatch).
    const float textMaxW =
        twoCol ? std::max(24.0f, rowW - kListTextPadX * 2.0f -
                                     (scrolling ? (kScrollbarW + kScrollbarPad)
                                                : 0.0f))
               : 0.0f;
    if (twoCol) {
      const float labelBudget =
          std::max(24.0f, textMaxW - caretReserve);
      label = ellipsizeToWidth(label, labelBudget, impl.textScale,
                               impl.letterSpacing);
    }

    const bool hasStatus = !it.status.empty();
    float textY = rowY;
    if (!hasStatus && countLines(label) <= 1) {
      // Vertically center single-line label inside the selection bar
      textY = (rowY - 2.0f) + (slotH - impl.textScale) * 0.5f;
    } else if (hasStatus) {
      // Label on top line, status on sub-line
      textY = rowY + 3.0f;
    }

    float labelX = textX;
    if (drawCaret) {
      batch.drawVectorText(std::string(kSelectorCaret), Vector2(textX, textY),
                           impl.textScale, color, impl.letterSpacing, glow);
      labelX = textX + caretReserve;
    }

    float labelScale = impl.textScale;
    if (hasFixedColumns) {
      // Clip the action name before the first fixed column; never rescale the
      // whole row (rescale would move every column.x on long labels).
      float nameBudget = std::max(20.0f, (rowX + rowW) - labelX - kListTextPadX);
      float firstColX = it.columns.front().x;
      for (const auto &col : it.columns) {
        firstColX = std::min(firstColX, col.x);
      }
      nameBudget = std::max(
          20.0f, std::min(nameBudget, firstColX - kListTextPadX));
      label = ellipsizeToWidth(label, nameBudget, labelScale, impl.letterSpacing);
    } else {
      // Automatic boundary fit for label: scales down slightly if wide, then
      // cleanly ellipsizes.
      const float maxLabelAvailW =
          std::max(20.0f, (rowX + rowW) - labelX - kListTextPadX);
      const float labelRawW =
          measureLabelWidth(label, labelScale, impl.letterSpacing);
      if (labelRawW > maxLabelAvailW && labelRawW > 0.0f) {
        labelScale = std::max(labelScale * 0.75f,
                              labelScale * (maxLabelAvailW / labelRawW));
      }
      label =
          ellipsizeToWidth(label, maxLabelAvailW, labelScale, impl.letterSpacing);
    }

    batch.drawVectorText(label, Vector2(labelX, textY), labelScale, color,
                         impl.letterSpacing, glow);

    Impl::ItemHit hit;
    hit.index = idx;
    hit.rect = {rowX, rowY, rowW, slotH};

    if (hasFixedColumns) {
      const float caretGlyphW =
          measureLabelWidth(kSelectorCaret, impl.textScale, impl.letterSpacing);
      for (size_t c = 0; c < it.columns.size(); ++c) {
        const auto &col = it.columns[c];
        const float colX = textX + col.x;
        if (col.showCaret) {
          batch.drawVectorText(std::string(kSelectorCaret),
                               Vector2(colX - caretGlyphW, textY),
                               impl.textScale, color, impl.letterSpacing,
                               glow);
        }
        float cellBudget =
            std::max(20.0f, (rowX + rowW) - colX - kListTextPadX);
        if (c + 1 < it.columns.size()) {
          cellBudget = std::max(
              20.0f, (textX + it.columns[c + 1].x) - colX - kListTextPadX);
        }
        const std::string cellText = ellipsizeToWidth(
            col.text, cellBudget, impl.textScale, impl.letterSpacing);
        batch.drawVectorText(cellText, Vector2(colX, textY), impl.textScale,
                             color, impl.letterSpacing, glow);

        if (!hit.hasArrowHits && cellText.size() >= 3 &&
            cellText.front() == '<' && cellText.back() == '>') {
          const float cellW =
              measureLabelWidth(cellText, impl.textScale, impl.letterSpacing);
          const float glyphW = impl.textScale * impl.letterSpacing;
          const float arrowHitW = std::max(28.0f, glyphW * 1.8f);
          hit.leftArrowRect = {colX - glyphW * 0.6f, rowY, arrowHitW, slotH};
          hit.rightArrowRect = {colX + cellW - arrowHitW + glyphW * 0.6f, rowY,
                                arrowHitW, slotH};
          hit.hasArrowHits = true;
        }
      }
    }

    if (hasStatus) {
      float statusScale = impl.textScale * kStatusScaleFactor;
      Color statusCol;
      if (!it.enabled) {
        statusCol = impl.disabledColor;
      } else if (sel) {
        statusCol = withAlpha(impl.accentColor, static_cast<uint8_t>(std::clamp(static_cast<int>(200 * pulse), 0, 255)));
      } else {
        statusCol = withAlpha(impl.dimColor, 170);
      }

      // Automatic boundary fit for status: auto-scales down up to 30%, then ellipsizes if needed
      const float maxStatusAvailW = std::max(20.0f, (rowX + rowW) - labelX - kListTextPadX);
      const float statusRawW = measureLabelWidth(it.status, statusScale, impl.letterSpacing);
      if (statusRawW > maxStatusAvailW && statusRawW > 0.0f) {
        statusScale = std::max(statusScale * 0.70f, statusScale * (maxStatusAvailW / statusRawW));
      }

      const float statusBudget =
          twoCol ? std::max(24.0f, textMaxW - caretReserve) : maxStatusAvailW;
      const std::string statusDraw =
          ellipsizeToWidth(it.status, statusBudget, statusScale, impl.letterSpacing);

      const float statusY = twoCol ? (rowY + impl.itemHeight * 0.72f)
                                   : (textY + impl.textScale + 5.0f);
      batch.drawVectorText(statusDraw,
                           Vector2(labelX, statusY),
                           statusScale, statusCol, impl.letterSpacing, false);
    }

    impl.itemHits.push_back(hit);
    rowY += slotH;
  }

  if (scrolling) {
    const float belowY = listTop + listH + indicatorH * 0.5f;
    const bool moreBelow = first + vis < n;
    drawChevron(batch, chevronCx, belowY, 12.0f, false,
                moreBelow ? chevronHot : chevronDim, moreBelow);

    // Scrollbar track + thumb along the right edge of the list.
    const float trackX = rowX + rowW - kScrollbarW - kScrollbarPad;
    impl.trackRect = {trackX, listTop, kScrollbarW, listH};
    const float thumbH = std::max(
        kMinThumbH,
        listH * static_cast<float>(vis) / static_cast<float>(n));
    const float travel = std::max(0.0f, listH - thumbH);
    const float t =
        impl.maxScroll() > 0
            ? static_cast<float>(impl.scrollOffset) /
                  static_cast<float>(impl.maxScroll())
            : 0.0f;
    const float thumbY = listTop + travel * t;
    impl.thumbRect = {trackX, thumbY, kScrollbarW, thumbH};
    impl.hasScrollChrome = true;

    batch.fillRect(Vector2(impl.trackRect.x, impl.trackRect.y),
                   Vector2(impl.trackRect.x + impl.trackRect.w,
                           impl.trackRect.y + impl.trackRect.h),
                   withAlpha(impl.dimColor, 70));
    batch.fillRect(Vector2(impl.thumbRect.x, impl.thumbRect.y),
                   Vector2(impl.thumbRect.x + impl.thumbRect.w,
                           impl.thumbRect.y + impl.thumbRect.h),
                   withAlpha(impl.selectedColor,
                             static_cast<uint8_t>(160 + 60 * pulse)));
  }

  // Right-hand briefing panel — only the currently selected mission.
  if (twoCol) {
    drawChamferFrame(batch, detailX, detailY, detailX + detailW,
                     detailY + detailH, kDialogDetailFill,
                     withAlpha(impl.accentColor, 160), pulse);

    const MenuItem &selItem =
        impl.items[static_cast<size_t>(impl.selected)];
    const float bodyScale = impl.textScale * kDetailBodyScaleFactor;
    const float tagScale = impl.textScale * kDetailTagScaleFactor;
    float ty = detailY + kDetailPad;
    const float tx = detailX + kDetailPad;
    const float detailBottom = detailY + detailH - kDetailPad;
    const auto fitsLine = [&](float lineH) noexcept {
      return ty + lineH <= detailBottom + 0.5f;
    };

    if (fitsLine(tagScale * 1.35f)) {
      batch.drawVectorText(kBriefingTag, Vector2(tx, ty), tagScale,
                           withAlpha(impl.accentColor, 180), impl.letterSpacing,
                           false);
      ty += tagScale * 1.35f + 8.0f;
    }

    if (!selItem.detail.empty()) {
      const float wrapW =
          std::max(60.0f, detailW - kDetailPad * 2.0f - 4.0f);
      const float lineH = bodyScale * 1.35f;

      if (!selItem.detail.type.empty() && fitsLine(lineH)) {
        impl.scratchLine.assign("TYPE: ");
        impl.scratchLine.append(selItem.detail.type);
        batch.drawVectorText(impl.scratchLine, Vector2(tx, ty), bodyScale,
                             impl.selectedColor, impl.letterSpacing, false);
        ty += lineH + 6.0f;
      }

      if (!selItem.detail.description.empty()) {
        const auto &lines =
            impl.detailLines(selItem.detail.description, wrapW, bodyScale);
        for (const auto &ln : lines) {
          if (!fitsLine(lineH)) {
            break;
          }
          batch.drawVectorText(ln, Vector2(tx, ty), bodyScale, impl.dimColor,
                               impl.letterSpacing, false);
          ty += lineH + 3.0f;
        }
        ty += 6.0f;
      }

      if (!selItem.detail.objective.empty() && fitsLine(lineH)) {
        impl.scratchLine.assign("OBJECTIVE: ");
        impl.scratchLine.append(selItem.detail.objective);
        batch.drawVectorText(impl.scratchLine, Vector2(tx, ty), bodyScale,
                             impl.dimColor, impl.letterSpacing, false);
        ty += lineH + 6.0f;
      }

      if (!selItem.detail.reward.empty() && fitsLine(lineH)) {
        impl.scratchLine.assign("REWARD: ");
        impl.scratchLine.append(selItem.detail.reward);
        batch.drawVectorText(impl.scratchLine, Vector2(tx, ty), bodyScale,
                             impl.rewardColor, impl.letterSpacing, true);
        ty += lineH + 10.0f;
      }

      if (!selItem.detail.actionLabel.empty() && fitsLine(lineH)) {
        const Color actionCol =
            selItem.enabled ? impl.selectedColor
                            : withAlpha(impl.disabledColor, 200);
        batch.drawVectorText(selItem.detail.actionLabel, Vector2(tx, ty),
                             bodyScale, actionCol, impl.letterSpacing,
                             selItem.enabled);
      }
    }
  }

  if (chrome) {
    const auto &footerLines = impl.footerLines();
    const float footerScale = impl.footerTextScale();
    const float lineStep = footerScale * 1.45f;
    const float frameH = impl.computeDialogHeight();
    const int lineCount = static_cast<int>(footerLines.size());
    // Last line sits above bottom pad + clearance so glyphs clear corner chrome.
    const float lastY = frameY + frameH - kDialogPadY -
                        kDialogFooterBottomClearance - footerScale * 1.1f;
    const float firstY =
        lastY - static_cast<float>(std::max(0, lineCount - 1)) * lineStep;
    const Color footerCol = withAlpha(impl.dimColor, 170);
    for (int i = 0; i < lineCount; ++i) {
      const std::string &line = footerLines[static_cast<size_t>(i)];
      const float lineW =
          measureLabelWidth(line, footerScale, impl.letterSpacing);
      const float lineX = frameX + (frameW - lineW) * 0.5f;
      const float lineY = firstY + static_cast<float>(i) * lineStep;
      batch.drawVectorText(line, Vector2(lineX, lineY), footerScale, footerCol,
                           impl.letterSpacing, false);
    }
  }
}

bool NavigableMenu::consumeConfirm() noexcept {
  const bool v = m_impl->confirm;
  m_impl->confirm = false;
  if (!v || m_impl->items.empty()) {
    return false;
  }
  return m_impl->items[static_cast<size_t>(m_impl->selected)].enabled;
}

bool NavigableMenu::consumeCancel() noexcept {
  const bool v = m_impl->cancel;
  m_impl->cancel = false;
  return v;
}

bool NavigableMenu::consumeLeft() noexcept {
  const bool v = m_impl->left;
  m_impl->left = false;
  return v;
}

bool NavigableMenu::consumeRight() noexcept {
  const bool v = m_impl->right;
  m_impl->right = false;
  return v;
}

bool NavigableMenu::consumeSelectionChanged() noexcept {
  const bool v = m_impl->selectionChanged;
  m_impl->selectionChanged = false;
  return v;
}

void NavigableMenu::setStickDeadzone(float deadzone) noexcept {
  m_impl->stickDeadzone = std::clamp(deadzone, 0.05f, 0.95f);
}

float NavigableMenu::stickDeadzone() const noexcept {
  return m_impl->stickDeadzone;
}

void NavigableMenu::setStickCooldown(float seconds) noexcept {
  m_impl->stickCooldownSec = std::max(0.0f, seconds);
}

float NavigableMenu::stickCooldown() const noexcept {
  return m_impl->stickCooldownSec;
}

void NavigableMenu::setGamepadIndex(int index) noexcept {
  m_impl->gamepadIndex = std::clamp(index, 0, Input::MaxGamepads - 1);
}

void NavigableMenu::setNavigateSound(SoundCallback cb) {
  m_impl->navigateSound = std::move(cb);
}

void NavigableMenu::setConfirmSound(SoundCallback cb) {
  m_impl->confirmSound = std::move(cb);
}

void NavigableMenu::setCancelSound(SoundCallback cb) {
  m_impl->cancelSound = std::move(cb);
}

void NavigableMenu::setItemHeight(float height) noexcept {
  m_impl->itemHeight = std::max(1.0f, height);
}

float NavigableMenu::itemHeight() const noexcept { return m_impl->itemHeight; }

void NavigableMenu::setTextScale(float scale) noexcept {
  m_impl->textScale = std::max(1.0f, scale);
}

float NavigableMenu::textScale() const noexcept { return m_impl->textScale; }

void NavigableMenu::setLetterSpacing(float spacing) noexcept {
  m_impl->letterSpacing = std::max(0.1f, spacing);
}

float NavigableMenu::letterSpacing() const noexcept {
  return m_impl->letterSpacing;
}

void NavigableMenu::setCenterAligned(bool center) noexcept {
  m_impl->centerAligned = center;
}

void NavigableMenu::setShowSelectorPrefix(bool show) noexcept {
  m_impl->showSelectorPrefix = show;
}

void NavigableMenu::setShowSelectionBar(bool show) noexcept {
  m_impl->showSelectionBar = show;
}

bool NavigableMenu::showSelectionBar() const noexcept {
  return m_impl->showSelectionBar;
}

void NavigableMenu::setSelectedColor(Color color) noexcept {
  m_impl->selectedColor = color;
}

void NavigableMenu::setDimColor(Color color) noexcept {
  m_impl->dimColor = color;
}

void NavigableMenu::setDisabledColor(Color color) noexcept {
  m_impl->disabledColor = color;
}

void NavigableMenu::setAccentColor(Color color) noexcept {
  m_impl->accentColor = color;
}

void NavigableMenu::setRewardColor(Color color) noexcept {
  m_impl->rewardColor = color;
}

void NavigableMenu::setBorderColor(Color color) noexcept {
  m_impl->borderColor = color;
}

void NavigableMenu::setBlinkPhase(float phase) noexcept {
  m_impl->blinkPhase = phase;
}

void NavigableMenu::setMaxVisibleItems(int count) noexcept {
  m_impl->maxVisibleItems = std::max(0, count);
  m_impl->ensureVisible();
}

int NavigableMenu::maxVisibleItems() const noexcept {
  return m_impl->maxVisibleItems;
}

int NavigableMenu::scrollOffset() const noexcept {
  return m_impl->scrollOffset;
}

void NavigableMenu::setScrollOffset(int offset) noexcept {
  m_impl->setScroll(offset);
}

void NavigableMenu::ensureSelectionVisible() noexcept {
  m_impl->ensureVisible();
}

int NavigableMenu::visibleCount() const noexcept {
  return m_impl->visibleCountValue();
}

bool NavigableMenu::isScrollable() const noexcept {
  return m_impl->scrollable();
}

float NavigableMenu::layoutHeight() const noexcept {
  return m_impl->listContentHeight();
}

void NavigableMenu::setLayoutWidth(float width) noexcept {
  m_impl->layoutWidth = std::max(0.0f, width);
}

float NavigableMenu::layoutWidth() const noexcept {
  return m_impl->layoutWidth;
}

void NavigableMenu::setChrome(NavigableMenuChrome chrome) noexcept {
  m_impl->chrome = chrome;
}

NavigableMenuChrome NavigableMenu::chrome() const noexcept {
  return m_impl->chrome;
}

void NavigableMenu::setHeaderText(std::string text) {
  m_impl->headerText = std::move(text);
}

const std::string &NavigableMenu::headerText() const noexcept {
  return m_impl->headerText;
}

void NavigableMenu::setFooterText(std::string text) {
  m_impl->footerText = std::move(text);
}

const std::string &NavigableMenu::footerText() const noexcept {
  return m_impl->resolvedFooter();
}

void NavigableMenu::setDialogWidth(float width) noexcept {
  m_impl->dialogWidth = std::max(120.0f, width);
}

float NavigableMenu::dialogWidth() const noexcept {
  return m_impl->dialogWidth;
}

void NavigableMenu::setListColumnWidth(float width) noexcept {
  m_impl->listColumnWidth = std::max(80.0f, width);
}

float NavigableMenu::listColumnWidth() const noexcept {
  return m_impl->listColumnWidth;
}

void NavigableMenu::setDetailColumnWidth(float width) noexcept {
  m_impl->detailColumnWidth = std::max(80.0f, width);
}

float NavigableMenu::detailColumnWidth() const noexcept {
  return m_impl->detailColumnWidth;
}

float NavigableMenu::dialogHeight() const noexcept {
  return m_impl->computeDialogHeight();
}

void NavigableMenu::layoutCenteredOnScreen(float screenW,
                                           float screenH) noexcept {
  if (!m_impl->usesChrome()) {
    return;
  }
  const float w = m_impl->dialogWidth;
  const float h = m_impl->computeDialogHeight();
  m_x = (screenW - w) * 0.5f;
  m_y = (screenH - h) * 0.5f;
  m_w = w;
  m_h = h;
}

float NavigableMenu::measureTextWidth(std::string_view text, float scale,
                                      float letterSpacing) noexcept {
  return measureLabelWidth(text, scale, letterSpacing);
}

float NavigableMenu::measureMaxItemWidth() const noexcept {
  float maxW = 0.0f;
  const float caretW =
      m_impl->showSelectorPrefix
          ? selectorPrefixWidth(m_impl->textScale, m_impl->letterSpacing)
          : 0.0f;
  for (const auto &it : m_impl->items) {
    if (!it.columns.empty()) {
      float rowW =
          measureLabelWidth(it.label, m_impl->textScale, m_impl->letterSpacing);
      for (const auto &col : it.columns) {
        // Caret is drawn one glyph left of col.x; right edge is cell text.
        rowW = std::max(rowW, col.x + measureLabelWidth(col.text,
                                                        m_impl->textScale,
                                                        m_impl->letterSpacing));
      }
      maxW = std::max(maxW, rowW);
    } else {
      maxW = std::max(maxW, measureLabelWidth(it.label, m_impl->textScale,
                                              m_impl->letterSpacing) +
                                caretW);
    }
    if (!it.status.empty()) {
      maxW = std::max(
          maxW, measureLabelWidth(it.status,
                                  m_impl->textScale * kStatusScaleFactor,
                                  m_impl->letterSpacing) +
                    caretW);
    }
  }
  return maxW;
}

float NavigableMenu::clampPanelWidth(float maxLineWidth, float paddingX,
                                     float screenWidth,
                                     float clampFrac) noexcept {
  const float frac = std::clamp(clampFrac, 0.1f, 1.0f);
  const float desired = maxLineWidth + paddingX * 2.0f;
  return std::min(desired, screenWidth * frac);
}

std::vector<std::string> NavigableMenu::wrapText(std::string_view text,
                                                 float maxWidth, float scale,
                                                 float letterSpacing) {
  std::vector<std::string> lines;
  if (maxWidth <= 0.0f) {
    lines.emplace_back(text);
    return lines;
  }

  auto isSpace = [](char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' ||
           c == '\v';
  };

  const float spaceAdv = measureLabelWidth(" ", scale, letterSpacing);
  std::string line;
  float lineW = 0.0f;
  size_t i = 0;
  const size_t n = text.size();

  while (i < n) {
    while (i < n && isSpace(text[i])) {
      ++i;
    }
    if (i >= n) {
      break;
    }
    const size_t start = i;
    while (i < n && !isSpace(text[i])) {
      ++i;
    }
    const std::string_view word = text.substr(start, i - start);
    const float w = measureLabelWidth(word, scale, letterSpacing);
    if (line.empty()) {
      line.assign(word);
      lineW = w;
    } else if (lineW + spaceAdv + w <= maxWidth) {
      line.push_back(' ');
      line.append(word);
      lineW += spaceAdv + w;
    } else {
      lines.push_back(std::move(line));
      line.assign(word);
      lineW = w;
    }
  }

  if (!line.empty()) {
    lines.push_back(std::move(line));
  } else if (!text.empty() && lines.empty()) {
    lines.emplace_back(text);
  }
  return lines;
}

} // namespace thengine::ui
