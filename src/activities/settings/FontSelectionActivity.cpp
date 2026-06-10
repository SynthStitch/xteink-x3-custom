#include "FontSelectionActivity.h"

#include <EpdFontLoader.h>
#include <HardwareSerial.h>

#include "../../CrossPointSettings.h"
#include "../../I18n.h"
#include "../../fontIds.h"
#include "../../managers/FontCacheManager.h"
#include "../../managers/FontManager.h"
#include "components/UITheme.h"

FontSelectionActivity::FontSelectionActivity(GfxRenderer& renderer, MappedInputManager& inputManager,
                                             std::function<void()> onClose)
    : Activity("Font Selection", renderer, inputManager), onClose(onClose) {}

FontSelectionActivity::~FontSelectionActivity() {}

void FontSelectionActivity::onEnter() {
  Serial.println("[FSA] onEnter start");
  Activity::onEnter();
  Serial.println("[FSA] Getting available families...");
  fontFamilies = FontManager::getInstance().getAvailableFamilies();
  Serial.printf("[FSA] Got %d families\n", fontFamilies.size());

  std::string current = SETTINGS.customFontFamily;
  Serial.printf("[FSA] Current setting: %s\n", current.c_str());

  for (size_t i = 0; i < fontFamilies.size(); i++) {
    if (fontFamilies[i] == current) {
      selectedIndex = i;
      Serial.printf("[FSA] Found current family at index %d\n", i);
      // Adjust scroll
      if (selectedIndex >= itemsPerPage) {
        scrollOffset = selectedIndex - itemsPerPage / 2;
        if (scrollOffset > (int)fontFamilies.size() - itemsPerPage) {
          scrollOffset = std::max(0, (int)fontFamilies.size() - itemsPerPage);
        }
      }
      break;
    }
  }
  Serial.println("[FSA] Calling render()");
  render();
  Serial.println("[FSA] onEnter end");
}

void FontSelectionActivity::loop() {
  bool update = false;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onClose();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
      mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    selectedIndex = (selectedIndex > 0) ? (selectedIndex - 1) : ((int)fontFamilies.size() - 1);
    update = true;
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Down) ||
             mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    selectedIndex = (selectedIndex < (int)fontFamilies.size() - 1) ? (selectedIndex + 1) : 0;
    update = true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    saveAndExit();
    return;
  }

  if (update) {
    // Keep selectedIndex visible by adjusting scrollOffset
    if (selectedIndex < scrollOffset) {
      scrollOffset = selectedIndex;
    } else if (selectedIndex >= scrollOffset + itemsPerPage) {
      scrollOffset = selectedIndex - itemsPerPage + 1;
    }
    render();
  }
}

void FontSelectionActivity::saveAndExit() {
  if (selectedIndex >= 0 && selectedIndex < (int)fontFamilies.size()) {
    // 检查是否更换了字体
    bool fontChanged = (strcmp(SETTINGS.customFontFamily, fontFamilies[selectedIndex].c_str()) != 0);
    
    strncpy(SETTINGS.customFontFamily, fontFamilies[selectedIndex].c_str(), sizeof(SETTINGS.customFontFamily) - 1);
    SETTINGS.customFontFamily[sizeof(SETTINGS.customFontFamily) - 1] = '\0';
    SETTINGS.fontFamily = CrossPointSettings::FONT_CUSTOM;
    SETTINGS.saveToFile();
    
    // 如果更换了字体，清理 Flash 字体缓存并显示加载提示
    if (fontChanged) {
      Serial.printf("[FSA] Font changed, clearing font cache...\n");
      FontCacheManager::clearCache();
      // 字体缓存到 Flash 需要较长时间（约 20 秒），显示弹框提示
      GUI.drawPopup(renderer, L(Str::kLoadingFontPleaseWait));
    }
  }
  onClose();
}

void FontSelectionActivity::drawScrollBar(int totalItems, int startY, int areaHeight) const {
  if (totalItems <= itemsPerPage) return;  // No scrollbar needed

  auto metrics = UITheme::getInstance().getMetrics();
  const int scrollBarX = renderer.getScreenWidth() - metrics.scrollBarRightOffset;
  const int scrollBarHeight = (areaHeight * itemsPerPage) / totalItems;
  const int totalPages = (totalItems + itemsPerPage - 1) / itemsPerPage;
  const int currentPage = scrollOffset / itemsPerPage;
  const int scrollBarY = startY + ((areaHeight - scrollBarHeight) * currentPage) / std::max(1, totalPages - 1);

  // Draw track line
  renderer.drawLine(scrollBarX, startY, scrollBarX, startY + areaHeight, true);
  // Draw scrollbar thumb
  renderer.fillRect(scrollBarX - metrics.scrollBarWidth, scrollBarY, metrics.scrollBarWidth, scrollBarHeight, true);
}

void FontSelectionActivity::render() const {
  renderer.clearScreen();

  renderer.drawCenteredText(UI_12_FONT_ID, 15, L(Str::kSelectFont), true, EpdFontFamily::BOLD);

  const int listStartY = 50;
  const int rowHeight = 30;
  const int buttonHintsHeight = 40;
  const int screenH = renderer.getScreenHeight();
  const int availableHeight = screenH - listStartY - buttonHintsHeight;

  // Dynamically calculate items per page based on available screen area
  const_cast<FontSelectionActivity*>(this)->itemsPerPage = availableHeight / rowHeight;

  int y = listStartY;

  if (fontFamilies.empty()) {
    // 绘制垂直居中的浅灰色虚线框提示
    const int screenW = renderer.getScreenWidth();
    const int boxPadding = 20;
    const int boxW = screenW - 2 * boxPadding;
    const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
    const int lineSpacing = 8;

    // 提示文本分行
    const char* lines[] = {
      L(Str::kPleaseVisit),
      "http://47.110.70.84/",
      L(Str::kGenerateEpdFont),
      L(Str::kCopyToFontsDir)
    };
    constexpr int lineCount = 4;
    const int textBlockH = lineCount * lineH + (lineCount - 1) * lineSpacing;
    const int boxH = textBlockH + 40;  // 上下各留 20px 内边距
    const int boxX = boxPadding;
    const int boxY = (screenH - boxH) / 2;

    // 浅灰色填充
    renderer.fillRectDither(boxX, boxY, boxW, boxH, Color::LightGray);

    // 虚线边框（6px 画 + 4px 空）
    constexpr int dashOn = 6, dashOff = 4, dashCycle = dashOn + dashOff;
    for (int i = 0; i < boxW; i++) {
      if (i % dashCycle < dashOn) {
        renderer.drawPixel(boxX + i, boxY, true);
        renderer.drawPixel(boxX + i, boxY + boxH - 1, true);
      }
    }
    for (int i = 0; i < boxH; i++) {
      if (i % dashCycle < dashOn) {
        renderer.drawPixel(boxX, boxY + i, true);
        renderer.drawPixel(boxX + boxW - 1, boxY + i, true);
      }
    }

    // 绘制多行居中文本
    int textY = boxY + (boxH - textBlockH) / 2;
    for (int i = 0; i < lineCount; i++) {
      int textW = renderer.getTextWidth(UI_10_FONT_ID, lines[i]);
      int textX = boxX + (boxW - textW) / 2;
      renderer.drawText(UI_10_FONT_ID, textX, textY, lines[i], true);
      textY += lineH + lineSpacing;
    }

    const auto labels = mappedInput.mapLabels(L(Str::kBack), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  // Determine content width (narrower if scrollbar is shown)
  const bool hasScrollBar = (int)fontFamilies.size() > itemsPerPage;
  auto metrics = UITheme::getInstance().getMetrics();
  const int contentWidth = renderer.getScreenWidth() -
      (hasScrollBar ? (metrics.scrollBarWidth + metrics.scrollBarRightOffset + 2) : 0);

  for (int i = 0; i < itemsPerPage && scrollOffset + i < (int)fontFamilies.size(); i++) {
    int idx = scrollOffset + i;

    // Draw selection box
    if (idx == selectedIndex) {
      Serial.printf("[FSA] Drawing selected: %s at %d\n", fontFamilies[idx].c_str(), y);
      renderer.fillRect(0, y - 2, contentWidth, rowHeight);
      renderer.drawText(UI_10_FONT_ID, 20, y, fontFamilies[idx].c_str(), false);  // false = white (on black box)
    } else {
      Serial.printf("[FSA] Drawing: %s at %d\n", fontFamilies[idx].c_str(), y);
      renderer.drawText(UI_10_FONT_ID, 20, y, fontFamilies[idx].c_str(), true);  // true = black (on white bg)
    }

    // Mark current active font
    if (fontFamilies[idx] == SETTINGS.customFontFamily) {
      int starX = std::min(400, contentWidth - 30);
      renderer.drawText(UI_10_FONT_ID, starX, y, "*", idx != selectedIndex);
    }

    y += rowHeight;
  }

  // Draw scrollbar if needed
  drawScrollBar((int)fontFamilies.size(), listStartY, availableHeight);

  // Draw help text
  const auto labels = mappedInput.mapLabels(L(Str::kBack), L(Str::kSelect), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
