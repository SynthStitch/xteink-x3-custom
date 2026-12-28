#pragma once

#include <string>
#include "components/themes/fengyan/FengyanTheme.h"

namespace CrossLink {
constexpr int cardTop = 150;
constexpr int footerHeight = 88;
constexpr ThemeMetrics metrics = [] {
  auto m = FengyanMetrics::values;
  m.homeRecentBooksCount = 4;
  return m;
}();

enum class Tab { Books, History, Transfer, Settings, Count };
// Same order as scripts/generate_crosslink_icons.py.
enum class Icon { Book, Shelf, Transfer, Sliders, Display, Buttons, Clock, Gear, Wifi, Hotspot, Bluetooth, Cloud, Notes,
                  History, Computer, Capsule, Catalog, Count };
struct Dashboard {
  std::string tasks[5];
  int goal = 30;
  int date = 0;
  int temperature = 0, high = 0, low = 0;
};

struct Row {
  Icon icon;
  const char* title;
  const char* subtitle;
};
}  // namespace CrossLink

// All CrossLink designs use the same content geometry and the existing reader/SD theme primitives.
class CrossLinkTheme final : public FengyanTheme {
  const bool pixel;
  const bool sigil;
  const bool y2k;
  void icon(const GfxRenderer& r, CrossLink::Icon id, int x, int y, bool ink = true, int size = 32) const;
  void drawListSelection(const GfxRenderer& r, Rect box) const override;
  void frame(const GfxRenderer& r, Rect box, bool selected) const;
  void cover(const GfxRenderer& r, const RecentBook& book, int x, int y, int width, int height) const;
  void status(const GfxRenderer& r, Rect box, const char* title) const;

 public:
  enum class Style { Classic, Pixel, Sigil, Y2K };
  explicit CrossLinkTheme(Style style) : pixel(style == Style::Pixel), sigil(style == Style::Sigil), y2k(style == Style::Y2K) {}
  void drawHeader(const GfxRenderer& r, Rect box, const char* title) const override;
  void drawButtonHints(GfxRenderer& r, const char* a, const char* b, const char* c, const char* d,
                       bool force = false) const override;
  void drawTabs(const GfxRenderer& r, CrossLink::Tab active, bool focused, const char* title) const;
  void drawRows(const GfxRenderer& r, const CrossLink::Row* rows, int count, int selected) const;
  void drawShelf(const GfxRenderer& r, const std::vector<RecentBook>& books, int selected, bool stats,
                 const char* last, const char* total) const;
  void drawHome(const GfxRenderer& r, const CrossLink::Dashboard& data, int seconds, int selected) const;
  void drawBooks(const GfxRenderer& r, const std::vector<RecentBook>& books, int selected, const char* quote,
                 const char* last, const char* total) const;
};
