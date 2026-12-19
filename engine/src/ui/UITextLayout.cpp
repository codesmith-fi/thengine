#include "thengine/ui/UITextLayout.h"

#include <algorithm>
#include <cstring>

namespace thengine::ui {
namespace {

void appendChar(char *dst, size_t cap, size_t &len, char c) noexcept {
  if (len + 1u >= cap) {
    return;
  }
  dst[len++] = c;
  dst[len] = '\0';
}

void appendView(char *dst, size_t cap, size_t &len, std::string_view sv) noexcept {
  for (char c : sv) {
    appendChar(dst, cap, len, c);
  }
}

} // namespace

float UITextLayout::measureWidth(std::string_view text, float scale,
                                 float letterSpacing) noexcept {
  if (text.empty() || scale <= 0.0f) {
    return 0.0f;
  }
  const float adv = scale * std::max(0.1f, letterSpacing);
  float maxW = 0.0f;
  float lineW = 0.0f;
  for (size_t i = 0; i < text.size();) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c == '\n') {
      maxW = std::max(maxW, lineW);
      lineW = 0.0f;
      ++i;
      continue;
    }
    // Advance by one UTF-8 codepoint (matches VectorBatch::getTextWidth)
    if ((c & 0x80u) == 0u) {
      i += 1u;
    } else if ((c & 0xE0u) == 0xC0u) {
      i += (i + 2u <= text.size()) ? 2u : 1u;
    } else if ((c & 0xF0u) == 0xE0u) {
      i += (i + 3u <= text.size()) ? 3u : 1u;
    } else if ((c & 0xF8u) == 0xF0u) {
      i += (i + 4u <= text.size()) ? 4u : 1u;
    } else {
      i += 1u;
    }
    lineW += adv;
  }
  return std::max(maxW, lineW);
}

UITextLayout::WrappedLines UITextLayout::wrapFixed(std::string_view text,
                                                   float maxWidth, float scale,
                                                   float letterSpacing) noexcept {
  WrappedLines out{};
  if (text.empty()) {
    return out;
  }

  auto pushLine = [&](std::string_view line) {
    if (out.count >= kMaxLines) {
      return;
    }
    char *dst = out.lines[out.count].data();
    size_t len = 0;
    dst[0] = '\0';
    appendView(dst, kMaxLineChars, len, line);
    ++out.count;
  };

  if (maxWidth <= 0.0f) {
    pushLine(text.substr(0, kMaxLineChars - 1u));
    return out;
  }

  const float spaceW = measureWidth(" ", scale, letterSpacing);
  size_t i = 0;
  char cur[kMaxLineChars];
  size_t curLen = 0;
  cur[0] = '\0';
  float curW = 0.0f;

  auto flush = [&]() {
    if (curLen == 0) {
      return;
    }
    pushLine(std::string_view(cur, curLen));
    curLen = 0;
    cur[0] = '\0';
    curW = 0.0f;
  };

  while (i < text.size() && out.count < kMaxLines) {
    if (text[i] == '\n') {
      flush();
      ++i;
      continue;
    }

    // Skip spaces at start of a line
    if (curLen == 0) {
      while (i < text.size() && text[i] == ' ') {
        ++i;
      }
      if (i >= text.size()) {
        break;
      }
      if (text[i] == '\n') {
        continue;
      }
    }

    size_t wordStart = i;
    while (i < text.size() && text[i] != ' ' && text[i] != '\n') {
      ++i;
    }
    const std::string_view word = text.substr(wordStart, i - wordStart);
    const float wordW = measureWidth(word, scale, letterSpacing);

    if (curLen == 0) {
      appendView(cur, kMaxLineChars, curLen, word);
      curW = wordW;
    } else if (curW + spaceW + wordW <= maxWidth) {
      appendChar(cur, kMaxLineChars, curLen, ' ');
      appendView(cur, kMaxLineChars, curLen, word);
      curW += spaceW + wordW;
    } else {
      flush();
      appendView(cur, kMaxLineChars, curLen, word);
      curW = wordW;
    }

    while (i < text.size() && text[i] == ' ') {
      ++i;
    }
  }
  flush();
  return out;
}

} // namespace thengine::ui
