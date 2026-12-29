#include "CrossLinkTheme.h"

#include <GfxRenderer.h>
#include <SDCardManager.h>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <iterator>
#include "Artwork.h"
#include "Icons.h"
#include "SigilArt.h"
#include "Y2K.h"
#include "I18n.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "fontIds.h"

using namespace CrossLink;
namespace {
constexpr int margin = 16;

// Draw packed ink only, so the two sides of a crest can share the same flash data.
template <int Width, size_t N>
void stamp(const GfxRenderer& r, const uint8_t (&bits)[N], int x, int y, bool mirror = false, int step = 1) {
  static_assert(Width % 8 == 0 && N % (Width / 8) == 0);
  for (int j = 0; j < int(N * 8 / Width); j += step) {
    for (int i = 0; i < Width; i += step) {
      if (bits[(j * Width + i) / 8] & (128 >> (i % 8))) {
        r.fillRect(x + (mirror ? Width - 1 - i : i) / step, y + j / step, 1, 1);
      }
    }
  }
}

void diamond(const GfxRenderer& r, int x, int y, int size, bool ink = true) {
  for (int i = -size; i <= size; ++i) {
    const int half = (size - std::abs(i)) / 2;
    r.fillRect(x - half, y + i, 2 * half + 1, 1, ink);
  }
}

void blade(const GfxRenderer& r, int x, int y, int width, int height) {
  for (int j = 0; j < height; ++j) {
    const int d = std::abs(2 * j - height);
    const int inset = d * d / (height * 3);
    r.fillRect(x + inset, y + j, width - inset * 2, 1);
  }
}

void text(const GfxRenderer& r, int x, int y, int width, const char* label, bool ink = true, bool center = false) {
  const auto s = r.truncatedText(UI_10_FONT_ID, label, width);
  if (center) x += (width - r.getTextWidth(UI_10_FONT_ID, s.c_str())) / 2;
  r.drawText(UI_10_FONT_ID, x, y, s.c_str(), ink);
}

void hatch(const GfxRenderer& r, int x, int y, int w, int h) {
  for (int j = 0; j < h; j += 2)
    for (int i = (j & 2); i < w - 1; i += 4) r.fillRect(x + i, y + j, 2, 2);
}

void progress(const GfxRenderer& r, int x, int y, int w, int percent) {
  r.drawRect(x, y, w, 9);
  const int fill = (w - 4) * std::clamp(percent, 0, 100) / 100;
  if (fill) r.fillRect(x + 2, y + 2, fill, 5);
}

void shelf(const GfxRenderer& r, int y) {
  const int width = r.getScreenWidth() - 2 * margin;
  for (int i = 0; i < 12; ++i) {
    r.fillRect(margin + i, y - i, 2, 1);
    r.fillRect(margin + width - i - 2, y - i, 2, 1);
  }
  r.drawRect(margin, y, width, 12, 2, true);
  hatch(r, margin + 10, y + 13, width - 20, 6);
}
}  // namespace

// Each design has its own icon family. Sizes are 32 and 48, plus 80 for Book.
void CrossLinkTheme::icon(const GfxRenderer& r, Icon id, int x, int y, bool ink, int size) const {
  const int n = static_cast<int>(id);
  static_assert(std::size(Icons::pixel16) == static_cast<size_t>(Icon::Count));
  const uint8_t* bits;
  if (pixel)
    bits = Icons::pixel16[n];
  else if (size == 80)
    bits = sigil ? Icons::sigil80[0] : y2k ? Icons::y2k80[0] : Icons::classic80[0];
  else if (size == 48)
    bits = sigil ? Icons::sigil48[n] : y2k ? Icons::y2k48[n] : Icons::classic48[n];
  else
    bits = sigil ? Icons::sigil32[n] : y2k ? Icons::y2k32[n] : Icons::classic32[n];
  const int grid = pixel ? 16 : size;
  const int dot = size / grid;
  auto set = [&](int i, int j) { return bits[(j * grid + i) / 8] & (128 >> (i % 8)); };
  for (int j = 0; j < grid; ++j) {
    for (int i = 0; i < grid; ++i) {
      const int start = i;
      while (i < grid && set(i, j)) ++i;
      if (i > start) r.fillRect(x + start * dot, y + j * dot, (i - start) * dot, dot, ink);
    }
  }
}

void CrossLinkTheme::frame(const GfxRenderer& r, Rect b, bool selected) const {
  if (y2k) {
    Tech::box(r, b.x, b.y, b.width, b.height, selected);
  } else if (sigil) {
    r.drawRect(b.x, b.y, b.width, b.height, selected ? 3 : 1, true);
    diamond(r, b.x, b.y + b.height / 2, 9);
    diamond(r, b.x + b.width - 1, b.y + b.height / 2, 9);
  } else if (pixel) {
    r.drawRect(b.x, b.y, b.width, b.height, selected ? 4 : 2, true);
    r.fillRect(b.x + 4, b.y + b.height + 1, b.width, 4);
    r.fillRect(b.x + b.width + 1, b.y + 4, 4, b.height);
  } else {
    r.drawRoundedRect(b.x, b.y, b.width, b.height, selected ? 3 : 1, 9, true);
  }
}

void CrossLinkTheme::status(const GfxRenderer& r, Rect b, const char* title) const {
  const bool percent = SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_ALWAYS;
  const int battery = b.x + b.width - margin - (percent ? 116 : 30);
  drawBattery(r, Rect{battery, b.y + 1, 28, 18}, percent);
  time_t now = time(nullptr);
  struct tm local{};
  int end = battery - 10;
  if (localtime_r(&now, &local) && local.tm_year >= 120) {
    char clock[6];
    strftime(clock, sizeof(clock), "%H:%M", &local);
    end -= r.getTextWidth(SMALL_FONT_ID, clock);
    r.drawText(SMALL_FONT_ID, end, b.y, clock);
    end -= 12;
  }
  if (title)
    text(r, b.x + margin, b.y, end - b.x - margin, title);
  else if (y2k) {
    Tech::stripes(r, margin, 12, 55, 21);
    text(r, 80, b.y, end - 80, L3("Y2K / CrossLink", "Y2K / CrossLink", "Y2K / CrossLink"));
  } else if (sigil)
    text(r, margin, b.y, end - margin, L3("赛博符文", "賽博符文", "C Y B E R   S I G I L"));
  else if (pixel)
    wordmark(r, b.x + margin, b.y + 11, L3("CrossLink", "CrossLink", "CrossLink"));
  else
    text(r, b.x + margin, b.y, end - b.x - margin, L3("CrossLink", "CrossLink", "CrossLink"));
}

void CrossLinkTheme::drawHeader(const GfxRenderer& r, Rect b, const char* title) const {
  status(r, b, title);
  if (y2k)
    Tech::stripes(r, b.x + margin, b.y + b.height - 6, b.width - 2 * margin, 6);
  else if (pixel)
    hatch(r, b.x + margin, b.y + b.height - 5, b.width - margin * 2, 4);
  else
    r.fillRect(b.x + margin, b.y + b.height - 2, b.width - margin * 2, 1);
}

void CrossLinkTheme::drawTabs(const GfxRenderer& r, Tab active, bool focused, const char* title) const {
  const int width = r.getScreenWidth();
  status(r, Rect{0, 4, width, 40}, nullptr);
  const int span = (width - 2 * margin) / 4;
  constexpr Icon symbols[] = {Icon::Book, Icon::History, Icon::Transfer, Icon::Sliders};
  for (int i = 0; i < 4; i++) {
    const int x = margin + i * span;
    const bool current = i == static_cast<int>(active);
    if (y2k) {
      if (current) Tech::block(r, x, 46, span - 4, 49);
      else r.drawRect(x, 46, span - 4, 49);
      char number[3];
      snprintf(number, sizeof(number), "%02d", i + 1);
      text(r, x + 7, 52, 41, number, !current);
      icon(r, symbols[i], x + 64, 54, !current);
      if (current && focused) r.fillRect(x + 6, 87, 38, 4, false);
      continue;
    }
    if (sigil) {
      if (current) blade(r, x + 5, 46, span - 10, 49);
      else r.fillRect(x + 18, 94, span - 36, 1);
      diamond(r, x + 2, 70, 10);
      if (i == 3) diamond(r, width - margin - 2, 70, 10);
    } else if (pixel) {
      if (current) {
        r.fillRect(x + 3, 46, span - 7, 50);
        hatch(r, x + 8, 96, span - 17, 6);
      } else {
        r.drawRect(x + 3, 46, span - 8, 49, 2, true);
        r.fillRect(x + 7, 96, span - 8, 3);
      }
    } else {
      // An open bottom edge connects the active folio tab to its page.
      for (int j = 0; j < 48; j++) {
        int left = x + (47 - j) / 8 + (j < 4 ? 4 - j : 0);
        int right = x + span - 19 + j / 3 - (j < 4 ? 4 - j : 0);
        if (!current || j < 2)
          r.fillRect(left, 46 + j, right - left, 1);
        else {
          r.fillRect(left, 46 + j, 2, 1);
          r.fillRect(right - 2, 46 + j, 2, 1);
        }
      }
      if (!current) r.fillRect(x, 92, span, 2);
    }
    icon(r, symbols[i], x + span / 2 - (pixel || sigil ? 16 : 20), 54, current != (pixel || sigil));
    if (current && focused) r.fillRect(x + span / 2 - 26, 88, 48, 5, !(pixel || sigil));
  }
  if (y2k && !focused) {
    text(r, margin, 104, 320, title);
    Tech::barcode(r, 354, 111, 130, 24);
    Tech::cross(r, 502, 123, 9);
  } else if (sigil && !focused) {
    const auto fitted = r.truncatedText(UI_10_FONT_ID, title, 280);
    text(r, 124, 105, width - 248, fitted.c_str(), true, true);
    r.fillRect(22, 124, 88, 1);
    r.fillRect(width - 110, 124, 88, 1);
    diamond(r, 110, 124, 8);
    diamond(r, width - 110, 124, 8);
  } else text(r, margin, 105, width - 2 * margin, title);
  if (focused) {
    const auto label = L3("切换标签", "切換標籤", "Switch tab");
    const int w = r.getTextWidth(UI_10_FONT_ID, label) + 20;
    r.fillRect(width - margin - w, 105, w, 37);
    text(r, width - margin - w, 105, w, label, false, true);
  }
  if (pixel) {
    const std::string version =
        std::string(L3("CrossLink Pixel", "CrossLink Pixel", "CrossLink Pixel")) + "  " + CROSSPOINT_VERSION;
    text(r, margin, r.getScreenHeight() - 80, width - 2 * margin, version.c_str(), true, true);
  }
}

void CrossLinkTheme::drawButtonHints(GfxRenderer& r, const char* a, const char* b, const char* c, const char* d,
                                     bool force) const {
  if (!force && !SETTINGS.buttonHintsEnabled) return;
  const auto old = r.getOrientation();
  r.setOrientation(GfxRenderer::Portrait);
  const int y = r.getScreenHeight() - 40;
  const int w = (r.getScreenWidth() - 96) / 4;
  const char* labels[] = {a, b, c, d};
  for (int i = 0; i < 4; i++) {
    const char* s = labels[i];
    if (!s || !*s) continue;
    const int x = 32 + i * w + (i >= 2 ? 32 : 0);
    const int mid = x + w / 2;
    if (y2k)
      r.fillRect(x + 1, y, w - 2, 39);
    else if (sigil && (strcmp(s, L(Str::kBack)) == 0 || r.getTextWidth(UI_10_FONT_ID, s) <= w - 28))
      blade(r, x, y, w, 39);
    else if (pixel)
      r.fillRect(x + 1, y, w - 2, 38);
    else
      r.fillRoundedRect(x, y, w, 40, 8, i % 2 == 0, i % 2 == 1, false, false, Color::Black);
    auto is = [s](Str key) { return strcmp(s, L(key)) == 0; };
    if (is(Str::kBack) || is(Str::kBackShort) || is(Str::kUp) || is(Str::kMoveUp) || is(Str::kDown) ||
        is(Str::kMoveDown)) {
      const bool back = is(Str::kBack) || is(Str::kBackShort);
      const bool next = is(Str::kDown) || is(Str::kMoveDown);
      for (int j = 0; j < 18; j++) {
        const int half = pixel ? (j / 4) * 2 + 2 : j / 2 + 1;
        r.fillRect(mid + (next ? 8 - j : j - 9), y + 20 - half, 1, 2 * half, false);
      }
      if (!back) r.fillRect(mid + (next ? 11 : -14), y + 9, 3, 22, false);
    } else if (is(Str::kSelect) || is(Str::kConfirm) || is(Str::kOpen) || is(Str::kToggle)) {
      r.drawRoundedRect(mid - 10, y + 10, 20, 20, 3, pixel ? 3 : 10, false);
    } else {
      text(r, x + 1, y + 1, w - 2, s, false, true);
    }
  }
  r.setOrientation(old);
}

void CrossLinkTheme::drawListSelection(const GfxRenderer& r, Rect b) const {
  if (y2k) {
    r.drawRect(b.x, b.y, b.width, b.height, 2, true);
    Tech::stripes(r, b.x - 14, b.y, 13, b.height);
    return;
  }
  if (sigil) {
    frame(r, b, true);
    return;
  }
  if (!pixel) {
    FengyanTheme::drawListSelection(r, b);
    return;
  }
  r.drawRect(b.x, b.y, b.width, b.height, 2, true);
  r.fillRect(b.x, b.y, 5, b.height);
}

void CrossLinkTheme::drawRows(const GfxRenderer& r, const Row* rows, int count, int selected) const {
  const int w = r.getScreenWidth() - 2 * margin;
  if (y2k && count <= 4) {
    Tech::box(r, 16, 562, 496, 137);
    Tech::globe(r, 89, 630, 56);
    r.fillRect(162, 562, 1, 137);
    Tech::stripes(r, 174, 573, 325, 14);
    text(r, 180, 596, 300, L3("系统版本", "系統版本", "SYSTEM  /  X3"));
    text(r, 180, 637, 300, CROSSPOINT_VERSION);
    Tech::ruler(r, 180, 690, 311);
  }
  if (sigil && count <= 4) {
    stamp<192>(r, Art::thorn, 65, 567);
    stamp<192>(r, Art::thorn, 271, 567, true);
    diamond(r, 264, 675, 23);
  }
  const int stride = std::min(100, (r.getScreenHeight() - cardTop - footerHeight) / std::max(count, 1));
  for (int i = 0; i < count; i++) {
    const int y = cardTop + i * stride;
    const bool active = i == selected;
    const bool ink = !(active && (pixel || sigil || y2k));
    if (y2k) {
      if (active) Tech::block(r, margin, y, w, stride - 4);
      else r.drawRect(margin, y, w, stride - 4);
      r.fillRect(margin + 67, y, 1, stride - 4, ink);
      Tech::stripes(r, 475, y + 8, 29, 12, ink);
    } else if (sigil) {
      if (active) blade(r, margin, y, w, stride - 4);
      else r.fillRect(50, y + stride - 3, w - 68, 1);
      diamond(r, 472, y + stride / 2, 14, ink);
      diamond(r, 472, y + stride / 2, 6, !ink);
    } else if (pixel) {
      if (active)
        r.fillRect(margin, y, w - 4, stride - 9);
      else
        r.drawRect(margin, y, w - 5, stride - 10, 2, true);
      hatch(r, margin + 4, y + stride - 9, w - 4, 4);
    } else if (active) {
      r.fillRoundedRect(margin, y, w, stride - 3, 8, Color::LightGray);
      r.fillRect(margin, y + 8, 5, stride - 19);
    }
    const bool sub = rows[i].subtitle && *rows[i].subtitle;
    icon(r, rows[i].icon, margin + (sigil ? 23 : y2k ? 10 : 15), y + (stride - (pixel ? 58 : 52)) / 2, ink, 48);
    const int lineY = y + (stride - (sub ? 76 : 42)) / 2;
    const int labelX = margin + (sigil ? 80 : 77);
    const int labelWidth = w - (sigil || y2k ? 122 : 92);
    text(r, labelX, lineY, labelWidth, rows[i].title, ink);
    if (sub) text(r, labelX, lineY + 34, labelWidth, rows[i].subtitle, ink);
  }
}

void CrossLinkTheme::cover(const GfxRenderer& r, const RecentBook& book, int x, int y, int w, int h) const {
  if (!book.coverBmpPath.empty()) {
    const auto path =
        UITheme::getCoverThumbPath(book.coverBmpPath, metrics.homeCoverWidth, metrics.homeCoverThumbHeight);
    FsFile file;
    if (SdMan.openFileForRead("HOME", path, file)) {
      Bitmap bmp(file);
      if (bmp.parseHeaders() == BmpReaderError::Ok && bmp.getWidth() > 0 && bmp.getHeight() > 0) {
        const float scale = std::min({1.f, float(w) / bmp.getWidth(), float(h) / bmp.getHeight()});
        r.drawBitmap(bmp, x + (w - int(bmp.getWidth() * scale)) / 2, y + (h - int(bmp.getHeight() * scale)) / 2, w, h);
        return;
      }
    }
  }
  r.drawRect(x, y, w, h);
  if (pixel) {
    r.drawRect(x + 5, y + 5, w - 11, h - 11, 2, true);
    r.fillRect(x + 11, y + 11, 3, h - 23);
    if (w > 110) hatch(r, x + 20, y + 21, w - 36, 6);
    hatch(r, x + 20, y + h - 27, w - 36, 6);
  }
  if (y2k) {
    if (w > 110 || book.progress < 0) Tech::stripes(r, x + 4, y + 6, w - 8, 13);
    Tech::globe(r, x + w / 2, y + h / 2, w / 3);
    Tech::barcode(r, x + 8, y + h - 25, w - 16, 18);
    return;
  }
  if (sigil) {
    stamp<184>(r, Art::arc, x + (w - 92) / 2, y + h / 2 - 35, false, 2);
    return;
  }
  icon(r, Icon::Book, x + w / 2 - 24, y + h / 2 - 24, true, 48);
}

void CrossLinkTheme::drawBooks(const GfxRenderer& r, const std::vector<RecentBook>& books, int selected,
                               const char* quote, const char* last, const char* total) const {
  const int w = r.getScreenWidth() - 2 * margin;
  const int count = static_cast<int>(books.size());
  const int col = w / 3;
  if (!books.empty()) {
    const auto& book = books.front();
    const int x = margin + 162;
    const int inner = w - 180;
    if (!pixel)
      frame(r, Rect{margin, cardTop, w, 218}, selected == 0);
    else
      frame(r, Rect{margin + 4, cardTop, 146, 213}, selected == 0);
    cover(r, book, margin + 11, cardTop + 10, 132, 198);
    text(r, x, 163, inner, book.title.c_str());
    text(r, x, 206, inner, book.author.c_str());
    if (book.progress >= 0) {
      const auto pct = std::to_string(book.progress) + "%";
      text(r, x, 251, inner - 86, L(Str::kReadingProgressLabel));
      text(r, x + inner - 82, 251, 82, pct.c_str(), true, true);
      progress(r, x, 289, inner, book.progress);
    }
    const auto resume = L3("继续阅读", "繼續閱讀", "Continue reading");
    if (y2k && selected == 0)
      Tech::block(r, x, 307, inner, 44);
    else if (selected == 0)
      r.fillRoundedRect(x, 307, inner, 44, pixel ? 2 : 12, Color::Black);
    else
      r.drawRoundedRect(x, 307, inner, 44, 2, pixel ? 2 : 12, true);
    text(r, x, 310, inner, resume, selected != 0, true);
    if (pixel) shelf(r, 369);
  } else {
    frame(r, Rect{margin, cardTop, w - 4, 218}, false);
    icon(r, Icon::Book, r.getScreenWidth() / 2 - 40, 177, true, 80);
    text(r, margin, 273, w, L(Str::kNoReadingHistory), true, true);
    text(r, margin, 316, w, L3("打开书库开始阅读", "打開書庫開始閱讀", "Open Library to start reading"), true, true);
  }

  if (count <= 1) {
    text(r, margin, 462, w, quote, true, true);
  }
  for (int i = 1; i < count; i++) {
    const auto& book = books[i];
    const int x = margin + (i - 1) * col;
    const int cw = col - 12;
    const int cx = x + 3 + (cw - 100) / 2;
    frame(r, Rect{x + 3, 394, cw, 195}, selected == i);
    cover(r, book, cx, 400, 100, 150);
    if (book.progress >= 0) {
      const auto pct = std::to_string(book.progress) + "%";
      r.fillRect(cx, 400, 82, 36);
      text(r, cx, 400, 82, pct.c_str(), false, true);
    }
    if (selected == i) r.fillRect(x + 4, 551, cw - 2, 37);
    text(r, x + 7, 551, cw - 8, book.title.c_str(), selected != i, true);
  }
  if (pixel && count > 1) shelf(r, 596);
  if (!pixel) {
    const char* labels[] = {L(Str::kLastReadingTime), L(Str::kTotalReadingTime)};
    const char* values[] = {last, total};
    for (int i = 0; i < 2; i++) {
      const int left = margin + i * (w / 2 + 3);
      if (y2k) Tech::box(r, left, 600, w / 2 - 5, 75);
      else r.fillRoundedRect(left, 600, w / 2 - 5, 75, 7, Color::LightGray);
      text(r, left, 601, w / 2 - 5, labels[i], true, true);
      text(r, left, 636, w / 2 - 5, values[i], true, true);
    }
  }
  const char* shortcuts[] = {L(Str::kFileManager), L(Str::kNetworkManage), L(Str::kSystemSettings)};
  const Icon icons[] = {Icon::Shelf, Icon::Transfer, Icon::Sliders};
  for (int i = 0; i < 3; i++) {
    const int x = margin + i * col;
    const int top = pixel ? 624 : 687;
    const int h = pixel ? 76 : 52;
    const bool active = selected == count + i;
    if (y2k && active)
      Tech::block(r, x, top, col - 10, h);
    else if (active)
      r.fillRoundedRect(x, top, col - 10, h, pixel ? 2 : 8, Color::Black);
    else
      frame(r, Rect{x, top, col - 10, h}, false);
    if (pixel) icon(r, icons[i], x + (col - 10) / 2 - 16, top + 4, !active);
    text(r, x + 3, top + (pixel ? 37 : 7), col - 16, shortcuts[i], !active, true);
  }
}

// Five-column digits leave room for the localized weekday and the reading
// mascot.
static void clockDigits(const GfxRenderer &r, int hour, int minute,
                        bool pixel) {
  static constexpr uint8_t digits[][7] = {
      {14, 17, 17, 17, 17, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
      {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
      {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},
      {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
      {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
      {0, 0, 0, 31, 0, 0, 0}};
  const int values[] = {hour / 10, hour % 10, minute / 10, minute % 10};
  for (int i = 0; i < 4; ++i) {
    const int x = 49 + i * 46 + (i >= 2 ? 16 : 0);
    for (int j = 0; j < 7; ++j) {
      const int bits = digits[hour < 0 ? 10 : values[i]][j];
      for (int k = 0; k < 5; ++k)
        if (bits & (16 >> k))
          r.fillRect(x + k * 8, 174 + j * 9, 8, 9);
    }
  }
  for (int y : {188, 215})
    r.fillRoundedRect(140, y, 10, 10, pixel ? 1 : 5, Color::Black);
}

void CrossLinkTheme::drawHome(const GfxRenderer &r, const Dashboard &data,
                              int seconds, int selected) const {
  const time_t now = time(nullptr);
  tm t{};
  const bool valid = localtime_r(&now, &t) && t.tm_year >= 120;
  const int day =
      valid ? (1900 + t.tm_year) * 10000 + (1 + t.tm_mon) * 100 + t.tm_mday : 0;
  const int radius = pixel ? 1 : 9;
  if (y2k) {
    Tech::box(r, 16, 150, 496, 194);
    r.fillRect(310, 150, 1, 194);
    Tech::stripes(r, 29, 158, 269, 10);
    Tech::clockFace(r, valid ? t.tm_hour : -1, t.tm_min);
    char date[24] = "-- / -- / --";
    if (valid) strftime(date, sizeof(date), "%Y . %m . %d", &t);
    text(r, 32, 249, 260, date);
    if (selected == 0) Tech::block(r, 29, 290, 265, 43);
    else r.drawRect(29, 290, 265, 43);
    text(r, 38, 292, 242, L3("开始阅读", "開始閱讀", "READ  //  01"), selected != 0, true);
    Tech::dots(r, 318, 161, 41, 155);
    Tech::dots(r, 463, 161, 41, 155);
    stamp<104>(r, Art::mascot, 359, 161);
    Tech::ruler(r, 325, 332, 174);
    Tech::box(r, 16, 356, 496, 249);
    r.fillRect(255, 356, 1, 249);
    r.fillRect(16, 506, 239, 1);
    Tech::globe(r, 206, 407, 33);
    Tech::stripes(r, 443, 382, 52, 12);
    // Route each shortcut into its own track in the footer.
    constexpr int ports[] = {85, 201, 375};
    for (int i = 0; i < 3; ++i) {
      const int x = ports[i];
      const int y = 706 + i * 12;
      r.drawRect(x - 3, 685, 7, 7);
      if (selected == i + 1) r.fillRect(x - 2, 686, 5, 5);
      r.fillRect(x, 692, 1, y - 699);
      for (int step = 0; step < 8; ++step)
        r.fillRect(x + step, y - 7 + step, 2, 1);
      r.fillRect(x + 8, y, 397 - x, selected == i + 1 ? 3 : 1);
    }
    Tech::barcode(r, 416, 702, 87, 33);
    Tech::dots(r, 19, 709, 48, 23);
  } else if (sigil) {
    stamp<184>(r, Art::arc, 30, 153);
    stamp<184>(r, Art::arc, 314, 153, true);
    stamp<104>(r, Art::mascot, 212, 146);
    char timeText[10] = "--:--";
    if (valid) strftime(timeText, sizeof(timeText), "%H:%M", &t);
    text(r, 205, 291, 118, timeText, true, true);
    char date[32] = "--";
    if (valid) strftime(date, sizeof(date), "%Y / %m / %d", &t);
    text(r, 20, 291, 175, date, true, true);
    if (selected == 0) blade(r, 331, 289, 174, 43);
    text(r, 340, 292, 156, L3("阅读", "閱讀", "Read"), selected != 0, true);
    r.fillRect(30, 345, 468, 1);
    diamond(r, 264, 345, 12);
    stamp<192>(r, Art::thorn, 138, 703, false, 3);
    stamp<192>(r, Art::thorn, 326, 703, true, 3);
    diamond(r, 264, 725, 18);
    r.fillRect(192, 725, 144, 1);
  } else {
    // Folder tab and the folded edge along the right side.
    if (selected >= 0) {
      r.fillRect(20, 144, 350, 3);
      for (int i = 0; i < 26; ++i)
        r.fillRect(368 + i, 144 - i, 4, 3);
      r.fillRect(394, 119, 106, 3);
      r.fillRect(500, 119, 4, 25);
      r.drawRoundedRect(413, 127, 68, 14, 2, radius, true);
    } else {
      r.fillRect(20, 144, 480, 3);
    }
    r.fillRect(500, 144, 4, 558);
    r.fillRect(504, 148, 6, 559);
    r.fillRect(20, 700, 484, 7);
    for (int i = 22; i < 497; i += 14)
      r.fillRect(i, 343, 8, 3);

    r.drawRoundedRect(34, 157, 450, 172, selected == 0 ? 4 : 2, radius, true);
    clockDigits(r, valid ? (t.tm_hour + 11) % 12 + 1 : -1, t.tm_min, pixel);
    stamp<104>(r, Art::mascot, 365, 169 + (t.tm_min % 2) * 3);
    if (valid) {
      const char *days[] = {L3("周日", "週日", "SUN"), L3("周一", "週一", "MON"),
                            L3("周二", "週二", "TUE"), L3("周三", "週三", "WED"),
                            L3("周四", "週四", "THU"), L3("周五", "週五", "FRI"),
                            L3("周六", "週六", "SAT")};
      text(r, 258, 168, 100,
           t.tm_hour < 12 ? L3("上午", "上午", "AM") : L3("下午", "下午", "PM"));
      text(r, 258, 204, 100, days[t.tm_wday]);
      char date[64];
      if (SETTINGS.systemLanguage == 2)
        strftime(date, sizeof(date), "%d %B %Y", &t);
      else
        snprintf(date, sizeof(date),
                 L3("%d年%d月%d日", "%d年%d月%d日", "%d-%d-%d"), 1900 + t.tm_year,
                 t.tm_mon + 1, t.tm_mday);
      text(r, 50, 241, 314, date);
    } else {
      text(r, 50, 241, 314, L3("时钟未设置", "時鐘未設定", "Clock unset"));
    }
    icon(r, Icon::Book, 50, 282);
    text(r, 94, 279, 370, L3("打开阅读页", "打開閱讀頁", "Open reading view"));
  }

  auto panel = [&](int x, int y, int w, int h) {
    if (sigil || y2k) {
      frame(r, Rect{x, y, w, h}, false);
      return;
    }
    r.drawRoundedRect(x, y, w, h, 2, radius, true);
    if (pixel)
      hatch(r, x + 4, y + h, w, 4);
  };
  if (!y2k) {
    panel(34, 360, 212, 143);
    panel(34, 516, 212, 86);
    panel(260, 360, 224, 242);
  }
  const bool weather = day && data.date == day;
  auto temperatureLabel = [weather](int n) {
    return (weather ? std::to_string(n) : std::string("--")) + "°";
  };
  text(r, 46, 371, 185, L3("今日天气", "今日天氣", "Weather"));
  text(r, y2k ? 27 : 46, 414, y2k ? 127 : 185,
       weather ? temperatureLabel(data.temperature).c_str()
               : L3("暂无数据", "暫無資料", "No data"));
  const auto range =
      temperatureLabel(data.low) + " / " + temperatureLabel(data.high);
  text(r, y2k ? 27 : 46, 456, y2k ? 216 : 185, range.c_str());
  text(r, 46, 521, 185, L3("今日目标", "今日目標", "Daily goal"));
  const auto amount =
      (seconds < 0 ? std::string("--") : std::to_string(seconds / 60)) + "/" +
      std::to_string(data.goal) + L(Str::kMinuteUnit);
  text(r, 46, 553, 185, amount.c_str());
  progress(r, 46, 588, 185, seconds < 0 ? 0 : seconds * 100 / (60 * data.goal));

  icon(r, Icon::Notes, 271, 372);
  text(r, 311, 370, 166, L3("今日待办", "今日待辦", "Today"));
  int y = 410;
  for (const auto &task : data.tasks) {
    if (task.empty())
      continue;
    r.drawRect(273, y + 12, 13, 13, 2, true);
    text(r, 296, y, 178, task.c_str());
    y += 37;
  }
  if (y == 410)
    text(r, 274, y, 196, L3("暂无待办", "暫無待辦", "No tasks"));
  constexpr Icon icons[] = {Icon::Wifi, Icon::Bluetooth, Icon::Cloud};
  for (int i = 0; i < 3; i++) {
    const int x = 34 + 116 * i;
    const int w = i == 2 ? 218 : 102;
    const bool active = selected == i + 1;
    if (y2k)
      Tech::shortcutLabel(r, x, 618, w, 66, active);
    else if (active)
      r.fillRoundedRect(x, 618, w, 66, radius, Color::Black);
    else
      panel(x, 618, w, 66);
    icon(r, icons[i], x + (i == 2 ? 14 : 27), 627, !active, 48);
    if (i == 2) text(r, x + 68, 632, 145, L3("云服务", "雲服務", "Cloud"), !active, true);
  }
}

// Chunky step corners, inset keyline and a hard shadow for the bookshelf controls.
static void plaque(const GfxRenderer& r, int x, int y, int w, int h, bool active) {
  r.fillRect(x + 7, y + h, w - 9, 5);
  r.fillRect(x + w, y + 7, 4, h - 9);
  for (int j = 0; j < h; ++j) {
    const int edge = std::min(j, h - j - 1);
    const int inset = edge < 2 ? 6 : edge < 5 ? 3 : 0;
    r.fillRect(x + inset, y + j, w - 2 * inset, 1);
    if (edge >= 2) r.fillRect(x + inset + 2, y + j, w - 2 * inset - 4, 1, false);
    if (edge >= 5) r.fillRect(x + 5, y + j, w - 10, 1);
    if (!active && edge >= 7) r.fillRect(x + 7, y + j, w - 14, 1, false);
  }
}

void CrossLinkTheme::drawShelf(const GfxRenderer& r, const std::vector<RecentBook>& books, int selected,
                               bool stats, const char* last, const char* total) const {
  const int count = books.size();
  const time_t now = time(nullptr);
  tm t{};
  char clock[16] = "--:--";
  if (localtime_r(&now, &t) && t.tm_year >= 120) strftime(clock, sizeof(clock), "%I:%M %p", &t);
  plaque(r, 18, 20, 180, 44, true);
  text(r, 23, 23, 170, clock, false, true);
  const bool showPercent = SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_ALWAYS;
  r.drawRect(showPercent ? 42 : 81, 69, showPercent ? 132 : 52, 31, 2, true);
  drawBattery(r, Rect{showPercent ? 49 : 94, 66, 28, 18}, showPercent);
  const char* labels[] = {L3("笔记", "筆記", "Notes"), L3("统计", "統計", "Stats"), L3("视图", "檢視", "Views")};
  auto caption = [&](int x, int y, int w, const char* label, bool ink, int scale) {
    if (SETTINGS.systemLanguage == 2) {
      const int width = (6 * static_cast<int>(strlen(label)) - 1) * scale;
      if (width <= w) {
        wordmark(r, x + (w - width) / 2, y + 11, label, ink, scale);
        return;
      }
    }
    text(r, x, y, w, label, ink, true);
  };
  for (int i = 0; i < 3; ++i) {
    const int x = 243 + 90 * i;
    const bool active = selected == count + 3 + i;
    if (active) r.fillRect(x, 5, 86, 90);
    shelfTool(r, i, x + 19, 9, !active);
    caption(x, 56, 86, labels[i], !active, 2);
  }

  auto binding = [&](const RecentBook& b, int x, int y, bool active) {
    r.drawRect(x, y, 132, 190, active ? 4 : 2, true);
    r.fillRect(x + 132, y + 5, 5, 185);
    r.fillRect(x + 5, y + 190, 132, 4);
    cover(r, b, x + 6, y + 6, 120, 178);
    if (b.coverBmpPath.empty()) {
      r.fillRect(x + 17, y + 16, 96, 44, false);
      text(r, x + 18, y + 19, 99, b.title.c_str(), true, true);
      r.fillRect(x + 18, y + 133, 99, 32);
      caption(x + 18, y + 130, 99, L3("无封面", "無封面", "No cover"), false, 2);
    }
  };
  if (count) {
    const auto& b = books.front();
    binding(b, 30, 110, selected == 0);
    text(r, 184, 105, 318, b.title.c_str());
    text(r, 184, 155, 318, b.author.c_str());
    if (b.progress >= 0) {
      text(r, 184, 195, 220, L(Str::kReadingProgressLabel));
      const auto pct = std::to_string(b.progress) + "%";
      text(r, 420, 195, 82, pct.c_str(), true, true);
      progress(r, 184, 233, 318, b.progress);
    }
    plaque(r, 184, 251, 280, 48, selected == 0);
    icon(r, Icon::Book, 199, 259, selected != 0);
    text(r, 236, 256, 213, L3("继续阅读", "繼續閱讀", "Continue"), selected != 0, true);
  } else {
    icon(r, Icon::Book, 224, 125, true, 80);
    text(r, 20, 220, 488, L(Str::kNoReadingHistory), true, true);
    text(r, 20, 260, 488, L3("打开书库开始阅读", "打開書庫開始閱讀", "Open Library to start reading"), true, true);
  }
  shelf(r, 314);
  for (int i = 1; i < count; ++i) {
    const int x = 29 + (i - 1) * 166;
    const auto& b = books[i];
    binding(b, x, 391, selected == i);
    if (b.progress >= 0 || selected == i) {
      const auto pct = b.progress >= 0 ? std::to_string(b.progress) + "%" : std::string();
      r.fillRect(x + 8, 355, 86, 36);
      text(r, x + 8, 355, 86, pct.c_str(), false, true);
    }
    if (selected == i) {
      r.fillRect(x, 522, 132, 60);
      text(r, x + 2, 532, 128, b.title.c_str(), false, true);
    }
  }
  shelf(r, 593);
  for (int i = 0; i < 3; ++i) {
    const int x = 237 + 22 * i;
    r.drawRect(x, 625, 11, 11, 2, true);
    if (selected == i + 1) r.fillRect(x, 625, 11, 11);
  }
  const char* names[] = {L(Str::kFileManager), L(Str::kNetworkManage), L(Str::kSystemSettings)};
  constexpr Icon bottom[] = {Icon::Shelf, Icon::Transfer, Icon::Sliders};
  for (int i = 0; i < 3; ++i) {
    const int x = 13 + 168 * i;
    const bool active = selected == count + i;
    plaque(r, x, 650, 157, 87, active);
    icon(r, bottom[i], x + 61, 662, !active);
    caption(x + 7, 694, 143, names[i], !active, 3);
  }
  if (stats) {
    r.fillRect(46, 226, 434, 266, false);
    frame(r, Rect{46, 226, 434, 266}, true);
    text(r, 60, 246, 404, L(Str::kReadingStats), true, true);
    hatch(r, 64, 291, 398, 6);
    text(r, 60, 305, 404, L(Str::kLastReadingTime), true, true);
    text(r, 60, 343, 404, last, true, true);
    text(r, 60, 394, 404, L(Str::kTotalReadingTime), true, true);
    text(r, 60, 432, 404, total, true, true);
  }
}
