#pragma once
#include <Epub.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <functional>
#include <string>
#include <vector>

#ifdef CROSSPOINT_X3
#include "TiltPageTurnSettingsActivity.h"
#endif
#include "../ActivityWithSubactivity.h"
#include "CrossPointSettings.h"
#include "I18n.h"
#include "LanguageMapper.h"

class EpubReaderMenuActivity final : public ActivityWithSubactivity {
 public:
  // Menu actions available from the reader menu.
  enum class MenuAction { SELECT_CHAPTER, ADD_BOOKMARK, BOOKMARK_MANAGER, GO_TO_PERCENT, ROTATE_SCREEN, AUTO_PAGE_TURN, PAGE_TURN_MODE, PAGE_TURN_INTERVAL, GO_HOME, SYNC,
     SYNCY, DELETE_CACHE, READER_SETTINGS, TOGGLE_ANTI_ALIAS, TOGGLE_FONT, SELECT_EXTERNAL_FONT, TOGGLE_GLOBAL_NEXT_PAGE, TOGGLE_DARK_MODE,
     BLUETOOTH_SETTINGS, LONG_PRESS_CONFIRM_MAPPING,
#ifdef CROSSPOINT_X3
     TILT_PAGE_TURN, TILT_PAGE_TURN_SETTINGS,
#endif
  };

  explicit EpubReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& title,
                                  const int currentPage, const int totalPages, const int bookProgressPercent,
                                  const uint8_t currentOrientation, const std::function<void(uint8_t)>& onBack,
                                  const std::function<void(MenuAction)>& onAction)
      : ActivityWithSubactivity("EpubReaderMenu", renderer, mappedInput),
        title(title),
        pendingOrientation(currentOrientation),
        currentPage(currentPage),
        totalPages(totalPages),
        bookProgressPercent(bookProgressPercent),
        onBack(onBack),
        onAction(onAction) {}


  void onEnter() override;
  void onExit() override;
  void loop() override;

 private:
  struct MenuItem {
    MenuAction action;
    std::string label;
  };

  // Fixed menu layout (order matters for up/down navigation).
  const std::vector<MenuItem> menuItems = {
      {MenuAction::SELECT_CHAPTER, L(Str::kChapterSelection)},
      {MenuAction::AUTO_PAGE_TURN, L3("自动翻页", "自動翻頁", "Auto page turn")},
      {MenuAction::READER_SETTINGS, L3("阅读样式设置", "閱讀樣式設置", "Reading style")},
      {MenuAction::ADD_BOOKMARK, L3("添加书签", "添加書籤", "Add bookmark")},
      {MenuAction::BOOKMARK_MANAGER, L3("书签管理", "書籤管理", "Bookmarks")},
      {MenuAction::TOGGLE_ANTI_ALIAS, L3("抗锯齿", "抗鋸齒", "Anti-aliasing")},
      {MenuAction::GO_TO_PERCENT, L3("进度跳转", "進度跳轉", "Go to %")},
      {MenuAction::TOGGLE_FONT, L3("字体", "字體", "Font")},
      {MenuAction::SELECT_EXTERNAL_FONT, L3("外置字体", "外置字體", "Custom font")},
      #ifdef CROSSPOINT_X3
      {MenuAction::TILT_PAGE_TURN, L3("晃动翻页", "晃動翻頁", "Tilt page turn")},
      {MenuAction::TILT_PAGE_TURN_SETTINGS, L3("晃动翻页设置", "晃動翻頁設置", "Tilt settings")},
      #endif
      {MenuAction::PAGE_TURN_INTERVAL, L3("自动翻页间隔", "自動翻頁間隔", "Auto turn interval")},
      {MenuAction::PAGE_TURN_MODE, L3("自动翻页方式", "自動翻頁方式", "Auto turn mode")},
      {MenuAction::ROTATE_SCREEN, L3("阅读方向", "閱讀方向", "Orientation")},
      {MenuAction::TOGGLE_DARK_MODE, L3("暗黑模式", "暗黑模式", "Dark mode")},
      {MenuAction::TOGGLE_GLOBAL_NEXT_PAGE, L3("全局下一页", "全局下一頁", "All buttons: next page")},
      {MenuAction::SYNC, L3("进度同步(koreader)", "進度同步(koreader)", "Sync (KOReader)")},
      {MenuAction::SYNCY, L3("进度同步(开源阅读)", "進度同步(開源閱讀)", "Sync (Legado)")},
      {MenuAction::DELETE_CACHE, L(Str::kClearCache)},
      {MenuAction::LONG_PRESS_CONFIRM_MAPPING, L3("长按确认键功能", "長按確認鍵功能", "Hold OK for")},
      {MenuAction::BLUETOOTH_SETTINGS, L(Str::kBluetoothSettings)}
  };

  int selectedIndex = 0;
  // scrollOffset 和 itemsPerPage 不再需要，GUI.drawList()自动处理滚动
  bool updateRequired = false;
  TaskHandle_t displayTaskHandle = nullptr;
  SemaphoreHandle_t renderingMutex = nullptr;
  std::string title = "Reader Menu";
  uint8_t pendingOrientation = 0;
  const std::vector<const char*> orientationLabels = {getChineseName("Portrait"), getChineseName("Landscape CW"), L3("按钮在上面", "按鈕在上面", "Inverted"), getChineseName("Landscape CCW")};
  const std::vector<const char*> autoPageTurnLabels = {L3("关闭", "關閉", "Off"), L3("开启", "開啟", "On")};
  const std::vector<const char*> antiAliasLabels = {L3("关闭", "關閉", "Off"), L3("开启", "開啟", "On")};
  const std::vector<const char*> darkModeLabels = {L3("关闭", "關閉", "Off"), L3("开启", "開啟", "On")};
  const std::vector<const char*> fontLabels = {L3("系统字体", "系統字體", "System font"), L3("外置字体", "外置字體", "Custom font")};
  const std::vector<const char*> globalNextPageLabels = {L3("关闭", "關閉", "Off"), L3("开启", "開啟", "On")};
  const std::vector<const char*> pageTurnModeLabels = {L3("全屏翻页", "全屏翻頁", "Full page"), L3("半屏翻页", "半屏翻頁", "Half page")};
#ifdef CROSSPOINT_X3
  const std::vector<const char*> tiltPageTurnLabels = {L3("关闭", "關閉", "Off"), L3("开启", "開啟", "On")};
#endif
  const std::vector<const char*> longPressConfirmLabels = {
      L3("切换全局下一页", "切換全局下一頁", "All: next page"), L3("打开蓝牙", "打開藍牙", "Bluetooth"), L3("切换自动翻页", "切換自動翻頁", "Auto page turn"), L3("切换抗锯齿", "切換抗鋸齒", "Anti-aliasing"), L3("切换暗黑模式", "切換暗黑模式", "Dark mode"),
#ifdef CROSSPOINT_X3
      L3("切换晃动翻页", "切換晃動翻頁", "Tilt page turn"),
#endif
      L(Str::kValNone),
  };
  int currentPage = 0;
  int totalPages = 0;
  int bookProgressPercent = 0;
  
  // 外置字体名称显示
  const char* getExternalFontName() const {
    if (SETTINGS.fontFamily == CrossPointSettings::FONT_CUSTOM && strlen(SETTINGS.customFontFamily) > 0) {
      return SETTINGS.customFontFamily;
    }
    return "";
  }

  const std::function<void(uint8_t)> onBack;
  const std::function<void(MenuAction)> onAction;

  static void taskTrampoline(void* param);
  [[noreturn]] void displayTaskLoop();
  void renderScreen();
  // drawScrollBar 不再需要，GUI.drawList()自动绘制滚动条
};
