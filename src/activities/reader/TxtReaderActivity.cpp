#include "TxtReaderActivity.h"

#include <GfxRenderer.h>
#include <EpdFontLoader.h>
#include <BluetoothHIDManager.h>
#include <SDCardManager.h>
#include <Serialization.h>
#include <Utf8.h>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "I18n.h"
#include "BookmarkStore.h"
#include "GbkToUtf8.h"
#include "MappedInputManager.h"
#include "ReadingStatsStore.h"

#ifdef CROSSPOINT_X3
#include "TiltPageTurnDetector.h"
extern TiltPageTurnDetector tiltDetector;
#endif
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "fontIds.h"

#include "EpubReaderMenuActivity.h"
#include "EpubReaderPercentSelectionActivity.h"
#include "EpubReaderSettingsActivity.h"
#include "BookmarkManagerActivity.h"
#include "TxtReaderChapterSelectionActivity.h"

#include <sys/time.h>
#include <ctime>

#ifdef CROSSPOINT_X3
#include "DS3231RTC.h"
#endif

bool TxtReaderActivity::isLandscapeDualPage() const {
  return SETTINGS.landscapeDualPageEnabled &&
         (renderer.getOrientation() == GfxRenderer::LandscapeClockwise ||
          renderer.getOrientation() == GfxRenderer::LandscapeCounterClockwise);
}

namespace {
constexpr unsigned long goHomeMs = 1000;
constexpr int statusBarMargin = 20;
constexpr int progressBarMarginTop = 1;
constexpr int progressBarBottomGap = 5;      // 进度条距屏幕底部间距（与 EPUB 一致）
constexpr int progressBarTextGap = 1;        // 文字底部距进度条顶部间距（与 EPUB 一致）
constexpr size_t CHUNK_SIZE = 8 * 1024;  // 8KB chunk for reading

// Cache file magic and version
constexpr uint32_t CACHE_MAGIC = 0x54585449;  // "TXTI"
constexpr uint8_t CACHE_VERSION = 9;          // v9: 修复章节边界越界

// ── Clock display helpers ───────────────────────────────────────────────────
constexpr time_t VALID_TIME_THRESHOLD = 1704067200;  // 2024-01-01 00:00:00 UTC
constexpr int UTC8_OFFSET = 8 * 3600;
constexpr int clockIconRadius = 9;
constexpr int clockIconSize = clockIconRadius * 2;
constexpr int clockBatterySpacing = 8;
constexpr int clockIconTextSpacing = 4;

std::string getClockTimeString() {
  time_t utcTime = 0;
#ifdef CROSSPOINT_X3
  utcTime = DS3231RTC::readTime();
  if (utcTime < VALID_TIME_THRESHOLD) {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    utcTime = tv.tv_sec;
  }
#else
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  utcTime = tv.tv_sec;
#endif
  if (utcTime < VALID_TIME_THRESHOLD) {
    return "--:--";
  }
  // 设置时区后 localtime_r 会自动处理时区转换，不再需要手动 +UTC8_OFFSET
  struct tm tmInfo;
  localtime_r(&utcTime, &tmInfo);
  char buf[6];
  snprintf(buf, sizeof(buf), "%02d:%02d", tmInfo.tm_hour, tmInfo.tm_min);
  return std::string(buf);
}

void drawClockIcon(const GfxRenderer& renderer, int cx, int cy, int radius) {
  // 双层 Bresenham 圆（加粗表盘轮廓）
  for (int r = radius; r >= radius - 1; r--) {
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
      renderer.drawPixel(cx + x, cy + y);
      renderer.drawPixel(cx + y, cy + x);
      renderer.drawPixel(cx - y, cy + x);
      renderer.drawPixel(cx - x, cy + y);
      renderer.drawPixel(cx - x, cy - y);
      renderer.drawPixel(cx - y, cy - x);
      renderer.drawPixel(cx + y, cy - x);
      renderer.drawPixel(cx + x, cy - y);
      y++;
      if (err < 0) {
        err += 2 * y + 1;
      } else {
        x--;
        err += 2 * (y - x) + 1;
      }
    }
  }
  // 用 fillRect 画指针（墨水屏上填充矩形最清晰）
  // 指针整体右下偏移1px，对齐圆的视觉中心
  int pcx = cx + 1, pcy = cy + 1;
  // 时针：9点方向（向左）
  int hLen = radius * 2 / 3;
  renderer.fillRect(pcx - hLen, pcy - 1, hLen + 2, 3, true);
  // 分针：12点方向（向上）
  int mLen = radius - 2;
  renderer.fillRect(pcx - 1, pcy - mLen, 3, mLen + 2, true);
  // 中心点 3x3
  renderer.fillRect(pcx - 1, pcy - 1, 3, 3, true);
}

// 已移除 convertChinesePunctToHalfWidth 函数：
// 保持原始中文标点渲染，使换行计算与渲染使用相同文本，消除行末空白。

// ========== 中文标点全宽检测（与 EPUB ParsedText 一致） ==========
// 判断一个 Unicode 码点是否为中文全角标点（标准模式下需占用一个汉字宽度）
// 范围参考 EPUB 的 isChinesePunctForFullWidth()：
//   U+3000-U+303F: CJK 符号和标点（。、《》〈〉「」【】等）
//   U+FF00-U+FFEF: 全角形式（，！？；：（）等）
//   U+2018-U+201D: 弯引号（''""）
//   U+2014: 破折号（—）  U+2013: 短破折号（–）  U+2026: 省略号（…）
bool isChinesePunctCodepoint(uint32_t cp) {
  return (cp >= 0x3000 && cp <= 0x303F) ||
         (cp >= 0xFF00 && cp <= 0xFFEF) ||
         (cp >= 0x2018 && cp <= 0x201D) ||
         cp == 0x2014 || cp == 0x2013 ||
         cp == 0x2026;
}

// 计算标准模式下中文标点的宽度补偿值
// 标准模式（PUNCT_STANDARD）：将中文标点宽度补偿到汉字宽度
// 紧凑模式（PUNCT_COMPACT）：返回 0，不做补偿
int calculatePunctWidthAdjustment(const GfxRenderer& renderer, int fontId, const std::string& line) {
  if (SETTINGS.chinesePunctWidth != CrossPointSettings::PUNCT_STANDARD) {
    return 0;  // 紧凑模式，无需补偿
  }

  // 汉字参考宽度（与 EPUB 一致，使用"我"字）
  const int cjkCharWidth = renderer.getTextWidth(fontId, "\xe6\x88\x91");
  if (cjkCharWidth <= 0) return 0;

  int adjustment = 0;
  size_t i = 0;
  while (i < line.size()) {
    uint8_t c = static_cast<uint8_t>(line[i]);
    uint32_t cp = 0;
    size_t charLen = 1;

    // UTF-8 解码
    if (c >= 0xF0 && i + 3 < line.size()) {
      cp = ((c & 0x07) << 18) |
           ((static_cast<uint8_t>(line[i + 1]) & 0x3F) << 12) |
           ((static_cast<uint8_t>(line[i + 2]) & 0x3F) << 6) |
           (static_cast<uint8_t>(line[i + 3]) & 0x3F);
      charLen = 4;
    } else if (c >= 0xE0 && i + 2 < line.size()) {
      cp = ((c & 0x0F) << 12) |
           ((static_cast<uint8_t>(line[i + 1]) & 0x3F) << 6) |
           (static_cast<uint8_t>(line[i + 2]) & 0x3F);
      charLen = 3;
    } else if (c >= 0xC0 && i + 1 < line.size()) {
      cp = ((c & 0x1F) << 6) |
           (static_cast<uint8_t>(line[i + 1]) & 0x3F);
      charLen = 2;
    } else {
      cp = c;
      charLen = 1;
    }

    // 检测是否为中文全角标点
    if (isChinesePunctCodepoint(cp)) {
      // 获取该标点的字体自然宽度
      std::string punctStr = line.substr(i, charLen);
      int naturalWidth = renderer.getTextWidth(fontId, punctStr.c_str());
      // 仅当自然宽度小于汉字宽度时才补偿（与 EPUB 逻辑一致）
      if (naturalWidth < cjkCharWidth) {
        adjustment += (cjkCharWidth - naturalWidth);
      }
    }

    i += charLen;
  }

  return adjustment;
}
// =================================================================

}  // namespace

void TxtReaderActivity::taskTrampoline(void* param) {
  auto* self = static_cast<TxtReaderActivity*>(param);
  self->displayTaskLoop();
}

void TxtReaderActivity::onEnter() {
  ActivityWithSubactivity::onEnter();
 

  if (!txt) {
    return;
  }

  // TXT阅读器始终使用竖屏模式
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  renderingMutex = xSemaphoreCreateMutex();

  txt->setupCacheDir();
  loadProgress();

  // 重新进入时强制重新初始化章节（屏幕方向/字体可能已变化）
  // 不调用 onSettingsChanged 因为它会重置 currentPage
  chapter_initialized = false;
  cachedPage = -1;

  // 处理从首页书签笔记跳转过来的情况
  if (APP_STATE.pendingBookmarkPercent >= 0.0f) {
    m_pendingJumpPercent = static_cast<int>(APP_STATE.pendingBookmarkPercent * 100.0f + 0.5f);
    APP_STATE.pendingBookmarkPercent = -1.0f;
  }

  // Save current txt as last opened file and add to recent books
  auto filePath = txt->getPath();
  auto fileName = filePath.substr(filePath.rfind('/') + 1);
  APP_STATE.openEpubPath = filePath;
  APP_STATE.saveToFile();
  RECENT_BOOKS.addBook(filePath, fileName, "", "");

  // Trigger first update
  updateRequired = true;

  // 开始阅读统计会话
  READING_STATS.startSession();

  // 每次进入阅读器时重置自动翻页开关，需用户手动开启
  automaticPageTurnActive = false;
  rollingHalfTurned = false;
  if (SETTINGS.autoPageTurnEnabled) {
    SETTINGS.autoPageTurnEnabled = 0;
    SETTINGS.saveToFile();
  }

  xTaskCreate(&TxtReaderActivity::taskTrampoline, "TxtReaderActivityTask",
              8192,               // Stack size (increased for font loading + page indexing)
              this,               // Parameters
              1,                  // Priority
              &displayTaskHandle  // Task handle
  );
}

void TxtReaderActivity::onExit() {
  ActivityWithSubactivity::onExit();

  // 结束阅读统计会话并保存
  READING_STATS.endSession();

  // Reset orientation back to portrait for the rest of the UI
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  // Wait until not rendering to delete task
  xSemaphoreTake(renderingMutex, portMAX_DELAY);
  if (displayTaskHandle) {
    vTaskDelete(displayTaskHandle);
    displayTaskHandle = nullptr;
  }
  vSemaphoreDelete(renderingMutex);
  renderingMutex = nullptr;
  pageOffsets.clear();
  currentPageLines.clear();
  APP_STATE.readerActivityLoadCount = 0;
  APP_STATE.saveToFile();
  txt.reset();
}

void TxtReaderActivity::loop() {
  // Handle pending go back (deferred to avoid use-after-free)
  if (pendingGoBack) {
    pendingGoBack = false;
    if (onGoBack) {
      onGoBack();
    }
    return;  // Don't access 'this' after callback
  }

  // Handle pending go home (deferred to avoid use-after-free)
  if (pendingGoHome) {
    pendingGoHome = false;
    if (onGoHome) {
      onGoHome();
    }
    return;  // Don't access 'this' after callback
  }

  if (subActivity) {
    subActivity->loop();
    return;
  }

  // 自动翻页逻辑：在所有其他处理之前检查，以便优先处理取消操作
  if (automaticPageTurnActive) {
    // 按下 Confirm 或 Back 键取消自动翻页（跳过长按后的松手事件）
    if (!skipNextButtonCheck &&
        (mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
         mappedInput.wasReleased(MappedInputManager::Button::Back))) {
      automaticPageTurnActive = false;
      rollingMode = false;
      rollingHalfTurned = false;
      if (SETTINGS.autoPageTurnEnabled) {
        SETTINGS.autoPageTurnEnabled = 0;
        SETTINGS.saveToFile();
      }
      updateRequired = true;
      return;
    }

    // 在自动翻页期间也需要清除 skipNextButtonCheck
    if (skipNextButtonCheck) {
      const bool confirmCleared = !mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
                                  !mappedInput.wasReleased(MappedInputManager::Button::Confirm);
      const bool backCleared = !mappedInput.isPressed(MappedInputManager::Button::Back) &&
                               !mappedInput.wasReleased(MappedInputManager::Button::Back);
      if (confirmCleared && backCleared) {
        skipNextButtonCheck = false;
      }
      return;
    }

    // 若渲染正在进行，跳过本轮（等渲染完成后再计时）
    if (!APP_STATE.isRenderComplete) {
      return;
    }

    // 到达翻页时间间隔，执行翻页
    if ((millis() - lastAutoPageTurnTime) >= pageTurnDuration) {
      // 横屏双页模式：绕过卷帘机制，左右交替接收新页
      if (isLandscapeDualPage() && rollingMode) {
        rollingHalfTurned = false;
        if (dualNextLeft) {
          // 左侧更新：新左页 = 当前右页 + 1
          int newLeft = dualRightPage + 1;
          if (dualRightPage >= 0 && newLeft < totalPages) {
            currentPage = newLeft;
            dualNextLeft = false;
          } else {
            // 已到章节末，进入下一章
            chapternum++;
            chapter_initialized = false;
            pageOffsets.clear();
            totalPages = 0;
            currentPage = 0;
            dualRightPage = -1;
            dualNextLeft = true;
          }
        } else {
          // 右侧更新：新右页 = 当前左页 + 1
          int newRight = currentPage + 1;
          if (newRight < totalPages) {
            dualRightPage = newRight;
            dualNextLeft = true;
          } else {
            // 左侧已是最后一页，进入下一章
            chapternum++;
            chapter_initialized = false;
            pageOffsets.clear();
            totalPages = 0;
            currentPage = 0;
            dualRightPage = -1;
            dualNextLeft = true;
          }
        }
        lastAutoPageTurnTime = millis();
        updateRequired = true;
        return;
      }

      // 卷帘模式第一阶段：触发半屏翻转（显示下一页顶部 + 当前页底部）
      if (rollingMode && !rollingHalfTurned) {
        rollingHalfTurned = true;
        lastAutoPageTurnTime = millis();
        updateRequired = true;
        return;
      }

      // 完整翻页（普通模式，或卷帘模式第二阶段）
      rollingHalfTurned = false;
      if (currentPage < totalPages - 1) {
        currentPage++;
      } else {
        chapternum++;
        chapter_initialized = false;
        pageOffsets.clear();
        totalPages = 0;
        currentPage = 0;
      }
      lastAutoPageTurnTime = millis();
      updateRequired = true;
      return;
    }
    return;  // 等待计时器到期
  }

  // 从设置中读取全局下一页模式状态
  globalNextPageMode = (SETTINGS.globalNextPageModeEnabled != 0);

  // 长按菜单键 (Confirm) 执行映射功能 (1 秒以上)
  if (mappedInput.isPressed(MappedInputManager::Button::Confirm) && mappedInput.getHeldTime() >= 1000) {
    if (!globalNextPageModeToggled) {
      globalNextPageModeToggled = true;
      skipNextButtonCheck = true;
      const uint8_t action = SETTINGS.longPressConfirmAction;
      if (action == 0) {
        globalNextPageMode = !globalNextPageMode;
        SETTINGS.globalNextPageModeEnabled = globalNextPageMode ? 1 : 0;
        SETTINGS.saveToFile();
        xSemaphoreTake(renderingMutex, portMAX_DELAY);
        GUI.drawPopup(renderer, globalNextPageMode ? L(Str::kGlobalNextPageModeOn) : L(Str::kGlobalNextPageModeOff));
        renderer.displayBuffer();
        xSemaphoreGive(renderingMutex);
      } else if (action == 1) {
        // 切换蓝牙
        try {
          auto& btMgr = BluetoothHIDManager::getInstance();
          if (btMgr.isEnabled()) {
            btMgr.disable();
            SETTINGS.bluetoothEnabled = 0;
            SETTINGS.saveToFile();
            xSemaphoreTake(renderingMutex, portMAX_DELAY);
            GUI.drawPopup(renderer, L(Str::kBTClosed));
            renderer.displayBuffer();
            xSemaphoreGive(renderingMutex);
          } else {
            GUI.drawPopup(renderer, L(Str::kBTConnectingEllipsis));
            renderer.displayBuffer(HalDisplay::FAST_REFRESH);
            SETTINGS.bluetoothEnabled = 1;
            SETTINGS.saveToFile();
            bool connected = false;
            if (btMgr.enable()) {
              btMgr.startScan(2000);
              std::string lastAddr, lastName;
              if (btMgr.loadLastConnectedDevice(lastAddr, lastName) && !lastAddr.empty()) {
                unsigned long btStart = millis();
                while (millis() - btStart < 3000) {
                  if (btMgr.connectToDevice(lastAddr)) { connected = true; break; }
                  delay(200);
                }
              }
              btMgr.stopScan();
              if (!connected) { btMgr.disable(); SETTINGS.bluetoothEnabled = 0; SETTINGS.saveToFile(); }
            } else { SETTINGS.bluetoothEnabled = 0; SETTINGS.saveToFile(); }
            xSemaphoreTake(renderingMutex, portMAX_DELAY);
            GUI.drawPopup(renderer, connected ? L(Str::kBTConnected) : L(Str::kBTConnectFailed));
            renderer.displayBuffer();
            xSemaphoreGive(renderingMutex);
          }
        } catch (...) {
          xSemaphoreTake(renderingMutex, portMAX_DELAY);
          GUI.drawPopup(renderer, L(Str::kBTError));
          renderer.displayBuffer();
          xSemaphoreGive(renderingMutex);
        }
      } else if (action == 2) {
        SETTINGS.autoPageTurnEnabled = SETTINGS.autoPageTurnEnabled ? 0 : 1;
        SETTINGS.saveToFile();
        xSemaphoreTake(renderingMutex, portMAX_DELAY);
        GUI.drawPopup(renderer, SETTINGS.autoPageTurnEnabled ? L(Str::kAutoPageTurnOn) : L(Str::kAutoPageTurnOff));
        renderer.displayBuffer();
        xSemaphoreGive(renderingMutex);
        if (SETTINGS.autoPageTurnEnabled) applyAutoPageTurnSettings();
      } else if (action == 3) {
        SETTINGS.textAntiAliasing = SETTINGS.textAntiAliasing ? 0 : 1;
        SETTINGS.saveToFile();
        xSemaphoreTake(renderingMutex, portMAX_DELAY);
        GUI.drawPopup(renderer, SETTINGS.textAntiAliasing ? L(Str::kAntiAliasingOn) : L(Str::kAntiAliasingOff));
        renderer.displayBuffer();
        xSemaphoreGive(renderingMutex);
        updateRequired = true;
      } else if (action == 4) {
        SETTINGS.epubDarkMode = SETTINGS.epubDarkMode ? 0 : 1;
        SETTINGS.saveToFile();
        xSemaphoreTake(renderingMutex, portMAX_DELAY);
        GUI.drawPopup(renderer, SETTINGS.epubDarkMode ? L(Str::kDarkModeOn) : L(Str::kDarkModeOff));
        renderer.displayBuffer();
        xSemaphoreGive(renderingMutex);
        updateRequired = true;
      }
    }
    return;
  }

  // 重置长按标志
  if (!mappedInput.isPressed(MappedInputManager::Button::Confirm)) {
    globalNextPageModeToggled = false;
  }

  // 吸收长按后的松手事件
  if (skipNextButtonCheck) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
        !mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      skipNextButtonCheck = false;
    }
    return;
  }

  // 全局下一页模式：所有按键（除 Confirm 和 Power）都是下一页，Power 是上一页
  if (globalNextPageMode) {
    // Confirm 短按：打开菜单
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      openMenu();
      return;
    }

    // Power 键：上一页
    const bool longPressPageBack = mappedInput.wasReleased(MappedInputManager::Button::Power);
    if (longPressPageBack) {
      if (currentPage > 0) {
        currentPage--;
      } else if (chapternum > 0) {
        chapternum--;
        chapter_initialized = false;
        pageOffsets.clear();
        totalPages = 0;
        chapter_initializeReader(chapternum);
        currentPage = totalPages > 0 ? totalPages - 1 : 0;
      }
      updateRequired = true;
      return;
    }

    // 其他任意按键释放：下一页
    const bool anyButtonReleased = mappedInput.wasReleased(MappedInputManager::Button::Up) ||
                                   mappedInput.wasReleased(MappedInputManager::Button::Down) ||
                                   mappedInput.wasReleased(MappedInputManager::Button::Left) ||
                                   mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                                   mappedInput.wasReleased(MappedInputManager::Button::PageBack) ||
                                   mappedInput.wasReleased(MappedInputManager::Button::PageForward);
    if (anyButtonReleased) {
      if (currentPage < totalPages - 1) {
        currentPage++;
      } else {
        chapternum++;
        chapter_initialized = false;
        pageOffsets.clear();
        totalPages = 0;
        currentPage = 0;
      }
      updateRequired = true;
      return;
    }
    return; // 跳过正常翻页逻辑
  }

  // 打开菜单（短按 Confirm）
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    openMenu();
  }
  // Long press BACK (1s+) goes directly to home
  if (mappedInput.isPressed(MappedInputManager::Button::Back) && mappedInput.getHeldTime() >= goHomeMs) {
    pendingGoHome = true;
    return;
  }

  // Short press BACK goes to file selection
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    pendingGoBack = true;
    return;
  }

  // When long-press chapter skip is disabled, turn pages on press instead of release.
  const bool usePressForPageTurn = !SETTINGS.longPressChapterSkip;

#ifdef CROSSPOINT_X3
  // 自动旋转检查
  if (SETTINGS.autoRotateEnabled && tiltDetector.isReady()) {
    uint8_t detected = tiltDetector.getDetectedOrientation();
    if (detected != SETTINGS.orientation) {
      Serial.printf("[%lu] [TXT] Auto-rotate: %d -> %d\n", millis(), SETTINGS.orientation, detected);
      SETTINGS.orientation = detected;
      SETTINGS.saveToFile();
      switch (SETTINGS.orientation) {
        case CrossPointSettings::ORIENTATION::PORTRAIT:
          renderer.setOrientation(GfxRenderer::Orientation::Portrait); break;
        case CrossPointSettings::ORIENTATION::LANDSCAPE_CW:
          renderer.setOrientation(GfxRenderer::Orientation::LandscapeClockwise); break;
        case CrossPointSettings::ORIENTATION::INVERTED:
          renderer.setOrientation(GfxRenderer::Orientation::PortraitInverted); break;
        case CrossPointSettings::ORIENTATION::LANDSCAPE_CCW:
          renderer.setOrientation(GfxRenderer::Orientation::LandscapeCounterClockwise); break;
        default: break;
      }
      onSettingsChanged();
      updateRequired = true;
      return;
    }
  }
#endif

  const bool prevTriggered = usePressForPageTurn ? (mappedInput.wasPressed(MappedInputManager::Button::PageBack) ||
                                                    mappedInput.wasPressed(MappedInputManager::Button::Left))
                                                 : (mappedInput.wasReleased(MappedInputManager::Button::PageBack) ||
                                                    mappedInput.wasReleased(MappedInputManager::Button::Left));
  const bool powerPageTurn = SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::PAGE_TURN &&
                             mappedInput.wasReleased(MappedInputManager::Button::Power);
  const bool nextTriggered = usePressForPageTurn
                                 ? (mappedInput.wasPressed(MappedInputManager::Button::PageForward) || powerPageTurn ||
                                    mappedInput.wasPressed(MappedInputManager::Button::Right))
                                 : (mappedInput.wasReleased(MappedInputManager::Button::PageForward) || powerPageTurn ||
                                    mappedInput.wasReleased(MappedInputManager::Button::Right));

  if (!prevTriggered && !nextTriggered) {
    return;
  }

  if (prevTriggered) {
    const int step = isLandscapeDualPage() ? 2 : 1;
    if (currentPage - step >= 0) {
      currentPage -= step;
      dualRightPage = -1; dualNextLeft = true;  // 手动翻页重置双页状态
      updateRequired = true;
    } else if (currentPage > 0) {
      currentPage = 0;
      dualRightPage = -1; dualNextLeft = true;
      updateRequired = true;
    } else if (chapternum > 0) {
      // 上一章：重置状态 + 切换章节（延迟到 renderScreen 中初始化，避免竞争条件）
      chapternum--;
      chapter_initialized = false;
      pageOffsets.clear();
      totalPages = 0;
      cachedPage = -1;
      currentPage = -1;  // 标记为需要跳到最后一页（renderScreen 中处理）
      dualRightPage = -1; dualNextLeft = true;
      updateRequired = true;
      Serial.printf("[%lu] [TRS] Switch to chapter %d (prev)\n", millis(), chapternum);
    }
  } else if (nextTriggered) {
    const int step = isLandscapeDualPage() ? 2 : 1;
    if (currentPage + step <= totalPages - 1) {
      currentPage += step;
      dualRightPage = -1; dualNextLeft = true;  // 手动翻页重置双页状态
      updateRequired = true;
    } else if (currentPage < totalPages - 1) {
      currentPage = totalPages - 1;
      dualRightPage = -1; dualNextLeft = true;
      updateRequired = true;
    } else {
      // 下一章：先获取总章节数，避免越界
      //int totalChapters = txt->getTotalChapters(); // todo
      //if (chapternum < totalChapters - 1) {
        chapternum++;
        chapter_initialized = false;  // 重置初始化标记
        pageOffsets.clear();          // 清空上一章节页码
        totalPages = 0;               // 重置总页数
        currentPage = 0;
        updateRequired = true;
        Serial.printf("[%lu] [TRS] Switch to chapter %d (next), start from page 0\n", millis(), chapternum);
      //}
    }
  }
}



void TxtReaderActivity::openMenu() {
  xSemaphoreTake(renderingMutex, portMAX_DELAY);

  int bookProgressPercent = 0;
  {
    const size_t fs = txt ? txt->getFileSize() : 0;
    if (fs > 0 && currentPage >= 0 && currentPage < (int)pageOffsets.size()) {
      bookProgressPercent = static_cast<int>(static_cast<float>(pageOffsets[currentPage]) * 100.0f / static_cast<float>(fs) + 0.5f);
    }
    if (bookProgressPercent > 100) bookProgressPercent = 100;
    if (bookProgressPercent < 0) bookProgressPercent = 0;
  }

  std::string title = txt ? txt->getTitle() : "TXT";

  exitActivity();
  enterNewActivity(new EpubReaderMenuActivity(
      this->renderer, this->mappedInput, title, currentPage + 1, totalPages, bookProgressPercent,
      SETTINGS.orientation,
      // onBack: 恢复阅读
      [this](uint8_t newOrientation) {
        bool needRebuild = false;
        
        if (newOrientation != SETTINGS.orientation) {
          SETTINGS.orientation = newOrientation;
          SETTINGS.saveToFile();
          needRebuild = true;
        }
        exitActivity();
        // 应用屏幕方向
        switch (SETTINGS.orientation) {
          case CrossPointSettings::ORIENTATION::PORTRAIT:
            renderer.setOrientation(GfxRenderer::Orientation::Portrait); break;
          case CrossPointSettings::ORIENTATION::LANDSCAPE_CW:
            renderer.setOrientation(GfxRenderer::Orientation::LandscapeClockwise); break;
          case CrossPointSettings::ORIENTATION::INVERTED:
            renderer.setOrientation(GfxRenderer::Orientation::PortraitInverted); break;
          case CrossPointSettings::ORIENTATION::LANDSCAPE_CCW:
            renderer.setOrientation(GfxRenderer::Orientation::LandscapeCounterClockwise); break;
          default: break;
        }
        // 检测字体/排版设置是否变化
        if (cachedFontId != SETTINGS.getReaderFontId() ||
            cachedParagraphAlignment != SETTINGS.paragraphAlignment ||
            wordSpacing != SETTINGS.wordSpacing ||
            needIndent != SETTINGS.firstlineintented) {
          needRebuild = true;
        }
        if (needRebuild) {
          EpdFontLoader::loadFontsFromSd(renderer);
          onSettingsChanged();
        }
        applyAutoPageTurnSettings();
        updateRequired = true;
      },
      // onAction: 处理菜单操作
      [this](EpubReaderMenuActivity::MenuAction action) {
        handleMenuAction(action);
      }));

  xSemaphoreGive(renderingMutex);
}

void TxtReaderActivity::handleMenuAction(EpubReaderMenuActivity::MenuAction action) {
  switch (action) {
    case EpubReaderMenuActivity::MenuAction::SELECT_CHAPTER: {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new TxtReaderChapterSelectionActivity(
          this->renderer, this->mappedInput, txt, chapternum,
          [this] {
            exitActivity();
            updateRequired = true;
          },
          [this](const int newChapterNum) {
            chapternum = newChapterNum;
            chapter_initialized = false;
            pageOffsets.clear();
            totalPages = 0;
            currentPage = 0;
            updateRequired = true;
            exitActivity();
            updateRequired = true;
          }));
      xSemaphoreGive(renderingMutex);
      break;
    }
    case EpubReaderMenuActivity::MenuAction::GO_TO_PERCENT: {
      int bookProgressPercent = 0;
      {
        const size_t fs = txt ? txt->getFileSize() : 0;
        if (fs > 0 && currentPage >= 0 && currentPage < (int)pageOffsets.size()) {
          bookProgressPercent = static_cast<int>(static_cast<float>(pageOffsets[currentPage]) * 100.0f / static_cast<float>(fs) + 0.5f);
        }
        if (bookProgressPercent > 100) bookProgressPercent = 100;
        if (bookProgressPercent < 0) bookProgressPercent = 0;
      }

      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new EpubReaderPercentSelectionActivity(
          renderer, mappedInput, bookProgressPercent,
          [this](const int percent) {
            goToPercent(percent);
            exitActivity();
            updateRequired = true;
          },
          [this]() {
            exitActivity();
            updateRequired = true;
          }));
      xSemaphoreGive(renderingMutex);
      break;
    }
    case EpubReaderMenuActivity::MenuAction::ROTATE_SCREEN: {
      // Orientation is already applied by the menu's onBack callback.
      // If it reaches here, just apply and rebuild.
      onSettingsChanged();
      break;
    }
    case EpubReaderMenuActivity::MenuAction::TOGGLE_ANTI_ALIAS: {
      // Toggled in menu; just mark update needed for re-render.
      updateRequired = true;
      break;
    }
    case EpubReaderMenuActivity::MenuAction::TOGGLE_DARK_MODE: {
      // Toggled in menu; just mark update needed for re-render.
      updateRequired = true;
      break;
    }
    case EpubReaderMenuActivity::MenuAction::TOGGLE_FONT: {
      // Font toggled in menu; rebuild pagination with new font.
      onSettingsChanged();
      break;
    }
    case EpubReaderMenuActivity::MenuAction::SELECT_EXTERNAL_FONT: {
      // External font selected in menu; rebuild pagination with new font.
      onSettingsChanged();
      break;
    }
    case EpubReaderMenuActivity::MenuAction::READER_SETTINGS: {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new EpubReaderSettingsActivity(
          renderer, mappedInput, [this] {
            exitActivity();
            onSettingsChanged();
          }));
      xSemaphoreGive(renderingMutex);
      break;
    }
    case EpubReaderMenuActivity::MenuAction::AUTO_PAGE_TURN: {
      // Apply automatic page turn settings from SETTINGS
      applyAutoPageTurnSettings();
      break;
    }
    case EpubReaderMenuActivity::MenuAction::TOGGLE_GLOBAL_NEXT_PAGE: {
      // Toggled in menu; no additional action needed.
      break;
    }
    case EpubReaderMenuActivity::MenuAction::BLUETOOTH_SETTINGS: {
      // Defer bluetooth settings to avoid race condition with display task
      pendingBluetoothSettings = true;
      break;
    }
    case EpubReaderMenuActivity::MenuAction::DELETE_CACHE: {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      if (txt) {
        // Backup current progress
        int backupChapter = chapternum;
        int backupPage = currentPage;

        // Clear the cache directory
        std::string cachePath = txt->getCachePath();
        SdMan.removeDir(cachePath.c_str());

        // Re-setup the cache directory
        txt->setupCacheDir();

        // Reset state for re-initialization
        chapter_initialized = false;
        pageOffsets.clear();
        totalPages = 0;

        // Restore progress
        chapternum = backupChapter;
        currentPage = backupPage;
      }
      xSemaphoreGive(renderingMutex);
      // Go home after cache clear (same pattern as EpubReaderActivity)
      pendingGoHome = true;
      break;
    }
    case EpubReaderMenuActivity::MenuAction::GO_HOME: {
      pendingGoHome = true;
      break;
    }
    case EpubReaderMenuActivity::MenuAction::ADD_BOOKMARK: {
      // 提取当前页前5个非空格 UTF-8 字符作为书签标题前缀
      std::string titlePrefix;
      if (!currentPageLines.empty()) {
        for (const auto& pageLine : currentPageLines) {
          const unsigned char* ptr = reinterpret_cast<const unsigned char*>(pageLine.c_str());
          while (*ptr && titlePrefix.size() < 30) {
            if (*ptr == ' ' || *ptr == '\t') { ptr++; continue; }
            // 跳过全角空格
            if (*ptr == 0xE3 && *(ptr+1) == 0x80 && *(ptr+2) == 0x80) { ptr += 3; continue; }
            const unsigned char* charStart = ptr;
            // UTF-8 字符前进
            if (*ptr >= 0xF0) ptr += 4;
            else if (*ptr >= 0xE0) ptr += 3;
            else if (*ptr >= 0xC0) ptr += 2;
            else ptr += 1;
            titlePrefix.append(reinterpret_cast<const char*>(charStart), ptr - charStart);
            // 计算字符数（非字节数）
            static int charCount = 0;
            charCount++;
            if (charCount >= 5) { charCount = 0; break; }
          }
          if (titlePrefix.size() >= 15) break; // 5个中文字符约15字节
        }
      }

      // 计算全书进度
      float bookProgress = 0.0f;
      {
        const size_t fs = txt->getFileSize();
        if (fs > 0 && currentPage >= 0 && currentPage < (int)pageOffsets.size()) {
          bookProgress = static_cast<float>(pageOffsets[currentPage]) / static_cast<float>(fs);
        }
      }
      int percentInt = static_cast<int>(bookProgress * 100.0f + 0.5f);

      // 构建书签标题
      std::string bmTitle;
      if (!titlePrefix.empty()) bmTitle = titlePrefix + "...";
      bmTitle += L3("（第", "（第", " (p. ") + std::to_string(currentPage + 1) + L3("页, ", "頁, ", ", ") + std::to_string(percentInt) + L3("%）", "%）", "%)");

      Bookmark bm;
      bm.title = bmTitle;
      bm.percentage = bookProgress;
      bm.spineIndex = chapternum; // TXT 用 chapternum 代替 spineIndex
      bm.page = currentPage;
      bm.timestamp = static_cast<int64_t>(millis());
      bm.bookPath = txt->getPath();
      bm.bookTitle = txt->getTitle();

      // 尝试获取真实时间戳
      {
        struct timeval tv;
        gettimeofday(&tv, nullptr);
        if (tv.tv_sec > 1704067200) {
          bm.timestamp = static_cast<int64_t>(tv.tv_sec) * 1000 + tv.tv_usec / 1000;
        }
      }

      const std::string bookMd5 = BookmarkStore::calculateBookMd5(txt->getPath());
      BookmarkStore::addBookmark(bookMd5, bm);

      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      GUI.drawPopup(renderer, L(Str::kBookmarkAdded));
      renderer.displayBuffer();
      xSemaphoreGive(renderingMutex);
      break;
    }
    case EpubReaderMenuActivity::MenuAction::BOOKMARK_MANAGER: {
      const std::string bookMd5 = BookmarkStore::calculateBookMd5(txt->getPath());
      auto bookmarks = BookmarkStore::loadBookmarks(bookMd5);

      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new BookmarkManagerActivity(
          renderer, mappedInput, std::move(bookmarks),
          [this]() {
            exitActivity();
            updateRequired = true;
          },
          [this](float percentage) {
            // 跳转到书签位置
            goToPercent(static_cast<int>(percentage * 100.0f + 0.5f));
            exitActivity();
            updateRequired = true;
          },
          [this, bookMd5](int index) {
            BookmarkStore::deleteBookmark(bookMd5, index);
          }));
      xSemaphoreGive(renderingMutex);
      break;
    }
    case EpubReaderMenuActivity::MenuAction::SYNC:
    case EpubReaderMenuActivity::MenuAction::SYNCY: {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      GUI.drawPopup(renderer, L(Str::kTxtSyncNotSupported));
      renderer.displayBuffer();
      xSemaphoreGive(renderingMutex);
      break;
    }
    default:
      break;
  }
}

void TxtReaderActivity::onSettingsChanged() {
  chapter_initialized = false;
  pageOffsets.clear();
  totalPages = 0;
  currentPage = 0;
  cachedPage = -1;  // 设置变更后清除页面缓存，强制重新加载

  // Update cached typesetting parameters so the next chapter_initializeReader()
  // uses fresh values and the page-index cache is correctly invalidated.
  cachedFontId = SETTINGS.getReaderFontId();
  cachedParagraphAlignment = SETTINGS.paragraphAlignment;
  wordSpacing = SETTINGS.wordSpacing;
  needIndent = SETTINGS.firstlineintented;
  cachedScreenMargin = SETTINGS.screenMargin_Top + SETTINGS.screenMargin_Left +
                       SETTINGS.screenMargin_Right + SETTINGS.screenMargin_Bottom;

  updateRequired = true;
}

void TxtReaderActivity::goToPercent(int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (!txt) return;

  // 根据全书百分比计算目标字节偏移
  const size_t fileSize = txt->getFileSize();
  const size_t targetOffset = static_cast<size_t>(static_cast<float>(percent) / 100.0f * fileSize);

  Serial.printf("[%lu] [TRS] goToPercent(%d): targetOffset=%zu, fileSize=%zu\n", millis(), percent, targetOffset, fileSize);

  // 查找目标偏移所在的章节
  int targetChapter = chapternum;
  {
    // 确保章节数据已解析
    const int page = chapternum / 25 + 1;
    const int pagebegin = (page - 1) * 25;
    txt->parseChapterIndexAndOffset(pagebegin);
  }
  
  for (int ch = 0; ch < 10000; ch++) {
    size_t chBegin = txt->getChapterOffsetByIndex(ch);
    size_t chEnd = txt->getChapterendOffsetByIndex(ch);
    if (chBegin == 0 && chEnd == 0 && ch > 0) break;
    if (chEnd == 0) chEnd = fileSize;
    
    // 确保该章节的数据已解析
    if (chBegin == 0 && ch > 0) {
      const int pg = ch / 25 + 1;
      txt->parseChapterIndexAndOffset((pg - 1) * 25);
      chBegin = txt->getChapterOffsetByIndex(ch);
      chEnd = txt->getChapterendOffsetByIndex(ch);
      if (chBegin == 0 && chEnd == 0) break;
      if (chEnd == 0) chEnd = fileSize;
    }
    
    if (targetOffset >= chBegin && targetOffset < chEnd) {
      targetChapter = ch;
      break;
    }
  }

  // 如果需要切换章节
  if (targetChapter != chapternum) {
    chapternum = targetChapter;
    chapter_initialized = false;
    pageOffsets.clear();
    totalPages = 0;
    cachedPage = -1;
  }

  // 确保章节已初始化
  if (!chapter_initialized) {
    chapter_initializeReader(chapternum);
  }

  if (totalPages <= 0) return;

  // 在目标章节内，找到最接近 targetOffset 的页面
  int targetPage = 0;
  for (int i = 0; i < (int)pageOffsets.size(); i++) {
    if (pageOffsets[i] <= targetOffset) {
      targetPage = i;
    } else {
      break;
    }
  }

  currentPage = targetPage;
  cachedPage = -1;
  updateRequired = true;
  Serial.printf("[%lu] [TRS] goToPercent: chapter=%d, page=%d/%d\n", millis(), chapternum, currentPage, totalPages);
}

void TxtReaderActivity::applyAutoPageTurnSettings() {
  // Always reset rolling state when applying settings
  rollingMode = false;
  rollingHalfTurned = false;

  if (!SETTINGS.autoPageTurnEnabled) {
    automaticPageTurnActive = false;
    Serial.printf("[%lu] [TRS] Auto page turn disabled\n", millis());
    return;
  }

  // Set up auto page turn from SETTINGS
  lastAutoPageTurnTime = millis();
  pageTurnDuration = SETTINGS.autoPageTurnInterval * 1000UL;
  automaticPageTurnActive = true;
  rollingMode = (SETTINGS.autoPageTurnMode == 1);  // 0=full, 1=rolling

  if (rollingMode) {
    Serial.printf("[%lu] [TRS] Rolling auto-turn enabled: interval %ds\n",
                  millis(), SETTINGS.autoPageTurnInterval);
  } else {
    Serial.printf("[%lu] [TRS] Auto page turn enabled: interval %ds\n",
                  millis(), SETTINGS.autoPageTurnInterval);
  }
}

void TxtReaderActivity::displayTaskLoop() {
  while (true) {
    if (updateRequired) {
      updateRequired = false;
      Serial.printf("[%lu] [TRS] === renderScreen START ===\n", millis());
      APP_STATE.isRenderComplete = false;
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      renderScreen();
      APP_STATE.isRenderComplete = true;
      APP_STATE.saveToFile();
      xSemaphoreGive(renderingMutex);
      Serial.printf("[%lu] [TRS] === renderScreen END ===\n", millis());
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}


void TxtReaderActivity::chapter_initializeReader(int chapter_num) {
  if (chapter_initialized) {
    return;
  }

  // 章节重新初始化时清除页面缓存
  cachedPage = -1;

  // 校验章节索引合法性
  if (chapter_num < 0 ) {
    chapter_initialized = true;
    return;
  }

  // Store current settings for cache validation
  cachedFontId = SETTINGS.getReaderFontId();
  cachedParagraphAlignment = SETTINGS.paragraphAlignment;
  cachedScreenMargin = SETTINGS.screenMargin_Top + SETTINGS.screenMargin_Left +
                       SETTINGS.screenMargin_Right + SETTINGS.screenMargin_Bottom;

  // Calculate viewport dimensions
  int orientedMarginTop, orientedMarginRight, orientedMarginBottom, orientedMarginLeft;
  renderer.getOrientedViewableTRBL(&orientedMarginTop, &orientedMarginRight, &orientedMarginBottom,
                                   &orientedMarginLeft);


  auto metrics = UITheme::getInstance().getMetrics();

  // Add status bar margin
  if (SETTINGS.statusBar != CrossPointSettings::STATUS_BAR_MODE::NONE) {
    const bool showProgressBar = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::BOOK_PROGRESS_BAR ||
                                 SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::ONLY_BOOK_PROGRESS_BAR ||
                                 SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::CHAPTER_PROGRESS_BAR;
    orientedMarginBottom += statusBarMargin  +
                            (showProgressBar ? (metrics.bookProgressBarHeight + progressBarMarginTop) : 0);
  }
  orientedMarginTop += SETTINGS.screenMargin_Top;
  orientedMarginLeft += SETTINGS.screenMargin_Left;
  orientedMarginRight += SETTINGS.screenMargin_Right;
  orientedMarginBottom += SETTINGS.screenMargin_Bottom;
  
  viewportWidth = renderer.getScreenWidth() - orientedMarginLeft - orientedMarginRight;
  if (isLandscapeDualPage()) {
    // 展开内侧间距 = 装订线间隙 + 左页右边距 + 右页左边距（均取用户设置内侧边距值）
    viewportWidth = (viewportWidth - DUAL_PAGE_GUTTER - SETTINGS.screenMargin_Right - SETTINGS.screenMargin_Left) / 2;
  }
  const int viewportHeight = renderer.getScreenHeight() - orientedMarginTop - orientedMarginBottom;
  //行距加这里？
  float lineHeight = renderer.getLineHeight(cachedFontId)* SETTINGS.getReaderLineCompression();

  linesPerPage = viewportHeight / lineHeight;
  if (linesPerPage < 1) linesPerPage = 1;

  Serial.printf("[%lu] [TRS] Viewport: %dx%d, lines per page: %d (chapter %d)\n", millis(), viewportWidth, viewportHeight,
                linesPerPage, chapter_num);

  // 始终加载章节标题数据（状态栏需要显示章节标题）
  {
    const int page = chapter_num / 25 + 1;
    static int parsedPage = -1;
    const int pagebegin = (page - 1) * 25;
    if (parsedPage != page) {
      txt->parseChapterIndexAndOffset(pagebegin);
      parsedPage = page;
    }
  }

  if (!chapter_loadPageIndexCache(chapter_num)) {
    // Cache not found, build page index for current chapter
    const int page=chapter_num/25+1;
    const int pagebegin=(page-1)*25;
    Serial.printf("[%lu] [TRS] load txtchapter: %d \n", millis(), chapter_num);
    //当前章节的范围
    //加一个多次尝试，避免empty file出现过多
    // 带5次重试的章节起始偏移量获取
    size_t chapterOffsetbegin = 0;
    for(int r=0; r<5 && (chapterOffsetbegin=txt->getChapterOffsetByIndex(chapter_num))==0; r++) {
      txt->parseChapterIndexAndOffset(pagebegin);
        vTaskDelay(50/portTICK_PERIOD_MS);
        Serial.printf("[TRS] Retry get chapter %d offset (attempt %d)\n", chapter_num, r+1);
    }

    // 带5次重试的章节结束偏移量获取
    size_t chapterOffsetend = 0;
    for(int r=0; r<5 && (chapterOffsetend=txt->getChapterendOffsetByIndex(chapter_num))==0; r++) {
      txt->parseChapterIndexAndOffset(pagebegin);
        vTaskDelay(50/portTICK_PERIOD_MS);
        Serial.printf("[TRS] Retry get chapter %d offset (attempt %d)\n", chapter_num, r+1);
    }


    // 处理最后一章：结束位置为文件末尾
    if (chapterOffsetend == 0 || chapterOffsetend <= chapterOffsetbegin) {
      chapterOffsetend = txt->getFileSize();
    }
    //加个判断防止解析全书
    if (chapterOffsetend - chapterOffsetbegin > 100000) {
    Serial.printf("[%lu] [TRS] 章节读取失败，确认键进入目录重选\n", 
                  millis());
    return;
   }
    buildPageIndex(chapterOffsetbegin, chapterOffsetend - 1);
    //保存为章节缓存
    chapter_savePageIndexCache(chapter_num);
  }

  // 修改为章节进度
  //loadProgress();

  chapter_initialized = true;
}

void TxtReaderActivity::buildPageIndex(size_t beginByte, size_t endByte) {
  pageOffsets.clear();
  
  // 1. 参数合法性校验，避免越界
  const size_t fileSize = txt->getFileSize();
  beginByte = std::min(beginByte, fileSize);  
  endByte = std::min(endByte, fileSize);    
  if (beginByte >= endByte) {
    Serial.printf("[%lu] [TRS] Invalid range: begin=%zu, end=%zu (file size=%zu)\n", 
                  millis(), beginByte, endByte, fileSize);
    totalPages = 0;
    return;
  }

  // 2. 初始页从指定的beginByte开始
  pageOffsets.push_back(beginByte);  

  size_t offset = beginByte;
  Serial.printf("[%lu] [TRS] Building page index from %zu to %zu bytes...\n", 
                millis(), beginByte, endByte);

  // ========== 优化：一次性读取整个章节到内存，避免重复 SD 卡 I/O ==========
  const size_t chapterSize = endByte - beginByte;
  uint8_t* chapterBuf = nullptr;
  bool useChapterBuf = false;
  
  // 章节小于 32KB 时一次性读入内存（ESP32-C3 有 320KB RAM）
  if (chapterSize > 0 && chapterSize <= 32 * 1024) {
    chapterBuf = static_cast<uint8_t*>(malloc(chapterSize + 1));
    if (chapterBuf) {
      if (txt->readContent(chapterBuf, beginByte, chapterSize, false)) {
        chapterBuf[chapterSize] = '\0';
        useChapterBuf = true;
        Serial.printf("[%lu] [TRS] Chapter loaded to RAM: %zu bytes\n", millis(), chapterSize);
      } else {
        free(chapterBuf);
        chapterBuf = nullptr;
      }
    }
  }

  // 页面计数器，用于控制进度更新频率
  int pageCount = 0;

  // 使用 loadPageAtOffset 构建索引（预读 buffer 避免重复 SD I/O，保证分页一致性）
  std::vector<std::string> tempLines;
  while (offset < endByte) {
    tempLines.clear();
    size_t nextOffset = offset;

    if (useChapterBuf) {
      if (!loadPageAtOffset(offset, endByte, tempLines, nextOffset,
                            chapterBuf, beginByte, chapterSize)) break;
    } else {
      if (!loadPageAtOffset(offset, endByte, tempLines, nextOffset)) break;
    }
    if (nextOffset <= offset) break;

    // 如果本页没有产生任何内容行（全是空行/空白），跳过不计为一页
    if (tempLines.empty()) {
      offset = nextOffset;
      continue;
    }

    offset = nextOffset;
    if (offset < endByte) {
      pageOffsets.push_back(offset);
    }
    pageCount++;
  }

  totalPages = pageOffsets.size();
  Serial.printf("[%lu] [TRS] Built page index: %d pages (range %zu-%zu bytes)\n", 
                millis(), totalPages, beginByte, endByte);
  
  // 释放预读 buffer
  if (chapterBuf) {
    free(chapterBuf);
  }
}



bool TxtReaderActivity::loadPageAtOffset(size_t offset,size_t endOffset, std::vector<std::string>& outLines, size_t& nextOffset,
                                         const uint8_t* preloadBuf, size_t preloadBufOffset, size_t preloadBufSize) {
  outLines.clear();
  currentPageJustify.clear();
  const size_t fileSize = txt->getFileSize();

  if (offset >= fileSize) {
    return false;
  }

  // 章节边界检查：如果已经到达或超过章节结束位置，不再读取
  if (endOffset > 0 && offset >= endOffset) {
    return false;
  }

  // 如果有预读 buffer，直接使用指针，避免 malloc
  uint8_t* buffer = nullptr;
  size_t chunkSize = 0;
  bool needFree = false;
  
  if (preloadBuf && offset >= preloadBufOffset && offset < preloadBufOffset + preloadBufSize) {
    // 直接指向预读 buffer 的切片，零拷贝
    size_t bufOff = offset - preloadBufOffset;
    chunkSize = std::min(CHUNK_SIZE, preloadBufSize - bufOff);
    chunkSize = std::min(chunkSize, fileSize - offset);
    // 限制在章节结束位置内
    if (endOffset > offset) {
      chunkSize = std::min(chunkSize, endOffset - offset);
    }
    buffer = const_cast<uint8_t*>(preloadBuf + bufOff);
    needFree = false; // 不需要释放，指向预读 buffer
  } else {
    // 正常从 SD 卡读取
    chunkSize = std::min(CHUNK_SIZE, fileSize - offset);
    // 限制在章节结束位置内
    if (endOffset > offset) {
      chunkSize = std::min(chunkSize, endOffset - offset);
    }
    buffer = static_cast<uint8_t*>(malloc(chunkSize + 1));
    if (!buffer) {
      Serial.printf("[%lu] [TRS] Failed to allocate %zu bytes\n", millis(), chunkSize);
      return false;
    }
    if (!txt->readContent(buffer, offset, chunkSize, false)) {
      free(buffer);
      return false;
    }
    buffer[chunkSize] = '\0';
    needFree = true;
  }
  
  // For GBK files, we need a helper to convert individual lines after extraction
  const bool isGbk = txt->isGbkEncoding();

  // Parse lines from buffer
  size_t pos = 0;

  // 首行缩进控制变量
  const std::string indentStr = "\xe3\x80\x80\xe3\x80\x80"; // 两个全角空格
  const int indentWidth = renderer.getTextWidth(cachedFontId, "中")*2; // 缩进宽度
  bool needIndent = false; // 只有空行后或有前导空格的行才缩进
  bool isOriginalLine = true; // 标记是否是原生行（未拆行）
  
  // 缓存字符宽度，避免循环内重复调用
  const int avgCharWidth = renderer.getTextWidth(cachedFontId, "中");
  const int asciiSpaceWidth = renderer.getTextWidth(cachedFontId, " ");
  // 标点宽度模式：标准模式下中文标点补偿到汉字宽度
  const bool punctStandard = (SETTINGS.chinesePunctWidth == CrossPointSettings::PUNCT_STANDARD);
  const int cjkCharWidth = avgCharWidth;  // 汉字参考宽度
  // 缓存 ASCII 可见字符宽度 (0x21-0x7E)
  int asciiWidthCache[128];
  memset(asciiWidthCache, 0, sizeof(asciiWidthCache));
  {
    char tmp[2] = {0, 0};
    for (int c = 0x20; c <= 0x7E; c++) {
      tmp[0] = (char)c;
      asciiWidthCache[c] = renderer.getTextWidth(cachedFontId, tmp);
    }
  }
  // 缓存 GBK 转换表指针
  const uint16_t* gbkTable = isGbk ? getGbkTable() : nullptr;

  while (pos < chunkSize && static_cast<int>(outLines.size()) < linesPerPage) {
    // Find end of line
    size_t lineEnd = pos;
    while (lineEnd < chunkSize && buffer[lineEnd] != '\n') {
      lineEnd++;
    }

    // Check if we have a complete line
    bool lineComplete = (lineEnd < chunkSize) || (offset + lineEnd >= fileSize);

    if (!lineComplete && static_cast<int>(outLines.size()) > 0) {
      // Incomplete line and we already have some lines, stop here
      break;
    }

    // Calculate the actual length of line content in the buffer (excluding newline)
    size_t lineContentLen = lineEnd - pos;

    // Check for carriage return
    bool hasCR = (lineContentLen > 0 && buffer[pos + lineContentLen - 1] == '\r');
    size_t displayLen = hasCR ? lineContentLen - 1 : lineContentLen;

    // 提取原始行内容（不含 CR/LF）
    std::string rawLine(reinterpret_cast<char*>(buffer + pos), displayLen);

    // GBK→UTF-8 转换（逐行转换，保持文件偏移正确）
    if (isGbk) {
      uint8_t carry = 0;
      bool hasCarry = false;
      rawLine = gbkChunkToUtf8(reinterpret_cast<const uint8_t*>(rawLine.c_str()), 
                                rawLine.size(), gbkTable, carry, hasCarry);
    }

    // 直接使用行内容，不做标点转换。
    std::string line = rawLine;

    // 段落分隔检测（参考正则 \s*\n\s*\n+）：
    // 空行或仅含空白的行视为段落分隔符，下一个非空行需要缩进。
    bool isBlankLine = true;
    const size_t lineCheckLen = rawLine.size(); // 用转换后的实际长度
    for (size_t k = 0; k < lineCheckLen; k++) {
      uint8_t ch = (uint8_t)rawLine[k];
      if (ch != ' ' && ch != '\t' && ch != '\r') {
        // 检测全角空格（UTF-8: E3 80 80）
        if (ch == 0xE3 && k + 2 < lineCheckLen &&
            (uint8_t)rawLine[k+1] == 0x80 && (uint8_t)rawLine[k+2] == 0x80) {
          k += 2; // 跳过全角空格的后续字节
          continue;
        }
        isBlankLine = false;
        break;
      }
    }

    if (displayLen == 0 || isBlankLine) {
      pos = lineEnd + 1;
      needIndent = true; // 空行/空白行后，下一段需要缩进
      isOriginalLine = true;
      continue;
    }

    // ========== 段落内行合并 ==========
    // 很多 TXT 文件中，一个段落被分成多个短行（每行以 \n 结尾）。
    // 如果逐行独立渲染，行末会有大量空白。
    // 参考 splitParagraphs 的做法：空行分隔段落，段落内的多行合并为连续文本，
    // 再由排版引擎（word-wrap）重新换行。
    //
    // 实现方式：提取当前非空行后，循环读取后续非空行并追加到 line 中，
    // 同时更新 lineEnd 和 displayLen。遇到空行或累积文本超过限制时停止。
    // 合并后的长文本交给现有的 word-wrap 逻辑处理。
    //
    // mergeSegments 记录每个合并段的信息，用于部分消费时正确计算缓冲区偏移。
    // 每个元素是 (段在缓冲区中的起始位置, 段的显示字节数, 段在缓冲区中的行尾位置)。
    struct MergeSeg { size_t bufStart; size_t dispLen; size_t bufLineEnd; };
    std::vector<MergeSeg> mergeSegments;
    mergeSegments.push_back({pos, displayLen, lineEnd}); // 第一段：当前行
    {
      // 合并长度上限：viewportWidth * 3 字节，约 3 行文本量，避免内存问题
      const size_t maxMergeLen = static_cast<size_t>(viewportWidth) * 3;

      while (lineEnd + 1 < chunkSize && line.length() < maxMergeLen) {
        size_t nextLineStart = lineEnd + 1; // 跳过当前行的 \n
        size_t nextLineEnd = nextLineStart;

        // 查找下一行的 \n 位置
        while (nextLineEnd < chunkSize && buffer[nextLineEnd] != '\n') {
          nextLineEnd++;
        }

        // 检查下一行是否完整（找到 \n 或已到文件末尾）
        bool nextComplete = (nextLineEnd < chunkSize) || (offset + nextLineEnd >= fileSize);
        if (!nextComplete) break; // 不完整的行不合并，留给下次读取

        // 计算下一行的显示长度（去除 \r）
        size_t nextContentLen = nextLineEnd - nextLineStart;
        bool nextHasCR = (nextContentLen > 0 &&
                          buffer[nextLineStart + nextContentLen - 1] == '\r');
        size_t nextDisplayLen = nextHasCR ? nextContentLen - 1 : nextContentLen;

        // 检查下一行是否为空行/空白行（段落分隔符）
        bool nextIsBlank = true;
        for (size_t k = 0; k < nextDisplayLen; k++) {
          uint8_t ch = buffer[nextLineStart + k];
          if (ch != ' ' && ch != '\t' && ch != '\r') {
            // 检测全角空格（UTF-8: E3 80 80）
            if (ch == 0xE3 && k + 2 < nextDisplayLen &&
                buffer[nextLineStart + k + 1] == 0x80 &&
                buffer[nextLineStart + k + 2] == 0x80) {
              k += 2; // 跳过全角空格的后续字节
              continue;
            }
            nextIsBlank = false;
            break;
          }
        }

        // 遇到空行/空白行，说明段落结束，停止合并
        if (nextDisplayLen == 0 || nextIsBlank) break;

        // 检测下一行是否有首行缩进（有缩进说明是新段落的开头，不应合并）
        bool nextHasIndent = false;
        if (nextDisplayLen >= 1) {
          uint8_t fb = buffer[nextLineStart];
          if (fb == 0x20 || fb == 0x09) {
            nextHasIndent = true;
          }
        }
        if (!nextHasIndent && nextDisplayLen >= 3) {
          if (buffer[nextLineStart] == 0xE3 &&
              buffer[nextLineStart + 1] == 0x80 &&
              buffer[nextLineStart + 2] == 0x80) {
            nextHasIndent = true;
          }
        }
        if (nextHasIndent) break; // 下一行有缩进，视为新段落，停止合并

        // 追加到当前行（中文不需要词间空格，直接拼接）
        std::string nextRaw(reinterpret_cast<char*>(buffer + nextLineStart), nextDisplayLen);
        if (isGbk) {
          uint8_t carry = 0;
          bool hasCarry = false;
          nextRaw = gbkChunkToUtf8(reinterpret_cast<const uint8_t*>(nextRaw.c_str()),
                                    nextRaw.size(), gbkTable, carry, hasCarry);
        }
        line += nextRaw;
        displayLen += nextDisplayLen; // 更新合并后的总显示字节数
        lineEnd = nextLineEnd;        // 更新 lineEnd 指向最后合并行的 \n 位置
        mergeSegments.push_back({nextLineStart, nextDisplayLen, nextLineEnd});
      }
    }
    // ========== 段落内行合并结束 ==========

    // 每个新段落开始时，isOriginalLine 设为 true
    isOriginalLine = true;

    // 检测行首是否已有缩进（支持多种格式，仅对原生行检测）
    bool hasLeadingIndent = false;
    if (isOriginalLine) {
      // 检测普通空格（0x20）或 Tab（0x09）开头
      if (line.length() >= 1) {
        uint8_t firstByte = (uint8_t)line[0];
        if (firstByte == 0x20 || firstByte == 0x09) {
          hasLeadingIndent = true;
          // 原文有前导空格 → 新段落，需要缩进（用标准缩进替代原有空格）
          if (SETTINGS.firstlineintented) {
            needIndent = true;
          }
        }
      }
      // 检测全角空格开头（UTF-8: \xe3\x80\x80，3字节）
      if (!hasLeadingIndent && line.length() >= 3) {
        if ((uint8_t)line[0] == 0xE3 && (uint8_t)line[1] == 0x80 && (uint8_t)line[2] == 0x80) {
          hasLeadingIndent = true;
          if (SETTINGS.firstlineintented) {
            needIndent = true;
          }
        }
      }
    }

    // Track position within this source line (in bytes from pos)
    size_t lineBytePos = 0;

    // 首行缩进模式下，如果原文有前导空格，先去掉再用标准缩进替代
    if (SETTINGS.firstlineintented && hasLeadingIndent) {
      // 去掉行首的空格/Tab/全角空格
      size_t trimPos = 0;
      while (trimPos < line.length()) {
        uint8_t c = (uint8_t)line[trimPos];
        if (c == 0x20 || c == 0x09) {
          trimPos++;
        } else if (c == 0xE3 && trimPos + 2 < line.length() &&
                   (uint8_t)line[trimPos+1] == 0x80 && (uint8_t)line[trimPos+2] == 0x80) {
          trimPos += 3;
        } else {
          break;
        }
      }
      if (trimPos > 0) {
        lineBytePos = trimPos; // 记录 trim 掉的字节数，部分消费时需要加回
        line = line.substr(trimPos);
        hasLeadingIndent = false;
      }
    }

    // 保存原始行标记，用于第一次迭代的缩进判断
    bool isFirstIterationOfLine = true;

    // Word wrap if needed
    while (!line.empty() && static_cast<int>(outLines.size()) < linesPerPage) {
      // 第一次迭代使用原始行标记，后续迭代标记为拆行
      bool currentIsOriginal = isFirstIterationOfLine && isOriginalLine;
      isFirstIterationOfLine = false;

      // 精确计算行宽
      int lineWidth = renderer.getTextWidth(cachedFontId, line.c_str());
      // 标准模式：加上标点宽度补偿
      if (punctStandard) {
        lineWidth += calculatePunctWidthAdjustment(renderer, cachedFontId, line);
      }
      // 缩进判断：原生行 + 需要缩进 + 无已有空格
      const bool doIndent = currentIsOriginal && needIndent && !hasLeadingIndent;
      
      if (doIndent) {
        lineWidth += indentWidth; // 仅原生行预留缩进宽度
      }

      // 字距处理：LEFT_ALIGN 和 JUSTIFIED（降级为左对齐）模式下应用 wordSpacing。
      // 仅正值会增加行宽，负值不允许超出 viewport。
      const bool isLeftAligned = cachedParagraphAlignment == CrossPointSettings::LEFT_ALIGN ||
                                 cachedParagraphAlignment == CrossPointSettings::JUSTIFIED ||
                                 cachedParagraphAlignment == CrossPointSettings::BOOK_STYLE;
      const int effectiveSpacing = isLeftAligned ? std::max(0, (int)wordSpacing) : 0;
      if (isLeftAligned) {
        lineWidth = lineWidth + effectiveSpacing;
      }

      if (lineWidth <= viewportWidth) {
        // 不满一行（段落末尾）：不需要两端对齐
        if (doIndent) {
          outLines.push_back(indentStr + line);
          currentPageJustify.push_back(false); // 段落末尾不对齐
          needIndent = false;
        } else {
          outLines.push_back(line);
          currentPageJustify.push_back(false); // 段落末尾不对齐
        }
        lineBytePos += line.length();
        line.clear();
        break;
      }

      // Find break point（拆行逻辑）——逐字符累加宽度，避免 substr 堆分配
      size_t breakPos = 0;
      // 拆行宽度：第一个子行需要考虑缩进
      int allowedWidth = viewportWidth - effectiveSpacing;
      if (doIndent) {
        allowedWidth -= indentWidth;
      }

      // 逐字符累加精确宽度，找到不超过 allowedWidth 的最大位置
      {
        int accWidth = 0;
        size_t charStart = 0;
        while (charStart < line.length()) {
          uint8_t c = (uint8_t)line[charStart];
          size_t charLen = 1;
          if (c >= 0xF0) charLen = 4;
          else if (c >= 0xE0) charLen = 3;
          else if (c >= 0xC0) charLen = 2;
          if (charStart + charLen > line.length()) break;
          
          char tmp[5] = {0};
          memcpy(tmp, line.c_str() + charStart, charLen);
          int charW = renderer.getTextWidth(cachedFontId, tmp);
          
          // 标准模式：中文标点补偿到汉字宽度
          if (punctStandard && charLen >= 3) {
            uint32_t cp = 0;
            if (charLen == 3) {
              cp = ((c & 0x0F) << 12) | (((uint8_t)tmp[1] & 0x3F) << 6) | ((uint8_t)tmp[2] & 0x3F);
            } else if (charLen == 4) {
              cp = ((c & 0x07) << 18) | (((uint8_t)tmp[1] & 0x3F) << 12) | (((uint8_t)tmp[2] & 0x3F) << 6) | ((uint8_t)tmp[3] & 0x3F);
            }
            if (isChinesePunctCodepoint(cp) && charW < cjkCharWidth) {
              charW = cjkCharWidth;
            }
          }
          
          if (accWidth + charW > allowedWidth) break;
          accWidth += charW;
          charStart += charLen;
        }
        breakPos = charStart;
      }

      // 尝试在空格处断行（英文单词不截断）
      if (breakPos < line.length() && breakPos > 0) {
        size_t spacePos = line.rfind(' ', breakPos - 1);
        if (spacePos != std::string::npos && spacePos > 0) {
          breakPos = spacePos;
        }
      }

      if (breakPos == 0) {
        breakPos = 1;
      }

      // 拆行后添加到输出（满行，需要两端对齐）
      if (doIndent) {
        outLines.push_back(indentStr + line.substr(0, breakPos));
        currentPageJustify.push_back(false); // 首行有缩进，不做两端对齐
        needIndent = false;
      } else {
        outLines.push_back(line.substr(0, breakPos));
        currentPageJustify.push_back(true); // 满行需要两端对齐
      }

      // Skip space at break point
      size_t skipChars = breakPos;
      if (breakPos < line.length() && line[breakPos] == ' ') {
        skipChars++;
      }
      lineBytePos += skipChars;
      line = line.substr(skipChars);
    }

    // Determine how much of the source buffer we consumed
    if (line.empty()) {
      // Fully consumed this source line, move past the newline
      pos = lineEnd + 1;
      // needIndent 不在这里设置，由下一行的前导空格检测或空行检测来决定
      isOriginalLine = true; // 重置原生行标记，下一行是新的原生行
    } else {
      // Partially consumed - page is full mid-line
      // 合并后的 line 由多个源文件行拼接而成（去除了 \n 和 \r），
      // lineBytePos 是在合并字符串中的字节偏移。
      // 需要通过 mergeSegments 映射回缓冲区中的实际位置。
      size_t bufferPos = pos;

      if (isGbk) {
        // GBK 文件：UTF-8 字节偏移和 GBK 字节偏移不对应，
        // 安全做法是回退到当前行起始位置，确保不在 GBK 双字节中间断开。
        // 但必须保证 pos 前进，否则死循环。
        // 策略：如果已经输出了至少一行，就回退到当前原生行起始位置。
        bufferPos = pos; // 保持在当前行起始
        // 确保至少前进到下一行，避免死循环
        if (bufferPos == pos && !outLines.empty()) {
          bufferPos = lineEnd + 1; // 跳过整行
        }
      } else {
        size_t remaining = lineBytePos;
        for (size_t si = 0; si < mergeSegments.size(); si++) {
          if (remaining < mergeSegments[si].dispLen) {
            bufferPos = mergeSegments[si].bufStart + remaining;
            break;
          }
          remaining -= mergeSegments[si].dispLen;
          if (remaining == 0) {
            bufferPos = mergeSegments[si].bufLineEnd + 1;
            break;
          }
        }
      }

      pos = bufferPos;
      isOriginalLine = true;
      break;
    }
  }

  // Ensure we make progress even if calculations go wrong
  if (pos == 0 && !outLines.empty()) {
    // Fallback: at minimum, consume something to avoid infinite loop
    pos = 1;
  }

  nextOffset = offset + pos;

  // Make sure we don't go past the file
  // 章节结束位置作为文件末尾，避免越界
  if (nextOffset > endOffset) {
    nextOffset = endOffset;
  }

  if (needFree) free(buffer);

  return !outLines.empty();
}


void TxtReaderActivity::renderPage(bool skipDisplay, int xOffset, bool skipInvert) {
  int orientedMarginTop, orientedMarginRight, orientedMarginBottom, orientedMarginLeft;
  renderer.getOrientedViewableTRBL(&orientedMarginTop, &orientedMarginRight, &orientedMarginBottom,
                                   &orientedMarginLeft);
  orientedMarginTop += SETTINGS.screenMargin_Top;
  orientedMarginLeft += SETTINGS.screenMargin_Left;
  orientedMarginRight += SETTINGS.screenMargin_Right;
  orientedMarginBottom += SETTINGS.screenMargin_Bottom; 

  float lineHeight = renderer.getLineHeight(cachedFontId)* SETTINGS.getReaderLineCompression();
  const int contentWidth = viewportWidth;
  // 标点宽度模式
  const bool punctStandard = (SETTINGS.chinesePunctWidth == CrossPointSettings::PUNCT_STANDARD);
  const int cjkCharWidth = renderer.getTextWidth(cachedFontId, "\xe6\x88\x91"); // "我"

  // Render text lines with alignment
  // Note on JUSTIFIED / BOOK_STYLE: True two-edge justification requires per-word
  // positioning with calculated inter-word gaps (as done in the Epub renderer's
  // ParsedText). The TXT reader works with pre-composed line strings, so JUSTIFIED
  // and BOOK_STYLE gracefully degrade to left-aligned rendering. The wordSpacing
  // setting is still honoured during the layout phase (loadPageAtOffset) which
  // affects line-break decisions for LEFT_ALIGN and JUSTIFIED modes.
  // 下划线绘制辅助函数（与 EPUB PageLine::drawDashedLine 一致）
  auto drawDashedLine = [&](int x1, int y, int x2, int dashLen, int gapLen) {
    int startX = std::min(x1, x2);
    int endX = std::max(x1, x2);
    int currentX = startX;
    while (currentX < endX) {
      int segEndX = std::min(currentX + dashLen, endX);
      renderer.drawLine(currentX, y, segEndX, y, true);
      currentX = segEndX + gapLen;
    }
  };

  auto renderLines = [&]() {
    // 下划线参数（与 EPUB 一致，从 SETTINGS 读取）
    const bool showExtraLine = SETTINGS.extraline != 0;
    const int underlineOffset = SETTINGS.underlineOffset;
    int dashLength = 10, gapLength = 10;
    if (showExtraLine) {
      switch (SETTINGS.underlineStyle) {
        case 0: dashLength = 9999; gapLength = 0; break;  // 实线
        case 1: dashLength = 5;    gapLength = 5; break;  // 短虚线
        case 2: dashLength = 10;   gapLength = 10; break; // 中虚线
        case 3: dashLength = 20;   gapLength = 10; break; // 长虚线
        case 4: dashLength = 2;    gapLength = 5; break;  // 点线
      }
    }
    const int effectiveLeft = orientedMarginLeft + xOffset;
    const int lineXStart = effectiveLeft;
    const int lineXEnd = effectiveLeft + viewportWidth;
    const int textHeight = renderer.getLineHeight(cachedFontId);

    int y = orientedMarginTop;
    for (size_t lineIdx = 0; lineIdx < currentPageLines.size(); lineIdx++) {
      const auto& line = currentPageLines[lineIdx];
      if (!line.empty()) {
        int x = effectiveLeft;

        // 判断是否需要两端对齐
        const bool shouldJustify = (cachedParagraphAlignment == CrossPointSettings::JUSTIFIED ||
                                    cachedParagraphAlignment == CrossPointSettings::BOOK_STYLE) &&
                                   lineIdx < currentPageJustify.size() && currentPageJustify[lineIdx];

        if (shouldJustify) {
          // 两端对齐：检测缩进，缩进部分固定宽度，正文部分均匀分配字间距
          
          // 检测行首缩进（全角空格 \xe3\x80\x80）
          int indentPixels = 0;
          size_t textStart = 0;
          while (textStart + 2 < line.size() &&
                 (uint8_t)line[textStart] == 0xE3 &&
                 (uint8_t)line[textStart+1] == 0x80 &&
                 (uint8_t)line[textStart+2] == 0x80) {
            indentPixels += renderer.getTextWidth(cachedFontId, "\xe3\x80\x80");
            textStart += 3;
          }
          
          // 绘制缩进部分（固定位置）
          if (indentPixels > 0) {
            std::string indentPart = line.substr(0, textStart);
            renderer.drawText(cachedFontId, effectiveLeft, y, indentPart.c_str());
          }
          
          // 正文部分拆分为字符列表
          std::string textPart = line.substr(textStart);
          int justifyWidth = contentWidth - indentPixels; // 正文可用宽度
          
          std::vector<std::string> chars;
          size_t i = 0;
          while (i < textPart.size()) {
            uint8_t c = (uint8_t)textPart[i];
            size_t charLen = 1;
            if (c >= 0xF0) charLen = 4;
            else if (c >= 0xE0) charLen = 3;
            else if (c >= 0xC0) charLen = 2;
            if (i + charLen > textPart.size()) break;
            chars.push_back(textPart.substr(i, charLen));
            i += charLen;
          }

          if (chars.size() <= 1) {
            renderer.drawText(cachedFontId, effectiveLeft + indentPixels, y, textPart.c_str());
          } else {
            // 计算总文字宽度（标准模式下标点补偿到汉字宽度）
            int totalTextWidth = 0;
            for (const auto& ch : chars) {
              int w = renderer.getTextWidth(cachedFontId, ch.c_str());
              if (punctStandard && ch.size() >= 3) {
                size_t pos = 0;
                uint32_t cp = 0;
                uint8_t fb = (uint8_t)ch[0];
                if (ch.size() == 3) {
                  cp = ((fb & 0x0F) << 12) | (((uint8_t)ch[1] & 0x3F) << 6) | ((uint8_t)ch[2] & 0x3F);
                }
                if (isChinesePunctCodepoint(cp) && w < cjkCharWidth) {
                  w = cjkCharWidth;
                }
              }
              totalTextWidth += w;
            }
            // 计算字间距（在正文可用宽度内均匀分配）
            int totalGap = justifyWidth - totalTextWidth;
            int gapCount = (int)chars.size() - 1;
            // 逐字绘制
            int drawX = effectiveLeft + indentPixels;
            for (size_t ci = 0; ci < chars.size(); ci++) {
              renderer.drawText(cachedFontId, drawX, y, chars[ci].c_str());
              int charW = renderer.getTextWidth(cachedFontId, chars[ci].c_str());
              // 标准模式：标点字符 advance 补偿到汉字宽度
              if (punctStandard && chars[ci].size() >= 3) {
                uint8_t fb = (uint8_t)chars[ci][0];
                uint32_t cp = 0;
                if (chars[ci].size() == 3) {
                  cp = ((fb & 0x0F) << 12) | (((uint8_t)chars[ci][1] & 0x3F) << 6) | ((uint8_t)chars[ci][2] & 0x3F);
                }
                if (isChinesePunctCodepoint(cp) && charW < cjkCharWidth) {
                  charW = cjkCharWidth;
                }
              }
              if (ci < chars.size() - 1 && gapCount > 0) {
                int gap = totalGap / gapCount;
                drawX += charW + gap;
                totalGap -= gap;
                gapCount--;
              } else {
                drawX += charW;
              }
            }
          }
        } else {
          // 非两端对齐：按原有逻辑
          // 检测缩进行是否超出屏幕，动态调整缩进宽度
          int textWidth = renderer.getTextWidth(cachedFontId, line.c_str());
          if (punctStandard) {
            textWidth += calculatePunctWidthAdjustment(renderer, cachedFontId, line);
          }
          
          if (textWidth > contentWidth && line.size() >= 6 &&
              (uint8_t)line[0] == 0xE3 && (uint8_t)line[1] == 0x80 && (uint8_t)line[2] == 0x80) {
            // 有缩进且超出屏幕：计算缩进部分和正文部分
            size_t indentEnd = 0;
            int indentW = 0;
            while (indentEnd + 2 < line.size() &&
                   (uint8_t)line[indentEnd] == 0xE3 &&
                   (uint8_t)line[indentEnd+1] == 0x80 &&
                   (uint8_t)line[indentEnd+2] == 0x80) {
              indentW += renderer.getTextWidth(cachedFontId, "\xe3\x80\x80");
              indentEnd += 3;
            }
            std::string textPart = line.substr(indentEnd);
            int textPartW = renderer.getTextWidth(cachedFontId, textPart.c_str());
            // 缩进宽度 = 屏幕宽度 - 正文宽度（至少为0）
            int adjustedIndent = contentWidth - textPartW;
            if (adjustedIndent < 0) adjustedIndent = 0;
            // 先绘制正文（缩进后的位置）
            renderer.drawText(cachedFontId, effectiveLeft + adjustedIndent, y, textPart.c_str());
          } else {
            switch (cachedParagraphAlignment) {
              case CrossPointSettings::CENTER_ALIGN:
                x = effectiveLeft + (contentWidth - textWidth) / 2;
                break;
              case CrossPointSettings::RIGHT_ALIGN:
                x = effectiveLeft + contentWidth - textWidth;
                break;
              default:
                break;
            }
            renderer.drawText(cachedFontId, x, y, line.c_str());
          }
        }

        // 绘制行下划线（与 EPUB PageLine::render 一致）
        if (showExtraLine) {
          int lineY = y + textHeight + underlineOffset;
          drawDashedLine(lineXStart, lineY, lineXEnd, dashLength, gapLength);
        }
      }
      y += lineHeight;
    }
  };

  // First pass: BW rendering
  renderLines();
  if (!skipDisplay) {
    renderStatusBar(orientedMarginRight, orientedMarginBottom, orientedMarginTop, orientedMarginLeft);
  }

  // Apply dark mode inversion (reading area only, before displaying)
  if (SETTINGS.epubDarkMode && !skipInvert) {
    renderer.invertScreen();
  }

  if (skipDisplay) {
    return; // 只渲染到 buffer，不显示
  }

  if (automaticPageTurnActive && rollingMode) {
    // 卷帘模式下始终用 FAST_REFRESH，避免全屏闪烁
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    if (pagesUntilFullRefresh > 0) pagesUntilFullRefresh--;
  } else if (pagesUntilFullRefresh <= 1) {
    // 抗锯齿开启时，BW 阶段用 FAST_REFRESH 避免双重闪烁（灰度阶段会单独刷新）
    if (SETTINGS.textAntiAliasing) {
      Serial.printf("[%lu] [TRS] BW display: FAST (AA on, counter reset)\n", millis());
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    } else {
      Serial.printf("[%lu] [TRS] BW display: HALF_REFRESH (counter=%d)\n", millis(), pagesUntilFullRefresh);
      renderer.displayBuffer(HalDisplay::HALF_REFRESH);
    }
    pagesUntilFullRefresh = SETTINGS.getRefreshFrequency();
  } else {
    Serial.printf("[%lu] [TRS] BW display: FAST (counter=%d)\n", millis(), pagesUntilFullRefresh);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    pagesUntilFullRefresh--;
  }

  // Save BW buffer to reset buffer state after grayscale data sync
  const bool bwBufferStored = renderer.storeBwBuffer();

  // Grayscale rendering pass (for anti-aliased fonts)
  // 仅当 BW 缓冲区保存成功时才执行灰度渲染，否则跳过以防止残影
  if (bwBufferStored && SETTINGS.textAntiAliasing) {
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
    renderLines();
    renderer.copyGrayscaleLsbBuffers();

    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
    renderLines();
    renderer.copyGrayscaleMsbBuffers();

    renderer.displayGrayBuffer();
    renderer.setRenderMode(GfxRenderer::BW);
  }

  // Restore the BW data
  renderer.restoreBwBuffer();
}



void TxtReaderActivity::renderDualPage() {
  int mt, mr, mb, ml;
  renderer.getOrientedViewableTRBL(&mt, &mr, &mb, &ml);
  ml += SETTINGS.screenMargin_Left;
  mr += SETTINGS.screenMargin_Right;
  mt += SETTINGS.screenMargin_Top;
  mb += SETTINGS.screenMargin_Bottom;

  // 状态栏空间（与 chapter_initializeReader 保持一致）
  if (SETTINGS.statusBar != CrossPointSettings::STATUS_BAR_MODE::NONE) {
    auto metrics = UITheme::getInstance().getMetrics();
    const bool showProgressBar = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::BOOK_PROGRESS_BAR ||
                                 SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::ONLY_BOOK_PROGRESS_BAR ||
                                 SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::CHAPTER_PROGRESS_BAR;
    mb += statusBarMargin + (showProgressBar ? (metrics.bookProgressBarHeight + progressBarMarginTop) : 0);
  }

  // 内侧间距 = 装订线间隙 + 左页右边距 + 右页左边距
  const int innerGutter = DUAL_PAGE_GUTTER + SETTINGS.screenMargin_Right + SETTINGS.screenMargin_Left;
  const int rightXOffset = viewportWidth + innerGutter;

  // 预加载右页内容
  std::vector<std::string> rightLines;
  std::vector<bool> rightJustify;
  std::vector<int> rightIndent;
  bool hasRightPage = (dualRightPage >= 0 && dualRightPage < totalPages && dualRightPage != currentPage);
  if (hasRightPage) {
    auto savedLines = currentPageLines;
    auto savedJustify = currentPageJustify;
    auto savedIndent = currentPageIndentOffsets;
    size_t endOff = txt->getChapterendOffsetByIndex(chapternum);
    if (endOff > 0) endOff -= 1;
    size_t dummy;
    loadPageAtOffset(pageOffsets[dualRightPage], endOff, currentPageLines, dummy);
    rightLines = currentPageLines;
    rightJustify = currentPageJustify;
    rightIndent = currentPageIndentOffsets;
    currentPageLines = savedLines;
    currentPageJustify = savedJustify;
    currentPageIndentOffsets = savedIndent;
  }

  // 渲染两页文字的辅助 lambda（BW / 灰度模式复用）
  auto renderBothTexts = [&]() {
    renderPage(true, 0, true);
    if (hasRightPage) {
      auto savedLines = currentPageLines;
      auto savedJustify = currentPageJustify;
      auto savedIndent = currentPageIndentOffsets;
      currentPageLines = rightLines;
      currentPageJustify = rightJustify;
      currentPageIndentOffsets = rightIndent;
      renderPage(true, rightXOffset, true);
      currentPageLines = savedLines;
      currentPageJustify = savedJustify;
      currentPageIndentOffsets = savedIndent;
    }
  };

  // BW pass
  renderer.clearScreen();
  renderBothTexts();

  // 竖向分隔线：居中于左页右边距结束后的 DUAL_PAGE_GUTTER 中心
  const int sepX = ml + viewportWidth + SETTINGS.screenMargin_Right + DUAL_PAGE_GUTTER / 2;
  const int lineY1 = mt;
  const int lineY2 = renderer.getScreenHeight() - mb;
  renderer.drawLine(sepX - 3, lineY1, sepX - 3, lineY2, 1, true);   // left black
  renderer.drawLine(sepX - 2, lineY1, sepX - 2, lineY2, 8, false);  // 8px white gap
  renderer.drawLine(sepX + 6, lineY1, sepX + 6, lineY2, 1, true);   // right black

  renderStatusBar(mr, mb, mt, ml);

  if (SETTINGS.epubDarkMode) {
    renderer.invertScreen();
  }

  // 显示 BW
  if (automaticPageTurnActive && rollingMode) {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    if (pagesUntilFullRefresh > 0) pagesUntilFullRefresh--;
  } else if (pagesUntilFullRefresh <= 1) {
    if (SETTINGS.textAntiAliasing) {
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    } else {
      renderer.displayBuffer(HalDisplay::HALF_REFRESH);
    }
    pagesUntilFullRefresh = SETTINGS.getRefreshFrequency();
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    pagesUntilFullRefresh--;
  }

  // AA 灰度渲染
  const bool bwBufferStored = renderer.storeBwBuffer();
  if (bwBufferStored && SETTINGS.textAntiAliasing) {
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
    renderBothTexts();
    renderer.copyGrayscaleLsbBuffers();

    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
    renderBothTexts();
    renderer.copyGrayscaleMsbBuffers();

    renderer.displayGrayBuffer();
    renderer.setRenderMode(GfxRenderer::BW);
  }

  renderer.restoreBwBuffer();
}




void TxtReaderActivity::renderScreen() {
  if (!txt) {
    return;
  }

  // Initialize reader if not done
  if (!chapter_initialized) {
    chapter_initializeReader(chapternum);
  }

  // 处理延迟的书签跳转
  if (m_pendingJumpPercent >= 0 && totalPages > 0) {
    goToPercent(m_pendingJumpPercent);
    m_pendingJumpPercent = -1;
  }

  if (pageOffsets.empty()) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, "Empty file", true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }


  if (currentPage < -1) currentPage = 0;
  // currentPage == -1 表示需要跳到最后一页（从下一章往前翻时）
  if (currentPage == -1) currentPage = totalPages > 0 ? totalPages - 1 : 0;
  // 仅当currentPage超过总页数时修正（避免无效页码）
  if (currentPage >= totalPages) currentPage = totalPages - 1;

  // 仅当页码变化时才重新从 SD 卡加载页面内容，避免重复 I/O 和文本解析
  if (currentPage != cachedPage) {
    size_t offset = pageOffsets[currentPage];
    size_t nextOffset;
    currentPageLines.clear();
    size_t endoffset = txt->getChapterendOffsetByIndex(chapternum);
    if (endoffset > 0) endoffset -= 1;  // 与 buildPageIndex 保持一致
    loadPageAtOffset(offset, endoffset, currentPageLines, nextOffset);
    cachedPage = currentPage;
  }

  // 卷帘半屏翻页：显示下一页上半部分 + 当前页下半部分
  if (automaticPageTurnActive && rollingMode && rollingHalfTurned) {
    if (currentPage + 1 < totalPages) {
      const std::string halfBufPath = txt->getCachePath() + "/halfbuf.bin";
      
      // 1. 加载下一页内容
      std::vector<std::string> nextPageLines;
      std::vector<bool> nextPageJustify;
      size_t nextOff = pageOffsets[currentPage + 1];
      size_t nextEnd = txt->getChapterendOffsetByIndex(chapternum);
      if (nextEnd > 0) nextEnd -= 1;  // 与 buildPageIndex 保持一致
      // 临时保存当前 justify 数据
      auto savedJustify = currentPageJustify;
      loadPageAtOffset(nextOff, nextEnd, nextPageLines, nextOff);
      auto nextJustify = currentPageJustify;
      currentPageJustify = savedJustify;
      
      // 2. 渲染下一页，保存上半部分到 SD
      auto savedLines = currentPageLines;
      currentPageLines = nextPageLines;
      currentPageJustify = nextJustify;
      renderer.clearScreen();
      renderPage(true); // 只渲染到 buffer，不显示
      renderer.saveTopHalfToSd(halfBufPath.c_str());
      
      // 3. 渲染当前页（含状态栏，状态栏在下半部分会保留）
      currentPageLines = savedLines;
      currentPageJustify = savedJustify;
      renderer.clearScreen();
      renderPage(true); // 只渲染文字到 buffer
      {
        // 渲染状态栏（在下半部分）
        int mt, mr, mb, ml;
        renderer.getOrientedViewableTRBL(&mt, &mr, &mb, &ml);
        mt += SETTINGS.screenMargin_Top;
        ml += SETTINGS.screenMargin_Left;
        mr += SETTINGS.screenMargin_Right;
        mb += SETTINGS.screenMargin_Bottom;
        renderStatusBar(mr, mb, mt, ml);
      }
      
      // 4. 粘贴下一页上半部分
      renderer.restoreTopHalfFromSd(halfBufPath.c_str());
      
      // 5. 画分隔线
      int orientedMarginLeft2, orientedMarginRight2, dummy;
      renderer.getOrientedViewableTRBL(&dummy, &orientedMarginRight2, &dummy, &orientedMarginLeft2);
      orientedMarginLeft2 += SETTINGS.screenMargin_Left;
      orientedMarginRight2 += SETTINGS.screenMargin_Right;
      const int midY = renderer.getScreenHeight() / 2;
      const int lineX1 = orientedMarginLeft2;
      const int lineX2 = renderer.getScreenWidth() - orientedMarginRight2;
      renderer.drawLine(lineX1, midY - 3, lineX2, midY - 3, 1, true);
      renderer.drawLine(lineX1, midY - 2, lineX2, midY - 2, 8, false);
      renderer.drawLine(lineX1, midY + 6, lineX2, midY + 6, 1, true);
      
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      if (pagesUntilFullRefresh > 0) pagesUntilFullRefresh--;
      saveProgress();
      return;
    }
  }

  if (isLandscapeDualPage()) {
    // 初始化双页状态（章节切换或首次进入时）
    if (dualRightPage < 0 || dualRightPage >= totalPages) {
      dualRightPage = (currentPage + 1 < totalPages) ? currentPage + 1 : currentPage;
      dualNextLeft = true;
    }
    renderDualPage();
  } else {
    renderer.clearScreen();
    renderPage();
  }

  // Save progress
  saveProgress();
}



void TxtReaderActivity::renderStatusBar(const int orientedMarginRight, const int orientedMarginBottom,
                                        const int orientedMarginTop, const int orientedMarginLeft) const {
  auto metrics = UITheme::getInstance().getMetrics();

  // determine visible status bar elements (same rules as Epub)
  const bool showProgressPercentage = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::FULL;
  const bool showProgressBar = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::BOOK_PROGRESS_BAR ||
                               SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::ONLY_BOOK_PROGRESS_BAR;
  const bool showChapterProgressBar = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::CHAPTER_PROGRESS_BAR;
  const bool showProgressText = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::FULL ||
                                SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::BOOK_PROGRESS_BAR;
  const bool showBookPercentage = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::CHAPTER_PROGRESS_BAR;
  const bool showBattery = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::NO_PROGRESS ||
                           SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::FULL ||
                           SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::BOOK_PROGRESS_BAR ||
                           SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::CHAPTER_PROGRESS_BAR;
  const bool showTitle = SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::NO_PROGRESS ||
                         SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::FULL ||
                         SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::BOOK_PROGRESS_BAR ||
                         SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::CHAPTER_PROGRESS_BAR;
  const bool showBatteryPercentage =
      SETTINGS.hideBatteryPercentage == CrossPointSettings::HIDE_BATTERY_PERCENTAGE::HIDE_NEVER;

  // 使用屏幕绝对坐标定位状态栏（与 EPUB 一致，不依赖 orientedMarginBottom）
  const auto screenHeight = renderer.getScreenHeight();
  const int textLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const bool hasProgressBar = showProgressBar || showChapterProgressBar;
  // 进度条顶部Y坐标：屏幕底部向上 progressBarBottomGap
  const int progressBarTopY = screenHeight - progressBarBottomGap - metrics.bookProgressBarHeight;
  // 文字顶部Y坐标：
  //   - 有进度条：进度条上方 progressBarTextGap 再向上一个行高
  //   - 无进度条：屏幕底部上方 progressBarBottomGap 再向上一个行高
  const int textY = hasProgressBar
      ? (progressBarTopY - progressBarTextGap - textLineHeight)
      : (screenHeight - progressBarBottomGap - textLineHeight);
  int progressTextWidth = 0;

  // 全书进度：当前页字节偏移 / 文件总大小
  float progress = 0;
  const size_t fileSize = txt->getFileSize();
  if (fileSize > 0 && currentPage >= 0 && currentPage < (int)pageOffsets.size()) {
    progress = static_cast<float>(pageOffsets[currentPage]) * 100.0f / static_cast<float>(fileSize);
    if (progress > 100.0f) progress = 100.0f;
  }

  if (showProgressText || showProgressPercentage || showBookPercentage) {
    char progressStr[32];
    if (showProgressPercentage) {
      snprintf(progressStr, sizeof(progressStr), "%d/%d  %.0f%%", currentPage + 1, totalPages, progress);
    } else if (showBookPercentage) {
      snprintf(progressStr, sizeof(progressStr), "%.0f%%", progress);
    } else {
      snprintf(progressStr, sizeof(progressStr), "%d/%d", currentPage + 1, totalPages);
    }

    progressTextWidth = renderer.getTextWidth(SMALL_FONT_ID, progressStr);
    renderer.drawText(SMALL_FONT_ID, renderer.getScreenWidth() - orientedMarginRight - progressTextWidth, textY,
                      progressStr);
  }

  if (showProgressBar) {
    if (SETTINGS.statusBar == CrossPointSettings::STATUS_BAR_MODE::ONLY_BOOK_PROGRESS_BAR) {
      // "仅进度条" mode: keep bar at hardware bottom (current style)
      GUI.drawReadingProgressBar(renderer, static_cast<size_t>(progress));
    } else {
      // "完整+进度条" mode：进度条紧贴屏幕底部（与 EPUB 一致）
      const int barMaxWidth = renderer.getScreenWidth() - orientedMarginLeft - orientedMarginRight;
      const int barWidth = barMaxWidth * static_cast<int>(progress) / 100;
      renderer.fillRect(orientedMarginLeft, progressBarTopY, barWidth, metrics.bookProgressBarHeight, true);
    }
  }

  if (showChapterProgressBar) {
    // "完整+章节条" mode：进度条紧贴屏幕底部（与 EPUB 一致）
    const int barMaxWidth = renderer.getScreenWidth() - orientedMarginLeft - orientedMarginRight;
    const int barWidth = barMaxWidth * static_cast<int>(progress) / 100;
    renderer.fillRect(orientedMarginLeft, progressBarTopY, barWidth, metrics.bookProgressBarHeight, true);
  }

  if (showBattery) {
    GUI.drawBattery(renderer, Rect{orientedMarginLeft + 1, textY, metrics.batteryWidth, metrics.batteryHeight},
                    showBatteryPercentage);
  }

  // ── Clock display (after battery, before title) ──
  int clockTotalWidth = 0;
  if (showBattery) {
    const std::string timeStr = getClockTimeString();
    const int timeTextWidth = renderer.getTextWidth(SMALL_FONT_ID, timeStr.c_str());

    int batteryRightX = orientedMarginLeft + 1 + metrics.batteryWidth;
    if (showBatteryPercentage) {
      batteryRightX += 4 + renderer.getTextWidth(SMALL_FONT_ID, "100%");
    }

    const int fontHeight = renderer.getLineHeight(SMALL_FONT_ID);
    const int clockCX = batteryRightX + clockBatterySpacing + clockIconRadius;
    const int clockCY = textY + fontHeight / 2;
    drawClockIcon(renderer, clockCX, clockCY, clockIconRadius);

    const int timeTextX = clockCX + clockIconRadius + clockIconTextSpacing;
    renderer.drawText(SMALL_FONT_ID, timeTextX, textY, timeStr.c_str());

    clockTotalWidth = clockBatterySpacing + clockIconSize + clockIconTextSpacing + timeTextWidth;
  }

  if (showTitle) {
    const int rendererableScreenWidth = renderer.getScreenWidth() - orientedMarginLeft - orientedMarginRight;
    const int batterySize = showBattery ? (showBatteryPercentage ? 50 : 20) : 0;
    const int titleMarginLeft = batterySize + clockTotalWidth + 30;
    const int titleMarginRight = progressTextWidth + 30;

    int titleMarginLeftAdjusted = std::max(titleMarginLeft, titleMarginRight);
    int availableTitleSpace = rendererableScreenWidth - 2 * titleMarginLeftAdjusted;

    std::string title;
    int titleWidth;
    if (automaticPageTurnActive) {
      // 自动翻页模式激活时，显示指示
      if (rollingMode) {
        title = L(Str::kHalfScreenPaging);
      } else {
        title = L(Str::kAutoPaging);
      }
      titleWidth = renderer.getTextWidth(SMALL_FONT_ID, title.c_str());
      if (titleWidth > availableTitleSpace) {
        title = renderer.truncatedText(SMALL_FONT_ID, title.c_str(), availableTitleSpace);
        titleWidth = renderer.getTextWidth(SMALL_FONT_ID, title.c_str());
      }
    } else {
      title = txt->getChapterTitleByIndex(chapternum);
      titleWidth = renderer.getTextWidth(SMALL_FONT_ID, title.c_str());
      if (titleWidth > availableTitleSpace) {
        availableTitleSpace = rendererableScreenWidth - titleMarginLeft - titleMarginRight;
        titleMarginLeftAdjusted = titleMarginLeft;
      }
      if (titleWidth > availableTitleSpace) {
        title = renderer.truncatedText(SMALL_FONT_ID, title.c_str(), availableTitleSpace);
        titleWidth = renderer.getTextWidth(SMALL_FONT_ID, title.c_str());
      }
    }

    renderer.drawText(SMALL_FONT_ID,
                      titleMarginLeftAdjusted + orientedMarginLeft + (availableTitleSpace - titleWidth) / 2, textY,
                      title.c_str());
  }
}

void TxtReaderActivity::saveProgress() const {
  // Ensure cache directory exists before writing (may have been cleared)
  txt->setupCacheDir();

  FsFile f;
  if (SdMan.openFileForWrite("TRS", txt->getCachePath() + "/progress.bin", f)) {
    uint8_t data[8];
    data[0] = currentPage & 0xFF;
    data[1] = (currentPage >> 8) & 0xFF;
    data[2] = 0;
    data[3] = 0;

    data[4] = chapternum & 0xFF;
    data[5] = (chapternum >> 8) & 0xFF;
    data[6] = 0;
    data[7] = 0;
    f.write(data, 8);
    f.close();
    Serial.printf("[%lu] [TRS] saveed progress: page %d/%d, chapter %d\n", millis(), currentPage, totalPages, chapternum);
  }
}

void TxtReaderActivity::loadProgress() {
  chapter_initialized = false;  // 重置初始化标记

  FsFile f;
  if (SdMan.openFileForRead("TRS", txt->getCachePath() + "/progress.bin", f)) {
    uint8_t data[8];
    if (f.read(data, 8) == 8) {
      currentPage = data[0] + (data[1] << 8);
      chapternum = data[4] + (data[5] << 8);
      Serial.printf("[%lu] [TRS] Loaded progress: page %d/%d, chapter %d\n", millis(), currentPage, totalPages, chapternum);
    }
    f.close();
  }
}




bool TxtReaderActivity::chapter_loadPageIndexCache(int chapternum) {
  // Cache file format (using serialization module):
  // - uint32_t: magic "TXTI"
  // - uint8_t: cache version
  // - uint32_t: file size (to validate cache)
  // - int32_t: viewport width
  // - int32_t: lines per page
  // - int32_t: font ID (to invalidate cache on font change)
  // - int32_t: screen margin (to invalidate cache on margin change)
  // - uint8_t: paragraph alignment (to invalidate cache on alignment change)
  // - uint32_t: total pages count
  // - N * uint32_t: page offsets

  std::string cachePath = txt->getCachePath() +"/chapter"+ std::to_string(chapternum) + ".bin";
  FsFile f;
  if (!SdMan.openFileForRead("TRS", cachePath, f)) {
    Serial.printf("[%lu] [TRS] No page index cache found\n", millis());
    return false;
  }

  // Read and validate header using serialization module
  uint32_t magic;
  serialization::readPod(f, magic);
  if (magic != CACHE_MAGIC) {
    Serial.printf("[%lu] [TRS] Cache magic mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  uint8_t version;
  serialization::readPod(f, version);
  if (version != CACHE_VERSION) {
    Serial.printf("[%lu] [TRS] Cache version mismatch (%d != %d), rebuilding\n", millis(), version, CACHE_VERSION);
    f.close();
    return false;
  }

  uint32_t fileSize;
  serialization::readPod(f, fileSize);
  if (fileSize != txt->getFileSize()) {
    Serial.printf("[%lu] [TRS] Cache file size mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  int32_t cachedWidth;
  serialization::readPod(f, cachedWidth);
  if (cachedWidth != viewportWidth) {
    Serial.printf("[%lu] [TRS] Cache viewport width mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  int32_t cachedLines;
  serialization::readPod(f, cachedLines);
  if (cachedLines != linesPerPage) {
    Serial.printf("[%lu] [TRS] Cache lines per page mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  int32_t fontId;
  serialization::readPod(f, fontId);
  if (fontId != cachedFontId) {
    Serial.printf("[%lu] [TRS] Cache font ID mismatch (%d != %d), rebuilding\n", millis(), fontId, cachedFontId);
    f.close();
    return false;
  }
  //把字距行间距首行缩进记录进去
  int8_t wordSpacing;
  serialization::readPod(f, wordSpacing);
  if (wordSpacing != this->wordSpacing) {
    Serial.printf("[%lu] [TRS] Cache word spacing mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  uint8_t lineSpacing;
  serialization::readPod(f, lineSpacing);
  if (lineSpacing != SETTINGS.customLineSpacing) {
    Serial.printf("[%lu] [TRS] Cache line spacing mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  bool needIndent;
  Serial.printf("[%lu] [TRS] first line indent: %d\n", millis(), needIndent);
  serialization::readPod(f, needIndent);
  if (needIndent != SETTINGS.firstlineintented) {
    Serial.printf("[%lu] [TRS] Cache first line indent mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }
//结束
  int32_t margin;
  serialization::readPod(f, margin);
  if (margin != cachedScreenMargin) {
    Serial.printf("[%lu] [TRS] Cache screen margin mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  uint8_t alignment;
  serialization::readPod(f, alignment);
  if (alignment != cachedParagraphAlignment) {
    Serial.printf("[%lu] [TRS] Cache paragraph alignment mismatch, rebuilding\n", millis());
    f.close();
    return false;
  }

  // 标点宽度模式校验（紧凑/标准），设置变更时缓存失效
  uint8_t punctWidth;
  serialization::readPod(f, punctWidth);
  if (punctWidth != SETTINGS.chinesePunctWidth) {
    Serial.printf("[%lu] [TRS] Cache punct width mismatch (%d != %d), rebuilding\n",
                  millis(), punctWidth, SETTINGS.chinesePunctWidth);
    f.close();
    return false;
  }

  uint32_t numPages;
  serialization::readPod(f, numPages);

  // Read page offsets
  pageOffsets.clear();
  pageOffsets.reserve(numPages);

  for (uint32_t i = 0; i < numPages; i++) {
    uint32_t offset;
    serialization::readPod(f, offset);
    pageOffsets.push_back(offset);
  }

  f.close();
  totalPages = pageOffsets.size();
  Serial.printf("[%lu] [TRS] Loaded page index cache: %d pages\n", millis(), totalPages);
  return true;
}

void TxtReaderActivity::chapter_savePageIndexCache(int chapternum) const {
  std::string cachePath = txt->getCachePath() +"/chapter"+ std::to_string(chapternum) + ".bin";
  FsFile f;
  if (!SdMan.openFileForWrite("TRS", cachePath, f)) {
    Serial.printf("[%lu] [TRS] Failed to save page index cache\n", millis());
    return;
  }

  // Write header using serialization module
  serialization::writePod(f, CACHE_MAGIC);
  serialization::writePod(f, CACHE_VERSION);
  serialization::writePod(f, static_cast<uint32_t>(txt->getFileSize()));
  serialization::writePod(f, static_cast<int32_t>(viewportWidth));
  serialization::writePod(f, static_cast<int32_t>(linesPerPage));
  serialization::writePod(f, static_cast<int32_t>(cachedFontId));
  //把字距行间距首行缩进记录进去
  serialization::writePod(f, wordSpacing);
  serialization::writePod(f, SETTINGS.customLineSpacing);
  serialization::writePod(f, SETTINGS.firstlineintented);
  //结束
  serialization::writePod(f, static_cast<int32_t>(cachedScreenMargin));
  serialization::writePod(f, cachedParagraphAlignment);
  // 标点宽度模式（紧凑/标准），设置变更时缓存失效
  serialization::writePod(f, SETTINGS.chinesePunctWidth);
  serialization::writePod(f, static_cast<uint32_t>(pageOffsets.size()));

  // Write page offsets
  for (size_t offset : pageOffsets) {
    serialization::writePod(f, static_cast<uint32_t>(offset));
  }

  f.close();
  Serial.printf("[%lu] [TRS] Saved page index cache: %d pages\n", millis(), totalPages);
}