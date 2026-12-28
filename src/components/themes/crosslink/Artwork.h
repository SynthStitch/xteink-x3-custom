#pragma once

#include <GfxRenderer.h>
#include "CrossLinkTheme.h"

namespace CrossLink {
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
