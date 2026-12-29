#pragma once

#include <GfxRenderer.h>
#include <algorithm>
#include <cmath>

namespace CrossLink {
namespace Tech {
inline void cross(const GfxRenderer& r, int x, int y, int size = 5) {
  r.fillRect(x - size, y, 2 * size + 1, 1);
  r.fillRect(x, y - size, 1, 2 * size + 1);
}

inline void stripes(const GfxRenderer& r, int x, int y, int w, int h, bool ink = true) {
  for (int j = 0; j < h; ++j)
    for (int i = (h - j) % 10; i + 5 <= w; i += 10) r.fillRect(x + i, y + j, 5, 1, ink);
}

inline void box(const GfxRenderer& r, int x, int y, int w, int h, bool selected = false) {
  r.drawRect(x, y, w, h, selected ? 3 : 1, true);
  for (int dx : {0, w - 1})
    for (int dy : {0, h - 1}) cross(r, x + dx, y + dy, 4);
}

inline void block(const GfxRenderer& r, int x, int y, int w, int h) {
  r.fillRect(x, y, w, h - 13);
  for (int j = 0; j < 13; ++j) r.fillRect(x, y + h - 13 + j, w - j - 1, 1);
}

// Clipped label stock with diagonal registration marks along opposite edges.
inline void shortcutLabel(const GfxRenderer& r, int x, int y, int w, int h, bool selected) {
  for (int row = 0; row < h; ++row) {
    const int inset = std::max(0, 8 - std::min(row, h - 1 - row));
    if (selected || row == 0 || row == h - 1) {
      r.fillRect(x + inset, y + row, w - 2 * inset, 1);
    } else {
      r.fillRect(x + inset, y + row, 2, 1);
      r.fillRect(x + w - inset - 2, y + row, 2, 1);
    }
  }
  stripes(r, x + 12, y + 2, 28, 5, !selected);
  stripes(r, x + w - 40, y + h - 7, 28, 5, !selected);
}

// Orthographic sphere tilted about the screen normal. Only the near meridians
// are drawn, so the grid remains open on a one-bit display.
inline void globe(const GfxRenderer& r, int x, int y, int radius) {
  auto dot = [&](int a, int b) {
    r.fillRect(x + (12 * a - 5 * b) / 13, y + (5 * a + 12 * b) / 13, 2, 2);
  };
  for (int i = -radius; i <= radius; ++i) {
    const int span = int(std::sqrt(float(radius * radius - i * i)));
    for (int longitude : {-100, -92, -71, -38, 0, 38, 71, 92, 100}) dot(span * longitude / 100, i);
    dot(i, span);
    dot(i, -span);
  }
  for (int lat : {-94, -78, -56, -29, 0, 29, 56, 78, 94}) {
    const int b = radius * lat / 100;
    const int span = int(std::sqrt(float(radius * radius - b * b)));
    for (int a = -span; a <= span; ++a) dot(a, b + (span * span - a * a) / (6 * radius));
  }
}

// Seven-segment numerals with mitred ends. The final mask is the unset clock.
inline void clockFace(const GfxRenderer& r, int hour, int minute) {
  constexpr uint8_t masks[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x40};
  const int digits[] = {hour / 10, hour % 10, minute / 10, minute % 10};
  for (int i = 0; i < 4; ++i) {
    const int x = 46 + i * 55 + (i >= 2 ? 24 : 0);
    const int mask = masks[hour < 0 ? 10 : digits[i]];
    for (int j = 0; j < 9; ++j) {
      const int cut = std::abs(j - 4);
      auto across = [&](int y) { r.fillRect(x + 5 + cut, y + j, 36 - 2 * cut, 1); };
      auto upright = [&](int dx, int y) { r.fillRect(x + dx + j, y + cut, 1, 26 - 2 * cut); };
      if (mask & 1) across(178);
      if (mask & 2) upright(37, 183);
      if (mask & 4) upright(37, 211);
      if (mask & 8) across(233);
      if (mask & 16) upright(0, 211);
      if (mask & 32) upright(0, 183);
      if (mask & 64) across(206);
    }
  }
  r.fillRect(158, 193, 10, 10);
  r.fillRect(158, 217, 10, 10);
}

inline void ruler(const GfxRenderer& r, int x, int y, int w) {
  r.fillRect(x, y, w, 1);
  for (int i = 0; i < w; i += 8) {
    const int h = i % 40 ? 5 : 12;
    r.fillRect(x + i, y - h, 2, h);
  }
}

inline void barcode(const GfxRenderer& r, int x, int y, int width, int h) {
  constexpr int bars[] = {2, 5, 1, 3, 6, 2, 1, 4, 2, 1, 7, 3, 1};
  for (int i = 0, n = 0; i + 7 < width; ++n) {
    const int w = bars[n % 13];
    r.fillRect(x + i, y, w, h);
    i += w + 2 + n % 3;
  }
}

inline void dots(const GfxRenderer& r, int x, int y, int w, int h) {
  for (int i = 0; i + 4 < w; i += 6)
    for (int j = 0; j + 4 < h; j += 6) {
      const int size = 1 + (i + j) * 4 / (w + h);
      r.fillRect(x + i, y + j, size, size);
    }
}
}  // namespace Tech
}  // namespace CrossLink
