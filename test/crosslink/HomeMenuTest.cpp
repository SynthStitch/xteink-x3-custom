#include <cassert>
#include <cstdio>
#include <string>

#include <EpdFont.h>
#include <Utf8.h>
#include <builtinFonts/notosans_13_bold.h>

#include "activities/home/HomeMenu.h"

CrossPointSettings CrossPointSettings::instance;
using namespace CrossLink;

static void fits(const char* label, int width) {
  static const EpdFont font(&notosans_13_bold);
  assert(label && *label);
  int w, h;
  font.getTextDimensions(label, &w, &h);
  if (w > width) std::fprintf(stderr, "%s needs %d px in %d px\n", label, w, width);
  assert(w <= width);
  const auto* p = reinterpret_cast<const uint8_t*>(label);
  while (auto cp = utf8NextCodepoint(&p)) assert(font.getGlyph(cp));
}

static void checkMenu(int count, bool notes, bool opds) {
  const std::vector<RecentBook> books(count);
  HomeMenu menu;
  menu.home();
  assert(menu.dashboard && menu.actions[0] == Action::Reading && menu.actions[1] == Action::Wifi);
  assert(menu.actions[2] == Action::Bluetooth && menu.actions[3] == Action::Clouds);
  const bool pixel = SETTINGS.uiTheme == CrossPointSettings::CROSSLINK_PIXEL;
  menu.open(Tab::Books, books, notes, opds);
  assert(!menu.dashboard && menu.count == count + (pixel ? 6 : 3));
  if (pixel) {
    assert(menu.actions[count + 3] == Action::Notes);
    assert(menu.actions[count + 4] == Action::Stats);
    assert(menu.actions[count + 5] == Action::Views);
  }
  for (int i = 0; i < count; ++i) assert(menu.actions[i] == Action::Resume);
  assert(menu.actions[count] == Action::Library);
  assert(menu.actions[count + 1] == Action::ShowTransfer);
  assert(menu.actions[count + 2] == Action::ShowSettings);
  menu.move(-1, books, notes, opds);
  assert(menu.selected == menu.count - 1);
  menu.move(1, books, notes, opds);
  assert(menu.selected == 0);

  menu.selected = -1;
  for (auto tab : {Tab::History, Tab::Transfer, Tab::Settings, Tab::Books}) {
    menu.move(1, books, notes, opds);
    assert(menu.tab == tab && menu.selected == -1);
    if (tab == Tab::Books) assert(menu.dashboard == !pixel);
    if (tab == Tab::History) {
      assert(menu.count == count + 1 + notes && menu.actions[count] == Action::History);
      if (notes) assert(menu.actions[count + 1] == Action::Notes);
    }
    if (tab == Tab::Transfer) {
      constexpr Action order[] = {Action::Wifi, Action::Calibre, Action::Hotspot, Action::Bluetooth,
                                  Action::Nutstore, Action::Capsule, Action::Opds};
      assert(menu.count == 6 + opds);
      for (int i = 0; i < menu.count; ++i) assert(menu.actions[i] == order[i]);
    }
    if (tab == Tab::Settings) {
      assert(menu.count == static_cast<int>(Group::Count));
      const char* expected[] = {"显示", "顯示", "Display"};
      assert(menu.rows[0].title == std::string(expected[SETTINGS.systemLanguage]));
      for (int i = 0; i < menu.count; ++i) assert(menu.actions[i] == Action::SettingsGroup);
    }
    fits(menu.title, 528 - 32 - 180);  // Leave space for the tab focus hint.
    if (tab != Tab::Books) {
      for (int i = tab == Tab::History ? count : 0; i < menu.count; ++i) {
        const int width = (SETTINGS.uiTheme == CrossPointSettings::CYBER_SIGIL || SETTINGS.uiTheme == CrossPointSettings::Y2K) ? 374 : 404;
        fits(menu.rows[i].title, width);
        if (menu.rows[i].subtitle) fits(menu.rows[i].subtitle, width);
      }
    }
  }
  menu.move(-1, books, notes, opds);
  assert(menu.tab == Tab::Settings && menu.selected == -1);
}

int main() {
  assert(SETTINGS.uiTheme == CrossPointSettings::CROSSLINK_V2);
  assert(SETTINGS.systemLanguage == 2);
  for (int lang : {0, 1, 2}) {
    SETTINGS.systemLanguage = lang;
    for (Str key : {Str::kFileManager, Str::kNetworkManage, Str::kSystemSettings}) fits(L(key), 149);
    if (lang == 2) fits(L(Str::kLongPressRetry), 106);
    for (int count = 0; count <= metrics.homeRecentBooksCount; ++count) {
      for (bool notes : {false, true}) {
        for (bool opds : {false, true}) {
          SETTINGS.jgUsername[0] = notes ? 'a' : 0;
          SETTINGS.dcUsername[0] = opds ? 'a' : 0;
          for (auto theme : {CrossPointSettings::CROSSLINK_V2, CrossPointSettings::CROSSLINK_PIXEL, CrossPointSettings::CYBER_SIGIL, CrossPointSettings::Y2K}) {
            SETTINGS.uiTheme = theme;
            checkMenu(count, notes, opds);
          }
        }
      }
    }
  }
  std::puts("CrossLink shared menu and font checks passed");
}
