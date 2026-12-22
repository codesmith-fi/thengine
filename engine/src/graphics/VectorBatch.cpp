#include "thengine/graphics/VectorBatch.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/Vertex.h"
#include "thengine/math/Matrix4.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <span>
#include <vector>

namespace thengine {
namespace {

/** Normalized line segment in unit glyph space (y grows downward). */
struct GlyphStroke {
  float x1, y1, x2, y2;
};

/** Decodes one UTF-8 codepoint at index `i` (advances `i`). */
uint32_t nextUtf8Codepoint(std::string_view text, size_t &i) noexcept {
  const unsigned char b0 = static_cast<unsigned char>(text[i]);
  if (b0 < 0x80) {
    ++i;
    return b0;
  }
  if ((b0 & 0xE0) == 0xC0 && i + 1 < text.size()) {
    const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
    if ((b1 & 0xC0) == 0x80) {
      i += 2;
      return (static_cast<uint32_t>(b0 & 0x1F) << 6) |
             static_cast<uint32_t>(b1 & 0x3F);
    }
  }
  if ((b0 & 0xF0) == 0xE0 && i + 2 < text.size()) {
    const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
    const unsigned char b2 = static_cast<unsigned char>(text[i + 2]);
    if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
      i += 3;
      return (static_cast<uint32_t>(b0 & 0x0F) << 12) |
             (static_cast<uint32_t>(b1 & 0x3F) << 6) |
             static_cast<uint32_t>(b2 & 0x3F);
    }
  }
  if ((b0 & 0xF8) == 0xF0 && i + 3 < text.size()) {
    const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
    const unsigned char b2 = static_cast<unsigned char>(text[i + 2]);
    const unsigned char b3 = static_cast<unsigned char>(text[i + 3]);
    if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
      i += 4;
      return (static_cast<uint32_t>(b0 & 0x07) << 18) |
             (static_cast<uint32_t>(b1 & 0x3F) << 12) |
             (static_cast<uint32_t>(b2 & 0x3F) << 6) |
             static_cast<uint32_t>(b3 & 0x3F);
    }
  }
  ++i;
  return b0;
}

uint32_t toUpperGlyphCodepoint(uint32_t cp) noexcept {
  if (cp >= 'a' && cp <= 'z') {
    return cp - ('a' - 'A');
  }
  // Latin-1 Supplement lowercase accented letters (U+00E0..U+00FE, excl. 0xF7).
  if (cp >= 0x00E0u && cp <= 0x00FEu && cp != 0x00F7u) {
    return cp - 0x20u;
  }
  if (cp == 0x00FFu) {
    return 0x0178u; // ÿ -> Ÿ
  }
  if ((cp >= 0x0101u && cp <= 0x012Fu && (cp & 1u) == 1u) ||
      (cp >= 0x0133u && cp <= 0x0137u && (cp & 1u) == 1u) ||
      (cp >= 0x013Au && cp <= 0x0148u && (cp & 1u) == 0u) ||
      (cp >= 0x014Bu && cp <= 0x0177u && (cp & 1u) == 1u) ||
      (cp >= 0x017Au && cp <= 0x017Eu && (cp & 1u) == 0u)) {
    return cp - 1u;
  }
  if (cp == 0x0131u) {
    return 'I'; // ı -> I
  }
  return cp;
}

/**
 * Voidroid (megadroid VectorRenderer) glyph stroke table — adapted for
 * thengine VectorBatch. Unit cell: x∈[0,1], y∈[0,1].
 */
std::span<const GlyphStroke> getGlyphStrokes(uint32_t rawCodepoint) {
  const uint32_t c = toUpperGlyphCodepoint(rawCodepoint);

  switch (c) {
  case '0':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.1f, 0.0f},
            {0.1f, 1.0f, 0.9f, 0.0f}};
      return kStrokes;
    }
  case '1':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.2f, 0.25f, 0.5f, 0.0f},
            {0.5f, 0.0f, 0.5f, 1.0f},
            {0.15f, 1.0f, 0.85f, 1.0f}};
      return kStrokes;
    }
  case '2':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 0.45f},
            {0.9f, 0.45f, 0.1f, 0.55f},
            {0.1f, 0.55f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case '3':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f},
            {0.25f, 0.5f, 0.9f, 0.5f}};
      return kStrokes;
    }
  case '4':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 0.5f},
            {0.1f, 0.5f, 0.9f, 0.5f},
            {0.9f, 0.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case '5':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 0.45f},
            {0.1f, 0.45f, 0.9f, 0.45f},
            {0.9f, 0.45f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.1f, 0.75f}};
      return kStrokes;
    }
  case '6':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.9f, 0.5f},
            {0.9f, 0.5f, 0.1f, 0.5f}};
      return kStrokes;
    }
  case '7':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f}, {0.9f, 0.0f, 0.35f, 1.0f}};
      return kStrokes;
    }
  case '8':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.1f, 0.0f},
            {0.1f, 0.5f, 0.9f, 0.5f}};
      return kStrokes;
    }
  case '9':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.5f, 0.1f, 0.5f},
            {0.1f, 0.5f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f}};
      return kStrokes;
    }
  case 'A':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 1.0f, 0.5f, 0.0f},
            {0.5f, 0.0f, 0.9f, 1.0f},
            {0.25f, 0.6f, 0.75f, 0.6f}};
      return kStrokes;
    }
  case 'B':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 0.0f, 0.7f, 0.0f},
            {0.7f, 0.0f, 0.9f, 0.25f},
            {0.9f, 0.25f, 0.7f, 0.5f},
            {0.7f, 0.5f, 0.1f, 0.5f},
            {0.7f, 0.5f, 0.9f, 0.75f},
            {0.9f, 0.75f, 0.7f, 1.0f},
            {0.7f, 1.0f, 0.1f, 1.0f}};
      return kStrokes;
    }
  case 'C':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case 'D':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 0.0f, 0.65f, 0.0f},
            {0.65f, 0.0f, 0.9f, 0.35f},
            {0.9f, 0.35f, 0.9f, 0.65f},
            {0.9f, 0.65f, 0.65f, 1.0f},
            {0.65f, 1.0f, 0.1f, 1.0f}};
      return kStrokes;
    }
  case 'E':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f},
            {0.1f, 0.5f, 0.7f, 0.5f}};
      return kStrokes;
    }
  case 'F':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 0.5f, 0.7f, 0.5f}};
      return kStrokes;
    }
  case 'G':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.9f, 0.5f},
            {0.9f, 0.5f, 0.5f, 0.5f}};
      return kStrokes;
    }
  case 'H':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 1.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.1f, 0.5f, 0.9f, 0.5f}};
      return kStrokes;
    }
  case 'I':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.2f, 0.0f, 0.8f, 0.0f},
            {0.5f, 0.0f, 0.5f, 1.0f},
            {0.2f, 1.0f, 0.8f, 1.0f}};
      return kStrokes;
    }
  case 'J':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.8f, 0.0f, 0.8f, 0.8f},
            {0.8f, 0.8f, 0.5f, 1.0f},
            {0.5f, 1.0f, 0.2f, 0.8f},
            {0.2f, 0.8f, 0.2f, 0.6f}};
      return kStrokes;
    }
  case 'K':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 1.0f},
            {0.9f, 0.0f, 0.1f, 0.5f},
            {0.1f, 0.5f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case 'L':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 1.0f}, {0.1f, 1.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case 'M':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 1.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.5f, 0.55f},
            {0.5f, 0.55f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case 'N':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 1.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.9f, 0.0f}};
      return kStrokes;
    }
  case 'O':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.1f, 0.0f}};
      return kStrokes;
    }
  case 'P':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 1.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 0.5f},
            {0.9f, 0.5f, 0.1f, 0.5f}};
      return kStrokes;
    }
  case 'Q':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.1f, 0.0f},
            {0.55f, 0.65f, 0.95f, 1.05f}};
      return kStrokes;
    }
  case 'R':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 1.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.9f, 0.5f},
            {0.9f, 0.5f, 0.1f, 0.5f},
            {0.45f, 0.5f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case 'S':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.9f, 0.0f, 0.1f, 0.0f},
            {0.1f, 0.0f, 0.1f, 0.5f},
            {0.1f, 0.5f, 0.9f, 0.5f},
            {0.9f, 0.5f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.1f, 1.0f}};
      return kStrokes;
    }
  case 'T':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f}, {0.5f, 0.0f, 0.5f, 1.0f}};
      return kStrokes;
    }
  case 'U':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f},
            {0.9f, 1.0f, 0.9f, 0.0f}};
      return kStrokes;
    }
  case 'V':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.5f, 1.0f}, {0.5f, 1.0f, 0.9f, 0.0f}};
      return kStrokes;
    }
  case 'W':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.25f, 1.0f},
            {0.25f, 1.0f, 0.5f, 0.45f},
            {0.5f, 0.45f, 0.75f, 1.0f},
            {0.75f, 1.0f, 0.9f, 0.0f}};
      return kStrokes;
    }
  case 'X':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 1.0f}, {0.9f, 0.0f, 0.1f, 1.0f}};
      return kStrokes;
    }
  case 'Y':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.5f, 0.5f},
            {0.9f, 0.0f, 0.5f, 0.5f},
            {0.5f, 0.5f, 0.5f, 1.0f}};
      return kStrokes;
    }
  case 'Z':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 0.0f},
            {0.9f, 0.0f, 0.1f, 1.0f},
            {0.1f, 1.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case '-':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.15f, 0.5f, 0.85f, 0.5f}};
      return kStrokes;
    }
  case '+':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.15f, 0.5f, 0.85f, 0.5f}, {0.5f, 0.15f, 0.5f, 0.85f}};
      return kStrokes;
    }
  case '=':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.15f, 0.35f, 0.85f, 0.35f}, {0.15f, 0.65f, 0.85f, 0.65f}};
      return kStrokes;
    }
  case ':':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.45f, 0.3f, 0.55f, 0.3f}, {0.45f, 0.7f, 0.55f, 0.7f}};
      return kStrokes;
    }
  case ';':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.45f, 0.3f, 0.55f, 0.3f}, {0.55f, 0.7f, 0.4f, 0.95f}};
      return kStrokes;
    }
  case '.':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.35f, 0.95f, 0.65f, 0.95f}, {0.5f, 0.82f, 0.5f, 1.05f}};
      return kStrokes;
    }
  case ',':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.55f, 0.85f, 0.4f, 1.05f}};
      return kStrokes;
    }
  case '/':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 1.0f, 0.9f, 0.0f}};
      return kStrokes;
    }
  case '%':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.85f, 0.05f, 0.15f, 0.95f}, {0.2f, 0.15f, 0.35f, 0.15f},
            {0.35f, 0.15f, 0.35f, 0.35f}, {0.35f, 0.35f, 0.2f, 0.35f},
            {0.2f, 0.35f, 0.2f, 0.15f},  {0.65f, 0.65f, 0.8f, 0.65f},
            {0.8f, 0.65f, 0.8f, 0.85f},  {0.8f, 0.85f, 0.65f, 0.85f},
            {0.65f, 0.85f, 0.65f, 0.65f}};
      return kStrokes;
    }
  case '\\':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.1f, 0.0f, 0.9f, 1.0f}};
      return kStrokes;
    }
  case '(':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.7f, 0.0f, 0.3f, 0.3f},
            {0.3f, 0.3f, 0.3f, 0.7f},
            {0.3f, 0.7f, 0.7f, 1.0f}};
      return kStrokes;
    }
  case ')':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.3f, 0.0f, 0.7f, 0.3f},
            {0.7f, 0.3f, 0.7f, 0.7f},
            {0.7f, 0.7f, 0.3f, 1.0f}};
      return kStrokes;
    }
  case '[':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.7f, 0.0f, 0.3f, 0.0f},
            {0.3f, 0.0f, 0.3f, 1.0f},
            {0.3f, 1.0f, 0.7f, 1.0f}};
      return kStrokes;
    }
  case ']':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.3f, 0.0f, 0.7f, 0.0f},
            {0.7f, 0.0f, 0.7f, 1.0f},
            {0.7f, 1.0f, 0.3f, 1.0f}};
      return kStrokes;
    }
  case '<':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.8f, 0.1f, 0.2f, 0.5f}, {0.2f, 0.5f, 0.8f, 0.9f}};
      return kStrokes;
    }
  case '>':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.2f, 0.1f, 0.8f, 0.5f}, {0.8f, 0.5f, 0.2f, 0.9f}};
      return kStrokes;
    }
  case '_':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.05f, 1.05f, 0.95f, 1.05f}};
      return kStrokes;
    }
  case '!':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.5f, 0.0f, 0.5f, 0.7f}, {0.48f, 0.95f, 0.52f, 0.95f}};
      return kStrokes;
    }
  case '?':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.15f, 0.0f, 0.85f, 0.0f},
            {0.85f, 0.0f, 0.85f, 0.45f},
            {0.85f, 0.45f, 0.5f, 0.55f},
            {0.5f, 0.55f, 0.5f, 0.75f},
            {0.48f, 0.95f, 0.52f, 0.95f}};
      return kStrokes;
    }
  case '\'':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.5f, 0.0f, 0.45f, 0.25f}};
      return kStrokes;
    }
  case '"':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.35f, 0.0f, 0.35f, 0.25f}, {0.65f, 0.0f, 0.65f, 0.25f}};
      return kStrokes;
    }
  case '*':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.2f, 0.5f, 0.8f, 0.5f},
            {0.29f, 0.25f, 0.71f, 0.75f},
            {0.29f, 0.75f, 0.71f, 0.25f}};
      return kStrokes;
    }
  case '|':
    {
      static constexpr GlyphStroke kStrokes[] = {{0.5f, 0.0f, 0.5f, 1.0f}};
      return kStrokes;
    }
  case '@':
    {
      static constexpr GlyphStroke kStrokes[] = {
            // Inner 'a' loop
            {0.68f, 0.34f, 0.36f, 0.34f},
            {0.36f, 0.34f, 0.28f, 0.50f},
            {0.28f, 0.50f, 0.36f, 0.68f},
            {0.36f, 0.68f, 0.68f, 0.68f},
            {0.68f, 0.34f, 0.68f, 0.68f},
            {0.68f, 0.68f, 0.86f, 0.68f},
            {0.86f, 0.68f, 0.94f, 0.50f},
            // Outer arc
            {0.94f, 0.50f, 0.90f, 0.18f},
            {0.90f, 0.18f, 0.70f, 0.04f},
            {0.70f, 0.04f, 0.30f, 0.04f},
            {0.30f, 0.04f, 0.10f, 0.20f},
            {0.10f, 0.20f, 0.05f, 0.50f},
            {0.05f, 0.50f, 0.12f, 0.82f},
            {0.12f, 0.82f, 0.34f, 0.97f},
            {0.34f, 0.97f, 0.80f, 0.97f}};
      return kStrokes;
    }
  case '#':
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.34f, 0.05f, 0.26f, 0.95f},
            {0.74f, 0.05f, 0.66f, 0.95f},
            {0.10f, 0.36f, 0.90f, 0.36f},
            {0.10f, 0.66f, 0.90f, 0.66f}};
      return kStrokes;
    }
  case '&':
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.88f, 0.96f, 0.20f, 0.32f},
            {0.20f, 0.32f, 0.20f, 0.12f},
            {0.20f, 0.12f, 0.42f, 0.02f},
            {0.42f, 0.02f, 0.66f, 0.12f},
            {0.66f, 0.12f, 0.66f, 0.30f},
            {0.66f, 0.30f, 0.14f, 0.66f},
            {0.14f, 0.66f, 0.14f, 0.86f},
            {0.14f, 0.86f, 0.38f, 0.98f},
            {0.38f, 0.98f, 0.68f, 0.86f},
            {0.68f, 0.86f, 0.88f, 0.55f}};
      return kStrokes;
    }
  case '~':
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.08f, 0.56f, 0.34f, 0.38f},
            {0.34f, 0.38f, 0.66f, 0.62f},
            {0.66f, 0.62f, 0.92f, 0.44f}};
      return kStrokes;
    }
  case '^':
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.18f, 0.38f, 0.50f, 0.04f},
            {0.50f, 0.04f, 0.82f, 0.38f}};
      return kStrokes;
    }
  case '{':
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.72f, 0.02f, 0.46f, 0.12f},
            {0.46f, 0.12f, 0.46f, 0.40f},
            {0.46f, 0.40f, 0.24f, 0.50f},
            {0.24f, 0.50f, 0.46f, 0.60f},
            {0.46f, 0.60f, 0.46f, 0.88f},
            {0.46f, 0.88f, 0.72f, 0.98f}};
      return kStrokes;
    }
  case '}':
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.54f, 0.12f},
            {0.54f, 0.12f, 0.54f, 0.40f},
            {0.54f, 0.40f, 0.76f, 0.50f},
            {0.76f, 0.50f, 0.54f, 0.60f},
            {0.54f, 0.60f, 0.54f, 0.88f},
            {0.54f, 0.88f, 0.28f, 0.98f}};
      return kStrokes;
    }
  case 0x00C4u: // Ä
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.34f, 0.08f},
            {0.66f, 0.02f, 0.72f, 0.08f},
            {0.10f, 1.00f, 0.50f, 0.22f},
            {0.50f, 0.22f, 0.90f, 1.00f},
            {0.26f, 0.70f, 0.74f, 0.70f}};
      return kStrokes;
    }
  case 0x00D6u: // Ö
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.34f, 0.08f},
            {0.66f, 0.02f, 0.72f, 0.08f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x00C5u: // Å
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.50f, 0.00f, 0.60f, 0.08f},
            {0.60f, 0.08f, 0.50f, 0.16f},
            {0.50f, 0.16f, 0.40f, 0.08f},
            {0.40f, 0.08f, 0.50f, 0.00f},
            {0.10f, 1.00f, 0.50f, 0.24f},
            {0.50f, 0.24f, 0.90f, 1.00f},
            {0.26f, 0.70f, 0.74f, 0.70f}};
      return kStrokes;
    }
  case 0x00DCu: // Ü
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.34f, 0.08f},
            {0.66f, 0.02f, 0.72f, 0.08f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x00C9u: // É
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.12f, 0.60f, 0.68f, 0.60f}};
      return kStrokes;
    }
  case 0x00C8u: // È
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.34f, 0.00f, 0.60f, 0.14f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.12f, 0.60f, 0.68f, 0.60f}};
      return kStrokes;
    }
  case 0x00D1u: // Ñ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.18f, 0.10f, 0.38f, 0.02f},
            {0.38f, 0.02f, 0.62f, 0.10f},
            {0.62f, 0.10f, 0.82f, 0.02f},
            {0.12f, 1.00f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x00C7u: // Ç
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.88f, 0.04f, 0.12f, 0.04f},
            {0.12f, 0.04f, 0.12f, 0.84f},
            {0.12f, 0.84f, 0.88f, 0.84f},
            {0.50f, 0.84f, 0.50f, 0.95f},
            {0.50f, 0.95f, 0.36f, 1.00f}};
      return kStrokes;
    }
  case 0x00C0u: // À
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.34f, 0.00f, 0.60f, 0.14f},
            {0.10f, 1.00f, 0.50f, 0.22f},
            {0.50f, 0.22f, 0.90f, 1.00f},
            {0.26f, 0.70f, 0.74f, 0.70f}};
      return kStrokes;
    }
  case 0x00C1u: // Á
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.10f, 1.00f, 0.50f, 0.22f},
            {0.50f, 0.22f, 0.90f, 1.00f},
            {0.26f, 0.70f, 0.74f, 0.70f}};
      return kStrokes;
    }
  case 0x00C2u: // Â
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.14f, 0.50f, 0.00f},
            {0.50f, 0.00f, 0.68f, 0.14f},
            {0.10f, 1.00f, 0.50f, 0.22f},
            {0.50f, 0.22f, 0.90f, 1.00f},
            {0.26f, 0.70f, 0.74f, 0.70f}};
      return kStrokes;
    }
  case 0x00C3u: // Ã
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.20f, 0.10f, 0.38f, 0.02f},
            {0.38f, 0.02f, 0.62f, 0.10f},
            {0.62f, 0.10f, 0.80f, 0.02f},
            {0.10f, 1.00f, 0.50f, 0.22f},
            {0.50f, 0.22f, 0.90f, 1.00f},
            {0.26f, 0.70f, 0.74f, 0.70f}};
      return kStrokes;
    }
  case 0x00C6u: // Æ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.08f, 1.00f, 0.48f, 0.04f},
            {0.48f, 0.04f, 0.48f, 1.00f},
            {0.22f, 0.56f, 0.48f, 0.56f},
            {0.48f, 0.04f, 0.92f, 0.04f},
            {0.48f, 0.52f, 0.84f, 0.52f},
            {0.48f, 1.00f, 0.92f, 1.00f}};
      return kStrokes;
    }
  case 0x00CAu: // Ê
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.14f, 0.50f, 0.00f},
            {0.50f, 0.00f, 0.68f, 0.14f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.12f, 0.60f, 0.68f, 0.60f}};
      return kStrokes;
    }
  case 0x00CBu: // Ë
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.34f, 0.08f},
            {0.66f, 0.02f, 0.72f, 0.08f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.12f, 0.60f, 0.68f, 0.60f}};
      return kStrokes;
    }
  case 0x00CCu: // Ì
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.34f, 0.00f, 0.60f, 0.14f},
            {0.25f, 0.22f, 0.75f, 0.22f},
            {0.50f, 0.22f, 0.50f, 1.00f},
            {0.25f, 1.00f, 0.75f, 1.00f}};
      return kStrokes;
    }
  case 0x00CDu: // Í
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.25f, 0.22f, 0.75f, 0.22f},
            {0.50f, 0.22f, 0.50f, 1.00f},
            {0.25f, 1.00f, 0.75f, 1.00f}};
      return kStrokes;
    }
  case 0x00CEu: // Î
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.14f, 0.50f, 0.00f},
            {0.50f, 0.00f, 0.68f, 0.14f},
            {0.25f, 0.22f, 0.75f, 0.22f},
            {0.50f, 0.22f, 0.50f, 1.00f},
            {0.25f, 1.00f, 0.75f, 1.00f}};
      return kStrokes;
    }
  case 0x00CFu: // Ï
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.34f, 0.08f},
            {0.66f, 0.02f, 0.72f, 0.08f},
            {0.25f, 0.22f, 0.75f, 0.22f},
            {0.50f, 0.22f, 0.50f, 1.00f},
            {0.25f, 1.00f, 0.75f, 1.00f}};
      return kStrokes;
    }
  case 0x00D0u: // Ð
  case 0x0110u: // Đ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.18f, 0.00f, 0.62f, 0.00f},
            {0.62f, 0.00f, 0.88f, 0.25f},
            {0.88f, 0.25f, 0.88f, 0.75f},
            {0.88f, 0.75f, 0.62f, 1.00f},
            {0.62f, 1.00f, 0.18f, 1.00f},
            {0.18f, 1.00f, 0.18f, 0.00f},
            {0.04f, 0.50f, 0.44f, 0.50f}};
      return kStrokes;
    }
  case 0x00D2u: // Ò
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.34f, 0.00f, 0.60f, 0.14f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x00D3u: // Ó
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x00D4u: // Ô
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.14f, 0.50f, 0.00f},
            {0.50f, 0.00f, 0.68f, 0.14f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x00D5u: // Õ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.18f, 0.10f, 0.38f, 0.02f},
            {0.38f, 0.02f, 0.62f, 0.10f},
            {0.62f, 0.10f, 0.82f, 0.02f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x00D8u: // Ø
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.14f, 0.06f, 0.86f, 0.06f},
            {0.86f, 0.06f, 0.86f, 0.94f},
            {0.86f, 0.94f, 0.14f, 0.94f},
            {0.14f, 0.94f, 0.14f, 0.06f},
            {0.06f, 1.00f, 0.94f, 0.00f}};
      return kStrokes;
    }
  case 0x00D9u: // Ù
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.34f, 0.00f, 0.60f, 0.14f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x00DAu: // Ú
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x00DBu: // Û
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.14f, 0.50f, 0.00f},
            {0.50f, 0.00f, 0.68f, 0.14f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x00DDu: // Ý
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.12f, 0.22f, 0.50f, 0.60f},
            {0.88f, 0.22f, 0.50f, 0.60f},
            {0.50f, 0.60f, 0.50f, 1.00f}};
      return kStrokes;
    }
  case 0x00DEu: // Þ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.20f, 0.00f, 0.20f, 1.00f},
            {0.20f, 0.24f, 0.78f, 0.24f},
            {0.78f, 0.24f, 0.78f, 0.72f},
            {0.78f, 0.72f, 0.20f, 0.72f}};
      return kStrokes;
    }
  case 0x00DFu: // ß (uppercase fallback rendered as sharp-s shape)
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.18f, 1.00f, 0.18f, 0.18f},
            {0.18f, 0.18f, 0.42f, 0.02f},
            {0.42f, 0.02f, 0.72f, 0.14f},
            {0.72f, 0.14f, 0.52f, 0.44f},
            {0.52f, 0.44f, 0.82f, 0.64f},
            {0.82f, 0.64f, 0.62f, 0.96f},
            {0.62f, 0.96f, 0.36f, 0.90f}};
      return kStrokes;
    }
  case 0x0104u: // Ą
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.10f, 0.86f, 0.50f, 0.02f},
            {0.50f, 0.02f, 0.90f, 0.86f},
            {0.26f, 0.58f, 0.74f, 0.58f},
            {0.82f, 0.86f, 0.72f, 1.00f},
            {0.72f, 1.00f, 0.92f, 1.00f}};
      return kStrokes;
    }
  case 0x0106u: // Ć
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f}};
      return kStrokes;
    }
  case 0x010Cu: // Č
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f}};
      return kStrokes;
    }
  case 0x010Eu: // Ď
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.12f, 0.22f, 0.62f, 0.22f},
            {0.62f, 0.22f, 0.88f, 0.42f},
            {0.88f, 0.42f, 0.88f, 0.80f},
            {0.88f, 0.80f, 0.62f, 1.00f},
            {0.62f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x0118u: // Ę
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.88f, 0.04f, 0.12f, 0.04f},
            {0.12f, 0.04f, 0.12f, 0.84f},
            {0.12f, 0.84f, 0.88f, 0.84f},
            {0.12f, 0.44f, 0.68f, 0.44f},
            {0.78f, 0.84f, 0.68f, 1.00f},
            {0.68f, 1.00f, 0.90f, 1.00f}};
      return kStrokes;
    }
  case 0x011Au: // Ě
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.12f, 0.60f, 0.68f, 0.60f}};
      return kStrokes;
    }
  case 0x011Eu: // Ğ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.30f, 0.02f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.70f, 0.02f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.62f},
            {0.88f, 0.62f, 0.50f, 0.62f}};
      return kStrokes;
    }
  case 0x0130u: // İ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.46f, 0.02f, 0.54f, 0.08f},
            {0.25f, 0.22f, 0.75f, 0.22f},
            {0.50f, 0.22f, 0.50f, 1.00f},
            {0.25f, 1.00f, 0.75f, 1.00f}};
      return kStrokes;
    }
  case 0x0141u: // Ł
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.18f, 0.00f, 0.18f, 1.00f},
            {0.18f, 1.00f, 0.88f, 1.00f},
            {0.04f, 0.58f, 0.44f, 0.38f}};
      return kStrokes;
    }
  case 0x0143u: // Ń
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.12f, 1.00f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x0147u: // Ň
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.12f, 1.00f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x0150u: // Ő
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.14f, 0.44f, 0.00f},
            {0.56f, 0.14f, 0.72f, 0.00f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.12f, 0.22f}};
      return kStrokes;
    }
  case 0x0158u: // Ř
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.12f, 1.00f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.88f, 0.58f},
            {0.88f, 0.58f, 0.12f, 0.58f},
            {0.46f, 0.58f, 0.88f, 1.00f}};
      return kStrokes;
    }
  case 0x015Au: // Ś
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 0.60f},
            {0.12f, 0.60f, 0.88f, 0.60f},
            {0.88f, 0.60f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f}};
      return kStrokes;
    }
  case 0x015Eu: // Ş
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.88f, 0.04f, 0.12f, 0.04f},
            {0.12f, 0.04f, 0.12f, 0.44f},
            {0.12f, 0.44f, 0.88f, 0.44f},
            {0.88f, 0.44f, 0.88f, 0.84f},
            {0.88f, 0.84f, 0.12f, 0.84f},
            {0.50f, 0.84f, 0.50f, 0.95f},
            {0.50f, 0.95f, 0.36f, 1.00f}};
      return kStrokes;
    }
  case 0x0160u: // Š
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.88f, 0.22f, 0.12f, 0.22f},
            {0.12f, 0.22f, 0.12f, 0.60f},
            {0.12f, 0.60f, 0.88f, 0.60f},
            {0.88f, 0.60f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.12f, 1.00f}};
      return kStrokes;
    }
  case 0x0162u: // Ţ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.10f, 0.04f, 0.90f, 0.04f},
            {0.50f, 0.04f, 0.50f, 0.84f},
            {0.50f, 0.84f, 0.50f, 0.95f},
            {0.50f, 0.95f, 0.36f, 1.00f}};
      return kStrokes;
    }
  case 0x0164u: // Ť
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.10f, 0.22f, 0.90f, 0.22f},
            {0.50f, 0.22f, 0.50f, 1.00f}};
      return kStrokes;
    }
  case 0x016Eu: // Ů
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.50f, 0.00f, 0.60f, 0.08f},
            {0.60f, 0.08f, 0.50f, 0.16f},
            {0.50f, 0.16f, 0.40f, 0.08f},
            {0.40f, 0.08f, 0.50f, 0.00f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x0170u: // Ű
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.14f, 0.44f, 0.00f},
            {0.56f, 0.14f, 0.72f, 0.00f},
            {0.12f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f},
            {0.88f, 1.00f, 0.88f, 0.22f}};
      return kStrokes;
    }
  case 0x0178u: // Ÿ
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.28f, 0.02f, 0.34f, 0.08f},
            {0.66f, 0.02f, 0.72f, 0.08f},
            {0.12f, 0.22f, 0.50f, 0.60f},
            {0.88f, 0.22f, 0.50f, 0.60f},
            {0.50f, 0.60f, 0.50f, 1.00f}};
      return kStrokes;
    }
  case 0x0179u: // Ź
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.40f, 0.14f, 0.66f, 0.00f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f}};
      return kStrokes;
    }
  case 0x017Bu: // Ż
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.46f, 0.02f, 0.54f, 0.08f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f}};
      return kStrokes;
    }
  case 0x017Du: // Ž
    {
      static constexpr GlyphStroke kStrokes[] = {
            {0.32f, 0.00f, 0.50f, 0.14f},
            {0.50f, 0.14f, 0.68f, 0.00f},
            {0.12f, 0.22f, 0.88f, 0.22f},
            {0.88f, 0.22f, 0.12f, 1.00f},
            {0.12f, 1.00f, 0.88f, 1.00f}};
      return kStrokes;
    }
  default:
    // Unknown printable → short dash; control / empty → skip.
    if (c >= 33 && c != 127) {
      {
        static constexpr GlyphStroke kStrokes[] = {{0.15f, 0.5f, 0.85f, 0.5f}};
        return kStrokes;
      }
    }
    return {};

  }
}

uint8_t toByte(float v) {
  return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
}

Color withAlpha(Color c, float alpha) {
  return Color(c.r, c.g, c.b, toByte(alpha * 255.0f));
}

Color brightenTowardWhite(Color c, float towardWhite) {
  const float t = std::clamp(towardWhite, 0.0f, 1.0f);
  return Color(
      toByte(static_cast<float>(c.r) + (255.0f - static_cast<float>(c.r)) * t),
      toByte(static_cast<float>(c.g) + (255.0f - static_cast<float>(c.g)) * t),
      toByte(static_cast<float>(c.b) + (255.0f - static_cast<float>(c.b)) * t),
      c.a);
}

Color nearWhiteCore(Color base) {
  return Color(toByte(0.72f * 255.0f + 0.28f * static_cast<float>(base.r)),
               toByte(0.72f * 255.0f + 0.28f * static_cast<float>(base.g)),
               toByte(0.72f * 255.0f + 0.28f * static_cast<float>(base.b)),
               base.a);
}

constexpr float kTau = 6.28318530717958647692f;
constexpr int kUnitCircleLutSize = 128;

struct UnitCircleLut {
  float cosv[kUnitCircleLutSize];
  float sinv[kUnitCircleLutSize];

  UnitCircleLut() {
    for (int i = 0; i < kUnitCircleLutSize; ++i) {
      const float t =
          (static_cast<float>(i) / static_cast<float>(kUnitCircleLutSize)) *
          kTau;
      cosv[i] = std::cos(t);
      sinv[i] = std::sin(t);
    }
  }
};

const UnitCircleLut &unitCircleLut() {
  static const UnitCircleLut lut;
  return lut;
}

/** Unit-circle sample via LUT lerp (no per-call cos/sin). */
Vector2 unitCircleDir(float angleRad) {
  const UnitCircleLut &lut = unitCircleLut();
  float a = std::fmod(angleRad, kTau);
  if (a < 0.0f) {
    a += kTau;
  }
  const float idx =
      a * (static_cast<float>(kUnitCircleLutSize) / kTau);
  const int i0 =
      static_cast<int>(idx) & (kUnitCircleLutSize - 1); // 128 is power of 2
  const int i1 = (i0 + 1) & (kUnitCircleLutSize - 1);
  const float f = idx - std::floor(idx);
  return Vector2(lut.cosv[i0] + (lut.cosv[i1] - lut.cosv[i0]) * f,
                 lut.sinv[i0] + (lut.sinv[i1] - lut.sinv[i0]) * f);
}

/** Exact LUT vertex for full-circle segment i of `segments` (closed). */
Vector2 circleLutPoint(Vector2 center, float radius, int i, int segments) {
  const UnitCircleLut &lut = unitCircleLut();
  if (segments > 0 && (kUnitCircleLutSize % segments) == 0) {
    const int li =
        (i * (kUnitCircleLutSize / segments)) & (kUnitCircleLutSize - 1);
    return Vector2(center.x + lut.cosv[li] * radius,
                   center.y + lut.sinv[li] * radius);
  }
  const float angle =
      (static_cast<float>(i) / static_cast<float>(segments)) * kTau;
  const Vector2 d = unitCircleDir(angle);
  return Vector2(center.x + d.x * radius, center.y + d.y * radius);
}

} // namespace

struct VectorBatch::Impl {
  Renderer &renderer;
  std::vector<Vertex> vertices;
  Matrix4 transform = Matrix4::identity();
  bool isBegun = false;

  explicit Impl(Renderer &r) : renderer(r) {
    vertices.reserve(4096);
  }

  void appendQuad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color) {
    const float r = color.r / 255.0f;
    const float g = color.g / 255.0f;
    const float bCol = color.b / 255.0f;
    const float aCol = color.a / 255.0f;

    auto push = [&](Vector2 p) {
      vertices.push_back({p.x, p.y, 0.0f, 0.0f, r, g, bCol, aCol});
    };

    // Two triangles (TRIANGLELIST)
    push(a);
    push(b);
    push(c);

    push(c);
    push(b);
    push(d);
  }

  void appendLine(Vector2 p1, Vector2 p2, float thickness, Color color) {
    const float dx = p2.x - p1.x;
    const float dy = p2.y - p1.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6f || thickness <= 0.0f) {
      return;
    }

    const float half = thickness * 0.5f;
    const Vector2 n = Vector2(-dy / len, dx / len) * half;

    const Vector2 v0 = p1 - n;
    const Vector2 v1 = p1 + n;
    const Vector2 v2 = p2 - n;
    const Vector2 v3 = p2 + n;
    appendQuad(v0, v1, v2, v3, color);
  }

  void appendGlowLine(Vector2 p1, Vector2 p2, Color outerCol, Color midCol,
                      Color coreCol) {
    const float dx = p2.x - p1.x;
    const float dy = p2.y - p1.y;
    const float lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-12f) {
      return;
    }
    const float invLen = 1.0f / std::sqrt(lenSq);
    const Vector2 unitN(-dy * invLen, dx * invLen);

    auto emitBand = [&](float halfThickness, Color c) {
      const Vector2 n = unitN * halfThickness;
      appendQuad(p1 - n, p1 + n, p2 - n, p2 + n, c);
    };
    emitBand(2.75f, outerCol); // 5.5f
    emitBand(1.40f, midCol);   // 2.8f
    emitBand(0.70f, coreCol);  // 1.4f
  }

  void appendTriangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
    const float r = color.r / 255.0f;
    const float g = color.g / 255.0f;
    const float bCol = color.b / 255.0f;
    const float aCol = color.a / 255.0f;

    auto push = [&](Vector2 p) {
      vertices.push_back({p.x, p.y, 0.0f, 0.0f, r, g, bCol, aCol});
    };

    push(a);
    push(b);
    push(c);
  }
};

VectorBatch::VectorBatch(Renderer &renderer)
    : m_impl(std::make_unique<Impl>(renderer)) {}

VectorBatch::~VectorBatch() = default;

void VectorBatch::begin(const Camera2D &camera) {
  // If a previous layer forgot end(), isBegun stays true and every later begin()
  // was a no-op — wrong transform, stuck accumulation, apparent hang. Always
  // close an in-flight batch so begin() is reliable.
  if (m_impl->isBegun) {
    end();
  }

  int w = 0;
  int h = 0;
  m_impl->renderer.getWindowSizeInPixels(w, h);
  m_impl->transform =
      camera.getTransform(static_cast<float>(w), static_cast<float>(h));
  m_impl->vertices.clear();
  m_impl->isBegun = true;
}

bool VectorBatch::ensureSpace(size_t extra) {
  // Cap against both the absolute per-frame MAX and the ring slot bytes still
  // free after prior mid-frame flushes. Flushing a full MAX packet into an
  // already-spent slot was the "frame ring slot exhausted (600000 verts,
  // offset=1200000)" path.
  auto room = [this]() -> size_t {
    return std::min(Renderer::MAX_VERTICES_PER_FRAME,
                    m_impl->renderer.remainingVertexCapacity());
  };
  if (m_impl->vertices.size() + extra > room()) {
    flush();
  }
  return m_impl->vertices.size() + extra <= room();
}

void VectorBatch::drawLine(Vector2 p1, Vector2 p2, float thickness,
                           Color color) {
  if (!m_impl->isBegun) {
    return;
  }

  if (!ensureSpace(6)) {
    return;
  }
  m_impl->appendLine(p1, p2, thickness, color);
}

void VectorBatch::drawPolyline(const Vector2 *points, size_t count,
                               float thickness, Color color, bool closed) {
  if (!m_impl->isBegun || points == nullptr || count < 2) {
    return;
  }

  const size_t segmentCount = closed ? count : (count - 1);
  for (size_t i = 0; i < segmentCount; ++i) {
    const Vector2 &a = points[i];
    const Vector2 &b = points[(i + 1) % count];
    drawLine(a, b, thickness, color);
  }
}

void VectorBatch::drawPolyline(const std::vector<Vector2> &points,
                               float thickness, Color color, bool closed) {
  drawPolyline(points.data(), points.size(), thickness, color, closed);
}

void VectorBatch::drawCircle(Vector2 center, float radius, float thickness,
                             Color color, int segments) {
  if (!m_impl->isBegun || radius <= 0.0f || segments < 3) {
    return;
  }

  // Emit chords directly from the unit-circle LUT — no temp vector, no cos/sin.
  Vector2 prev = circleLutPoint(center, radius, 0, segments);
  for (int i = 1; i < segments; ++i) {
    const Vector2 next = circleLutPoint(center, radius, i, segments);
    drawLine(prev, next, thickness, color);
    prev = next;
  }
  drawLine(prev, circleLutPoint(center, radius, 0, segments), thickness, color);
}

void VectorBatch::drawPoint(Vector2 pos, Color color) {
  if (!m_impl->isBegun) {
    return;
  }

  // 2×2 axis-aligned quad so single pixels stay visible under bloom/AA.
  constexpr float kHalf = 1.0f;
  const Vector2 a(pos.x - kHalf, pos.y - kHalf);
  const Vector2 b(pos.x + kHalf, pos.y - kHalf);
  const Vector2 c(pos.x - kHalf, pos.y + kHalf);
  const Vector2 d(pos.x + kHalf, pos.y + kHalf);

  if (!ensureSpace(6)) {
    return;
  }
  m_impl->appendQuad(a, b, c, d, color);
}

void VectorBatch::drawParticle(Vector2 pos, float size, Color color) {
  if (!m_impl->isBegun || size <= 0.0f) {
    return;
  }

  const float half = size * 0.5f;
  const Vector2 a(pos.x - half, pos.y - half);
  const Vector2 b(pos.x + half, pos.y - half);
  const Vector2 c(pos.x - half, pos.y + half);
  const Vector2 d(pos.x + half, pos.y + half);

  if (!ensureSpace(6)) {
    return;
  }
  m_impl->appendQuad(a, b, c, d, color);
}

void VectorBatch::drawArc(Vector2 center, float radius, float startAngle,
                          float endAngle, float thickness, Color color,
                          int segments) {
  if (!m_impl->isBegun || radius <= 0.0f || thickness <= 0.0f || segments < 1) {
    return;
  }

  // LUT-sampled arc chords — no temporary std::vector allocation.
  const Vector2 d0 = unitCircleDir(startAngle);
  Vector2 prev(center.x + d0.x * radius, center.y + d0.y * radius);
  for (int i = 1; i <= segments; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(segments);
    const float angle = startAngle + (endAngle - startAngle) * t;
    const Vector2 d = unitCircleDir(angle);
    const Vector2 next(center.x + d.x * radius, center.y + d.y * radius);
    drawLine(prev, next, thickness, color);
    prev = next;
  }
}

void VectorBatch::fillPieSector(Vector2 center, float radius, float startAngle,
                                float endAngle, Color color, int segments) {
  if (!m_impl->isBegun || radius <= 0.0f || segments < 1) {
    return;
  }

  const Vector2 d0 = unitCircleDir(startAngle);
  Vector2 prev(center.x + d0.x * radius, center.y + d0.y * radius);
  for (int i = 1; i <= segments; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(segments);
    const float angle = startAngle + (endAngle - startAngle) * t;
    const Vector2 d = unitCircleDir(angle);
    const Vector2 next(center.x + d.x * radius, center.y + d.y * radius);
    if (!ensureSpace(3)) {
      return;
    }
    m_impl->appendTriangle(center, prev, next, color);
    prev = next;
  }
}

void VectorBatch::fillCircle(Vector2 center, float radius, Color color,
                             int segments) {
  if (!m_impl->isBegun || radius <= 0.0f || segments < 3) {
    return;
  }

  fillPieSector(center, radius, 0.0f, kTau, color, segments);
}

void VectorBatch::drawRect(Vector2 min, Vector2 max, float thickness,
                           Color color) {
  if (!m_impl->isBegun || thickness <= 0.0f) {
    return;
  }

  const Vector2 tl(min.x, min.y);
  const Vector2 tr(max.x, min.y);
  const Vector2 br(max.x, max.y);
  const Vector2 bl(min.x, max.y);
  drawLine(tl, tr, thickness, color);
  drawLine(tr, br, thickness, color);
  drawLine(br, bl, thickness, color);
  drawLine(bl, tl, thickness, color);
}

void VectorBatch::fillRect(Vector2 min, Vector2 max, Color color) {
  if (!m_impl->isBegun) {
    return;
  }

  const Vector2 a(min.x, min.y);
  const Vector2 b(max.x, min.y);
  const Vector2 c(min.x, max.y);
  const Vector2 d(max.x, max.y);

  if (!ensureSpace(6)) {
    return;
  }
  m_impl->appendQuad(a, b, c, d, color);
}

void VectorBatch::drawTriangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
  if (!m_impl->isBegun) {
    return;
  }

  if (!ensureSpace(3)) {
    return;
  }
  m_impl->appendTriangle(a, b, c, color);
}

void VectorBatch::fillPolygon(const Vector2 *points, size_t count, Color color) {
  if (!m_impl->isBegun || points == nullptr || count < 3) {
    return;
  }

  // Fan triangulation from points[0].
  for (size_t i = 1; i + 1 < count; ++i) {
    if (!ensureSpace(3)) {
      return;
    }
    m_impl->appendTriangle(points[0], points[i], points[i + 1], color);
  }
}

void VectorBatch::fillPolygon(const std::vector<Vector2> &points, Color color) {
  fillPolygon(points.data(), points.size(), color);
}

void VectorBatch::drawVectorGlyph(char c, const Vector2 &pos, float scale,
                                  Color color, bool glow) {
  if (!m_impl->isBegun || scale <= 0.0f) {
    return;
  }

  const auto strokes =
      getGlyphStrokes(static_cast<uint32_t>(static_cast<unsigned char>(c)));
  if (glow) {
    const float a = static_cast<float>(color.a) / 255.0f;
    const Color outerCol = withAlpha(color, 0.18f * a);
    const Color midCol = withAlpha(brightenTowardWhite(color, 0.35f), 0.48f * a);
    const Color coreCol = nearWhiteCore(color);
    for (const auto &s : strokes) {
      const Vector2 p1(pos.x + s.x1 * scale, pos.y + s.y1 * scale);
      const Vector2 p2(pos.x + s.x2 * scale, pos.y + s.y2 * scale);
      if (!ensureSpace(18)) {
        return;
      }
      m_impl->appendGlowLine(p1, p2, outerCol, midCol, coreCol);
    }
  } else {
    for (const auto &s : strokes) {
      const Vector2 p1(pos.x + s.x1 * scale, pos.y + s.y1 * scale);
      const Vector2 p2(pos.x + s.x2 * scale, pos.y + s.y2 * scale);
      drawLine(p1, p2, 1.5f, color);
    }
  }
}

void VectorBatch::drawVectorText(std::string_view text, const Vector2 &pos,
                                 float scale, Color color, float letterSpacing,
                                 bool glow) {
  if (!m_impl->isBegun || scale <= 0.0f) {
    return;
  }

  const float a = static_cast<float>(color.a) / 255.0f;
  const Color outerCol = glow ? withAlpha(color, 0.18f * a) : color;
  const Color midCol =
      glow ? withAlpha(brightenTowardWhite(color, 0.35f), 0.48f * a) : color;
  const Color coreCol = glow ? nearWhiteCore(color) : color;

  Vector2 current = pos;
  size_t i = 0;
  while (i < text.size()) {
    const uint32_t cp = nextUtf8Codepoint(text, i);
    if (cp == '\n') {
      current.x = pos.x;
      current.y += scale * 1.45f;
      continue;
    }
    if (cp == ' ') {
      // Full glyph advance so space-padded columns stay monospace-aligned.
      current.x += scale * letterSpacing;
      continue;
    }
    const auto strokes = getGlyphStrokes(cp);
    if (glow) {
      for (const auto &s : strokes) {
        const Vector2 p1(current.x + s.x1 * scale, current.y + s.y1 * scale);
        const Vector2 p2(current.x + s.x2 * scale, current.y + s.y2 * scale);
        if (!ensureSpace(18)) {
          return;
        }
        m_impl->appendGlowLine(p1, p2, outerCol, midCol, coreCol);
      }
    } else {
      for (const auto &s : strokes) {
        const Vector2 p1(current.x + s.x1 * scale, current.y + s.y1 * scale);
        const Vector2 p2(current.x + s.x2 * scale, current.y + s.y2 * scale);
        drawLine(p1, p2, 1.5f, color);
      }
    }
    current.x += scale * letterSpacing;
  }
}

float VectorBatch::getTextWidth(std::string_view text, float scale,
                                float letterSpacing) const noexcept {
  float width = 0.0f;
  float lineW = 0.0f;
  size_t i = 0;
  while (i < text.size()) {
    const uint32_t cp = nextUtf8Codepoint(text, i);
    if (cp == '\n') {
      width = std::max(width, lineW);
      lineW = 0.0f;
      continue;
    }
    lineW += scale * letterSpacing;
  }
  return std::max(width, lineW);
}

void VectorBatch::end() {
  if (!m_impl->isBegun) {
    return;
  }

  flush();
  m_impl->isBegun = false;
  m_impl->vertices.clear();
  m_impl->transform = Matrix4::identity();
}

void VectorBatch::flush() {
  if (m_impl->vertices.empty()) {
    return;
  }

  m_impl->renderer.drawVectorBatched(m_impl->vertices.data(),
                                     m_impl->vertices.size(),
                                     m_impl->transform);
  m_impl->vertices.clear();
}

} // namespace thengine
