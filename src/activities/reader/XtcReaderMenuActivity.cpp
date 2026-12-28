#include "XtcReaderMenuActivity.h"

#include <GfxRenderer.h>

#include "AutoPageTurnIntervalActivity.h"
#include "CrossPointSettings.h"
#include "I18n.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"

void XtcReaderMenuActivity::onEnter() {
  ActivityWithSubactivity::onEnter();
  renderingMutex = xSemaphoreCreateMutex();
  updateRequired = true;
  xTaskCreate(&XtcReaderMenuActivity::taskTrampoline, "XtcMenuTask", 4096, this, 1, &displayTaskHandle);
}

void XtcReaderMenuActivity::onExit() {
  ActivityWithSubactivity::onExit();
  xSemaphoreTake(renderingMutex, portMAX_DELAY);
  if (displayTaskHandle) {
    vTaskDelete(displayTaskHandle);
    displayTaskHandle = nullptr;
  }
  vSemaphoreDelete(renderingMutex);
  renderingMutex = nullptr;
}

void XtcReaderMenuActivity::taskTrampoline(void* param) {
  auto* self = static_cast<XtcReaderMenuActivity*>(param);
  self->displayTaskLoop();
}

void XtcReaderMenuActivity::displayTaskLoop() {
  while (true) {
    if (updateRequired && !subActivity) {
      updateRequired = false;
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      renderScreen();
      xSemaphoreGive(renderingMutex);
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void XtcReaderMenuActivity::loop() {
  if (subActivity) {
    subActivity->loop();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
      mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    selectedIndex = (selectedIndex + (int)menuItems.size() - 1) % (int)menuItems.size();
    updateRequired = true;
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Down) ||
             mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    selectedIndex = (selectedIndex + 1) % (int)menuItems.size();
    updateRequired = true;
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    const auto selectedAction = menuItems[selectedIndex].action;

    // 阅读方向：原地循环，返回时应用
    if (selectedAction == MenuAction::ROTATE_SCREEN) {
      pendingOrientation = (pendingOrientation + 1) % (uint8_t)orientationLabels.size();
      updateRequired = true;
      return;
    }

    // 自动翻页：切换开关并保存
    if (selectedAction == MenuAction::AUTO_PAGE_TURN) {
      SETTINGS.autoPageTurnEnabled = SETTINGS.autoPageTurnEnabled ? 0 : 1;
      SETTINGS.saveToFile();
      updateRequired = true;
      return;
    }

    // 翻页方式：切换并保存
    if (selectedAction == MenuAction::PAGE_TURN_MODE) {
      SETTINGS.autoPageTurnMode = SETTINGS.autoPageTurnMode ? 0 : 1;
      SETTINGS.saveToFile();
      updateRequired = true;
      return;
    }

    // 翻页间隔：打开选择器
    if (selectedAction == MenuAction::PAGE_TURN_INTERVAL) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      enterNewActivity(new AutoPageTurnIntervalActivity(
          renderer, mappedInput, SETTINGS.autoPageTurnInterval,
          [this](const int interval) {
            SETTINGS.autoPageTurnInterval = interval;
            SETTINGS.saveToFile();
            exitActivity();
            updateRequired = true;
          },
          [this]() {
            exitActivity();
            updateRequired = true;
          }));
      xSemaphoreGive(renderingMutex);
      return;
    }

    // 抗锯齿：原地切换，返回时应用
    if (selectedAction == MenuAction::ANTI_ALIAS) {
      pendingAntiAlias = !pendingAntiAlias;
      updateRequired = true;
      return;
    }

    // 其他动作：直接回调（GO_TO_PERCENT / DELETE_CACHE / GO_HOME）
    auto actionCallback = onAction;
    actionCallback(selectedAction);
    return;

  } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    // 退出菜单，把待应用的值回传给 XtcReaderActivity
    onBack(pendingOrientation, pendingAntiAlias);
    return;
  }
}

void XtcReaderMenuActivity::renderScreen() {
  renderer.clearScreen();
  const auto pageWidth = renderer.getScreenWidth();
  const auto orientation = renderer.getOrientation();

  const bool isLandscapeCw = orientation == GfxRenderer::Orientation::LandscapeClockwise;
  const bool isLandscapeCcw = orientation == GfxRenderer::Orientation::LandscapeCounterClockwise;
  const bool isPortraitInverted = orientation == GfxRenderer::Orientation::PortraitInverted;
  const int hintGutterWidth = (isLandscapeCw || isLandscapeCcw) ? 30 : 0;
  const int contentX = isLandscapeCw ? hintGutterWidth : 0;
  const int contentWidth = pageWidth - hintGutterWidth;
  const int hintGutterHeight = isPortraitInverted ? 50 : 0;
  const int contentY = hintGutterHeight;

  // 书名标题
  const std::string truncTitle =
      renderer.truncatedText(UI_12_FONT_ID, title.c_str(), contentWidth - 40, EpdFontFamily::BOLD);
  const int titleX =
      contentX + (contentWidth - renderer.getTextWidth(UI_12_FONT_ID, truncTitle.c_str(), EpdFontFamily::BOLD)) / 2;
  renderer.drawText(UI_12_FONT_ID, titleX, 15 + contentY, truncTitle.c_str(), true, EpdFontFamily::BOLD);

  // 进度摘要
  std::string progressLine;
  if (totalPages > 0) {
    progressLine = L3("第 ", "第 ", "Page ") + std::to_string(currentPage + 1) + "/" + std::to_string(totalPages) + L3(" 页  |  ", " 頁  |  ", "  |  ");
  }
  progressLine += L3("进度: ", "進度: ", "Progress: ") + std::to_string(bookProgressPercent) + "%";
  renderer.drawCenteredText(UI_10_FONT_ID, 45 + contentY, progressLine.c_str());

  // 菜单列表
  const int startY = 75 + contentY;
  constexpr int lineHeight = 30;

  for (size_t i = 0; i < menuItems.size(); ++i) {
    const int displayY = startY + (int)(i * lineHeight);
    const bool isSelected = ((int)i == selectedIndex);

    if (isSelected) {
      renderer.fillRect(contentX, displayY, contentWidth - 1, lineHeight, true);
    }

    renderer.drawText(UI_10_FONT_ID, contentX + 20, displayY, menuItems[i].label.c_str(), !isSelected);

    // 阅读方向：右侧显示当前值
    if (menuItems[i].action == MenuAction::ROTATE_SCREEN) {
      const auto value = orientationLabels[pendingOrientation];
      const auto width = renderer.getTextWidth(UI_10_FONT_ID, value);
      renderer.drawText(UI_10_FONT_ID, contentX + contentWidth - 20 - width, displayY, value, !isSelected);
    }

    // 自动翻页：右侧显示开/关
    if (menuItems[i].action == MenuAction::AUTO_PAGE_TURN) {
      const auto value = autoPageTurnLabels[SETTINGS.autoPageTurnEnabled ? 1 : 0];
      const auto width = renderer.getTextWidth(UI_10_FONT_ID, value);
      renderer.drawText(UI_10_FONT_ID, contentX + contentWidth - 20 - width, displayY, value, !isSelected);
    }

    // 翻页方式：右侧显示当前模式
    if (menuItems[i].action == MenuAction::PAGE_TURN_MODE) {
      const auto value = pageTurnModeLabels[SETTINGS.autoPageTurnMode ? 1 : 0];
      const auto width = renderer.getTextWidth(UI_10_FONT_ID, value);
      renderer.drawText(UI_10_FONT_ID, contentX + contentWidth - 20 - width, displayY, value, !isSelected);
    }

    // 翻页间隔：右侧显示秒数
    if (menuItems[i].action == MenuAction::PAGE_TURN_INTERVAL) {
      const std::string value = std::to_string(SETTINGS.autoPageTurnInterval) + L3("秒", "秒", "s");
      const auto width = renderer.getTextWidth(UI_10_FONT_ID, value.c_str());
      renderer.drawText(UI_10_FONT_ID, contentX + contentWidth - 20 - width, displayY, value.c_str(), !isSelected);
    }

    // 抗锯齿：右侧显示开/关
    if (menuItems[i].action == MenuAction::ANTI_ALIAS) {
      const char* value = pendingAntiAlias ? L3("开", "開", "On") : L3("关", "關", "Off");
      const auto width = renderer.getTextWidth(UI_10_FONT_ID, value);
      renderer.drawText(UI_10_FONT_ID, contentX + contentWidth - 20 - width, displayY, value, !isSelected);
    }
  }

  // 底部按键提示
  const auto labels = mappedInput.mapLabels(L(Str::kBack), L(Str::kSelect), L(Str::kMoveUp), L(Str::kMoveDown));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
