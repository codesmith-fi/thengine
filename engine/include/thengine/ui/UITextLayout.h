#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace thengine::ui {

/**
 * Zero-allocation word-wrap using the same advance heuristic as NavigableMenu /
 * VectorBatch vector text (approximate glyph width = scale * 0.62 * letterSpacing).
 * Suitable for HUD / notification layout without per-frame heap traffic.
 */
struct UITextLayout {
  static constexpr size_t kMaxLines = 8;
  static constexpr size_t kMaxLineChars = 96;

  struct WrappedLines {
    std::array<std::array<char, kMaxLineChars>, kMaxLines> lines{};
    size_t count = 0;

    [[nodiscard]] std::string_view line(size_t i) const noexcept {
      if (i >= count) {
        return {};
      }
      return lines[i].data();
    }
  };

  /** Approximate label width matching NavigableMenu / VectorBatch vector text. */
  [[nodiscard]] static float measureWidth(std::string_view text, float scale,
                                          float letterSpacing = 1.35f) noexcept;

  /**
   * Word-wrap `text` into a fixed buffer. Truncates gracefully if line/count
   * limits are hit. Newlines (`\\n`) force a break.
   */
  [[nodiscard]] static WrappedLines wrapFixed(std::string_view text,
                                              float maxWidth, float scale,
                                              float letterSpacing = 1.35f) noexcept;
};

} // namespace thengine::ui
