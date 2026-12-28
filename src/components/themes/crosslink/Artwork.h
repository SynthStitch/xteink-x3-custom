#pragma once

#include <GfxRenderer.h>
#include <algorithm>
#include <cstdlib>
#include "CrossLinkTheme.h"

namespace CrossLink {
// A 16 x 16 grid. Classic strokes join at screen resolution, Pixel uses solid square dots.
inline void icon(const GfxRenderer& r, Icon id, int x, int y, bool pixel, bool ink = true, int scale = 2) {
  auto line = [&](int a, int b, int c, int d) {
    const int unit = pixel ? scale : 1;
    const int dx = (c - a) * scale / unit, dy = (d - b) * scale / unit;
    const int steps = std::max(1, std::max(abs(dx), abs(dy)));
    for (int i = 0; i <= steps; ++i)
      r.fillRect(x + a * scale + dx * i / steps * unit, y + b * scale + dy * i / steps * unit, scale, scale, ink);
  };
  auto box = [&](int a, int b, int c, int d) {
    line(a, b, c, b);
    line(c, b, c, d);
    line(c, d, a, d);
    line(a, d, a, b);
  };
  switch (id) {
    case Icon::Book:
      for (int side : {0, 1}) {
        const int a = side ? 15 : 1, b = side ? 10 : 6;
        line(a, 2, b, 2);
        line(b, 2, 8, 4);
        line(a, 2, a, 13);
        line(a, 13, b, 13);
        line(b, 13, 8, 15);
      }
      line(8, 4, 8, 15);
      break;
    case Icon::Shelf:
      box(1, 1, 5, 14);
      box(5, 4, 9, 14);
      line(1, 4, 5, 4);
      line(5, 11, 9, 11);
      line(9, 3, 12, 2);
      line(12, 2, 15, 13);
      line(15, 13, 12, 14);
      line(12, 14, 9, 3);
      break;
    case Icon::Cast:
      line(1, 5, 1, 2);
      line(1, 2, 15, 2);
      line(15, 2, 15, 13);
      line(15, 13, 11, 13);
      line(1, 7, 5, 8);
      line(5, 8, 8, 11);
      line(8, 11, 9, 14);
      line(1, 10, 4, 11);
      line(4, 11, 5, 14);
      box(1, 13, 2, 14);
      break;
    case Icon::Sliders:
      for (int i = 0; i < 3; i++) {
        int a = i == 1 ? 10 : 4 + i, b = 3 + i * 5;
        line(1, b, a - 2, b);
        box(a - 2, b - 1, a + 2, b + 1);
        line(a + 2, b, 15, b);
      }
      break;
    case Icon::Display:
      box(1, 2, 15, 12);
      line(5, 15, 11, 15);
      line(8, 12, 8, 15);
      line(4, 9, 7, 6);
      line(7, 6, 10, 9);
      line(10, 9, 12, 7);
      break;
    case Icon::Buttons:
      box(1, 3, 15, 13);
      box(3, 6, 7, 10);
      box(10, 6, 13, 10);
      break;
    case Icon::Clock:
      line(5, 1, 11, 1);
      line(11, 1, 15, 5);
      line(15, 5, 15, 11);
      line(15, 11, 11, 15);
      line(11, 15, 5, 15);
      line(5, 15, 1, 11);
      line(1, 11, 1, 5);
      line(1, 5, 5, 1);
      line(8, 4, 8, 8);
      line(8, 8, 11, 10);
      break;
    case Icon::Gear:
      box(3, 3, 13, 13);
      box(6, 6, 10, 10);
      for (int a : {5, 8, 11}) {
        line(a, 1, a, 3);
        line(a, 13, a, 15);
        line(1, a, 3, a);
        line(13, a, 15, a);
      }
      break;
    case Icon::Wifi:
      for (int i = 0; i < 3; i++) {
        const int b = 2 + i * 4;
        line(1 + i * 2, b + 2, 6 + i, b);
        line(6 + i, b, 10 - i, b);
        line(10 - i, b, 15 - i * 2, b + 2);
      }
      line(8, 14, 8, 15);
      break;
    case Icon::Hotspot:
      line(3, 2, 1, 5);
      line(1, 5, 1, 10);
      line(1, 10, 3, 13);
      line(13, 2, 15, 5);
      line(15, 5, 15, 10);
      line(15, 10, 13, 13);
      box(6, 5, 10, 9);
      line(8, 9, 8, 15);
      break;
    case Icon::Bluetooth:
      line(4, 4, 12, 11);
      line(12, 11, 8, 15);
      line(8, 15, 8, 1);
      line(8, 1, 12, 5);
      line(12, 5, 4, 12);
      break;
    case Icon::Cloud:
      line(1, 12, 1, 8);
      line(1, 8, 4, 6);
      line(4, 6, 6, 3);
      line(6, 3, 10, 3);
      line(10, 3, 13, 7);
      line(13, 7, 15, 8);
      line(15, 8, 15, 12);
      line(1, 12, 4, 12);
      line(12, 12, 15, 12);
      line(8, 7, 8, 15);
      line(5, 12, 8, 15);
      line(11, 12, 8, 15);
      break;
    case Icon::Notes:
      box(2, 1, 14, 15);
      line(5, 1, 5, 15);
      line(8, 5, 11, 5);
      line(8, 8, 11, 8);
      break;
  }
}

// Spiral notebook, slanted statistics volume and open pages.
inline void shelfTool(const GfxRenderer& r, int index, int x, int y, bool ink) {
  static constexpr uint16_t sprite[][16] = {
    {0x1ff8,0x300c,0x67e6,0x2806,0x6806,0x2806,0x6806,0x2806,
     0x6806,0x2806,0x67e6,0x3006,0x1ffc,0x100c,0x0ff8,0},
    {0x0ffc,0x1ffc,0x1f7e,0x3e7e,0x3d76,0x7876,0x7776,0x7ff6,
     0xffee,0x801e,0xffdc,0x803c,0xfff8,0x0030,0,0},
    {0x300c,0x4812,0x4422,0xc3c3,0xc183,0xc183,0xc183,0xc183,
     0xc183,0xc183,0xf18f,0xb5ad,0x8ff1,0x7ffe,0x0ff0,0}
  };
  for (int j = 0; j < 16; ++j)
    for (int i = 0; i < 16; ++i)
      if (sprite[index][j] & (0x8000 >> i)) r.fillRect(x + i * 3, y + j * 3, 3, 3, ink);
}

// Micro lettering for the Pixel masthead. Body text always uses the multilingual UI font.
inline void wordmark(const GfxRenderer& r, int x, int y, const char* name, bool ink = true, int scale = 3) {
  // clang-format off
  static constexpr uint8_t glyphs[][5] = {
    {30,5,5,5,30}, {31,21,21,21,10}, {14,17,17,17,17}, {31,17,17,17,14},
    {31,21,21,21,17}, {31,5,5,5,1}, {14,17,21,21,29}, {31,4,4,4,31},
    {17,17,31,17,17}, {8,16,16,16,15}, {31,4,10,17,17}, {31,16,16,16,16},
    {31,2,4,2,31}, {31,2,4,8,31}, {14,17,17,17,14}, {31,5,5,5,2},
    {14,17,17,9,22}, {31,5,5,13,18}, {18,21,21,21,9}, {1,1,31,1,1},
    {15,16,16,16,15}, {7,8,16,8,7}, {31,8,4,8,31}, {17,10,4,10,17},
    {1,2,28,2,1}, {17,25,21,19,17}
  };
  // clang-format on
  for (; *name; name++, x += scale * 6) {
    const int ch = (*name | 32) - 'a';
    if (ch < 0 || ch >= 26) continue;
    for (int i = 0; i < 5; i++)
      for (int j = 0; j < 5; j++)
        if (glyphs[ch][i] & (1 << j)) r.fillRect(x + i * scale, y + j * 3, scale, 3, ink);
  }
}
}  // namespace CrossLink
