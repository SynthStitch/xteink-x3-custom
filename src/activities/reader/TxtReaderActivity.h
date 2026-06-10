#pragma once

#include <Txt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <vector>

#include "CrossPointSettings.h"
#include "EpubReaderMenuActivity.h"
#include "activities/ActivityWithSubactivity.h"

class TxtReaderActivity final : public ActivityWithSubactivity {
  std::shared_ptr<Txt> txt;
  TaskHandle_t displayTaskHandle = nullptr;
  SemaphoreHandle_t renderingMutex = nullptr;
  int currentPage = 0;
  int totalPages = 1;
  int pagesUntilFullRefresh = 0;
  bool updateRequired = false;
  bool pendingGoBack = false;           // Defer go back to avoid use-after-free
  bool pendingGoHome = false;           // Defer go home to avoid use-after-free
  const std::function<void()> onGoBack;
  const std::function<void()> onGoHome;

  // Streaming text reader - stores file offsets for each page
  std::vector<size_t> pageOffsets;  // File offset for start of each page
  std::vector<std::string> currentPageLines;
  std::vector<int> currentPageIndentOffsets;//首行缩进需要
  std::vector<bool> currentPageJustify; // 标记每行是否需要两端对齐（满行=true）
  int linesPerPage = 0;
  int viewportWidth = 0;
  bool initialized = false;

  // Cached settings for cache validation (different fonts/margins require re-indexing)
  int cachedFontId = 0;
  int cachedScreenMargin = 0;
  uint8_t cachedParagraphAlignment = CrossPointSettings::LEFT_ALIGN;

  static constexpr int DUAL_PAGE_GUTTER = 8;
  bool isLandscapeDualPage() const;
  // 横屏双页状态
  int dualRightPage = -1;   // 右侧当前显示的页码（与左侧 currentPage 独立）
  bool dualNextLeft = true; // 自动翻页下次更新左侧（true）还是右侧（false）

  static void taskTrampoline(void* param);
  [[noreturn]] void displayTaskLoop();
  void renderScreen();
  void renderDualPage();
  void renderPage(bool skipDisplay = false, int xOffset = 0, bool skipInvert = false);
  void renderStatusBar(int orientedMarginRight, int orientedMarginBottom, int orientedMarginTop, int orientedMarginLeft) const;

  bool loadPageAtOffset(size_t offset,size_t endoffset, std::vector<std::string>& outLines, size_t& nextOffset,
                        const uint8_t* preloadBuf = nullptr, size_t preloadBufOffset = 0, size_t preloadBufSize = 0);
  void buildPageIndex(size_t beginByte, size_t endByte);
 
  void saveProgress() const;
  void loadProgress();
  //加章节必需
  int chapternum=0;
  bool chapter_loadPageIndexCache(int chapternum);
  void chapter_savePageIndexCache(int chapternum) const;
  void chapter_initializeReader(int chapternum);
  bool chapter_initialized = false;
  //排版
  bool needIndent = SETTINGS.firstlineintented;
  int8_t wordSpacing=SETTINGS.wordSpacing;

  // 菜单集成
  void openMenu();
  void handleMenuAction(EpubReaderMenuActivity::MenuAction action);
  void onSettingsChanged();

  // 进度跳转
  void goToPercent(int percent);

  // 自动翻页
  unsigned long lastAutoPageTurnTime = 0;
  bool automaticPageTurnActive = false;
  unsigned long pageTurnDuration = 0;
  bool rollingMode = false;
  bool rollingHalfTurned = false;
  void applyAutoPageTurnSettings();

  // 蓝牙设置延迟处理
  bool pendingBluetoothSettings = false;

  // 长按确认键支持
  bool globalNextPageMode = false;
  bool globalNextPageModeToggled = false;
  bool skipNextButtonCheck = false;

  // 页面缓存标记：避免同一页重复从 SD 卡读取和解析文本
  int cachedPage = -1;
  
  // 书签跳转：延迟到 chapter 初始化后执行
  int m_pendingJumpPercent = -1;




 public:
  explicit TxtReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Txt> txt,
                             const std::function<void()>& onGoBack, const std::function<void()>& onGoHome)
      : ActivityWithSubactivity("TxtReader", renderer, mappedInput),
        txt(std::move(txt)),
        onGoBack(onGoBack),
        onGoHome(onGoHome) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool preventAutoSleep() override { return automaticPageTurnActive; }
};
