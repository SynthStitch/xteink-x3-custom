#pragma once

#include <array>
#include "I18n.h"
#include "RecentBooksStore.h"
#include "components/themes/crosslink/CrossLinkTheme.h"

namespace CrossLink {
enum class Group { Display, Buttons, Time, System, Count };
enum class Action {
  Stats,
  Views,
  Reading,
  Clouds,
  Resume,
  Library,
  History,
  Notes,
  ShowTransfer,
  ShowSettings,
  Wifi,
  Calibre,
  Hotspot,
  Bluetooth,
  Nutstore,
  Capsule,
  Opds,
  SettingsGroup
};

inline Row groupRow(Group group) {
  switch (group) {
    case Group::Display:
      return {Icon::Display, L3("显示", "顯示", "Display"),
              L3("主题、锁屏和状态栏", "主題、鎖屏和狀態欄", "Theme, wallpaper and status")};
    case Group::Buttons:
      return {Icon::Buttons, L3("按键", "按鍵", "Buttons"),
              L3("按键映射和翻页方式", "按鍵映射和翻頁方式", "Button mapping and page turns")};
    case Group::Time:
      return {Icon::Clock, L3("时间", "時間", "Time"),
              L3("时间同步和休眠时间", "時間同步和休眠時間", "Clock sync and sleep timer")};
    default:
      return {Icon::Gear, L3("系统", "系統", "System"),
              L3("语言、账号、更新和重置", "語言、帳號、更新和重置", "Language, accounts, updates")};
  }
}

// The rows shown and the actions accepted by the buttons come from the same snapshot.
// Book title and author pointers are valid for the lifetime of HomeActivity's recentBooks.
struct HomeMenu {
  bool dashboard = false;
  Tab tab = Tab::Books;
  int selected = 0;  // -1 puts focus on the tab strip
  int count = 0;
  const char* title = nullptr;
  static constexpr int capacity = 10;
  std::array<Row, capacity> rows{};
  std::array<Action, capacity> actions{};

  void add(Action action, Row row = {}) {
    if (count >= capacity) return;
    actions[count] = action;
    rows[count++] = row;
  }

  void home() {
    tab = Tab::Books;
    dashboard = true;
    selected = count = 0;
    title = L3("主页", "主頁", "Home");
    add(Action::Reading);
    add(Action::Wifi);
    add(Action::Bluetooth);
    add(Action::Clouds);
  }

  void open(Tab next, const std::vector<RecentBook>& books, bool notes, bool opds) {
    dashboard = false;
    tab = next;
    count = 0;
    selected = 0;
    switch (tab) {
      case Tab::Books:
        title = L3("正在阅读", "正在閱讀", "Now reading");
        for (const auto& book : books) add(Action::Resume, {Icon::Book, book.title.c_str(), book.author.c_str()});
        add(Action::Library);
        add(Action::ShowTransfer);
        add(Action::ShowSettings);
        if (SETTINGS.uiTheme == CrossPointSettings::CROSSLINK_PIXEL) {
          add(Action::Notes);
          add(Action::Stats);
          add(Action::Views);
        }
        break;
      case Tab::History:
        title = L(Str::kReadingHistory);
        for (const auto& book : books) add(Action::Resume, {Icon::Book, book.title.c_str(), book.author.c_str()});
        add(Action::History, {Icon::Shelf, L3("全部阅读记录", "全部閱讀記錄", "All recent books"), nullptr});
        if (notes) add(Action::Notes, {Icon::Notes, L(Str::kBookmarkNotes), nullptr});
        break;
      case Tab::Transfer: {
        title = L(Str::kNetworkManage);
        add(Action::Wifi, {Icon::Wifi, L3("连接网络", "連接網絡", "Connect to WiFi"),
                           L3("通过网络传书", "透過網絡傳書", "Use an existing network")});
        add(Action::Calibre, {Icon::Shelf, L3("Calibre 无线传输", "Calibre 無線傳輸", "Calibre wireless"),
                              L3("从 Calibre 接收书籍", "從 Calibre 接收書籍", "Receive books from Calibre")});
        add(Action::Hotspot, {Icon::Hotspot, L3("热点传输", "熱點傳輸", "Hotspot"),
                              L3("创建无线热点传书", "建立無線熱點傳書", "Start a WiFi hotspot")});
        add(Action::Bluetooth, {Icon::Bluetooth, L(Str::kBluetoothSettings),
                                L3("连接蓝牙翻页器", "連接藍牙翻頁器", "Pair a page turner")});
        const char* cloud = L3("下载云端书籍", "下載雲端書籍", "Download books from the cloud");
        add(Action::Nutstore,
            {Icon::Cloud, L(Str::kJianGuoDisk), *SETTINGS.jgUsername ? cloud : L(Str::kJianGuoConfig)});
        add(Action::Capsule,
            {Icon::Cloud, L(Str::kDataCapsule), *SETTINGS.dcUsername ? cloud : L(Str::kDataCapsuleConfig)});
        if (opds)
          add(Action::Opds,
              {Icon::Shelf, L(Str::kOPDSBrowser), L3("浏览在线书库", "瀏覽線上書庫", "Browse the catalog")});
        break;
      }
      case Tab::Settings:
        title = L(Str::kSystemSettings);
        for (int i = 0; i < static_cast<int>(Group::Count); ++i)
          add(Action::SettingsGroup, groupRow(static_cast<Group>(i)));
        break;
      default:
        break;
    }
  }

  void move(int delta, const std::vector<RecentBook>& books, bool notes, bool opds) {
    if (selected >= 0) {
      selected = (selected + delta + count) % count;
      return;
    }
    constexpr int n = static_cast<int>(Tab::Count);
    open(static_cast<Tab>((static_cast<int>(tab) + n + delta) % n), books, notes, opds);
    if (tab == Tab::Books && SETTINGS.uiTheme != CrossPointSettings::CROSSLINK_PIXEL) home();
    selected = -1;
  }
};
static_assert(metrics.homeRecentBooksCount + 6 <= HomeMenu::capacity);
}  // namespace CrossLink
