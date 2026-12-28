#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <functional>
#include <string>
#include <vector>

#include "../ActivityWithSubactivity.h"
#include "I18n.h"
#include "LanguageMapper.h"

class XtcReaderMenuActivity final : public ActivityWithSubactivity {
 public:
  enum class MenuAction { AUTO_PAGE_TURN, PAGE_TURN_MODE, PAGE_TURN_INTERVAL, GO_TO_PERCENT, ROTATE_SCREEN, ANTI_ALIAS, DELETE_CACHE, GO_HOME };

  explicit XtcReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                  const std::string& title,
                                  const int currentPage, const int totalPages,
                                  const int bookProgressPercent,
                                  const uint8_t currentOrientation,
                                  const bool currentAntiAlias,
                                  const std::function<void(uint8_t, bool)>& onBack,
                                  const std::function<void(MenuAction)>& onAction)
      : ActivityWithSubactivity("XtcReaderMenu", renderer, mappedInput),
        title(title),
        pendingOrientation(currentOrientation),
        pendingAntiAlias(currentAntiAlias),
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

  // 菜单项：自动翻页、翻页方式、翻页间隔、进度跳转、阅读方向、抗锯齿、清理缓存、返回主页
  const std::vector<MenuItem> menuItems = {
      {MenuAction::AUTO_PAGE_TURN, L3("1) 自动翻页", "1) 自動翻頁", "1) Auto page turn")},
      {MenuAction::PAGE_TURN_INTERVAL, L3("2) 翻页间隔", "2) 翻頁間隔", "2) Turn interval")},
      {MenuAction::GO_TO_PERCENT,  L3("3) 进度跳转", "3) 進度跳轉", "3) Go to %")},
      {MenuAction::ROTATE_SCREEN,  L3("4) 阅读方向", "4) 閱讀方向", "4) Orientation")},
      {MenuAction::ANTI_ALIAS,     L3("5) 抗锯齿", "5) 抗鋸齒", "5) Anti-aliasing")},
      {MenuAction::DELETE_CACHE,   L3("6) 清理缓存", "6) 清理緩存", "6) Clear cache")},
      {MenuAction::GO_HOME,        L3("7) 返回主页", "7) 返回主頁", "7) Home")},
  };

  int selectedIndex = 0;
  bool updateRequired = false;
  TaskHandle_t displayTaskHandle = nullptr;
  SemaphoreHandle_t renderingMutex = nullptr;

  std::string title;
  uint8_t pendingOrientation = 0;
  bool pendingAntiAlias = false;

  const std::vector<const char*> orientationLabels = {
      getChineseName("Portrait"),
      getChineseName("Landscape CW"),
      L3("按钮在上面", "按鈕在上面", "Inverted"),
      getChineseName("Landscape CCW"),
  };

  const std::vector<const char*> autoPageTurnLabels = {L3("关闭", "關閉", "Off"), L3("开启", "開啟", "On")};
  const std::vector<const char*> pageTurnModeLabels = {L3("全屏翻页", "全屏翻頁", "Full page"), L3("半屏卷帘", "半屏捲簾", "Half-page roll")};

  int currentPage = 0;
  int totalPages = 0;
  int bookProgressPercent = 0;

  const std::function<void(uint8_t, bool)> onBack;
  const std::function<void(MenuAction)> onAction;

  static void taskTrampoline(void* param);
  [[noreturn]] void displayTaskLoop();
  void renderScreen();
};
