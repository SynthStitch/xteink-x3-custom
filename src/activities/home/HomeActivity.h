#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <functional>
#include <string>
#include <vector>

#include "../Activity.h"
#include "./MyLibraryActivity.h"
#include "HomeMenu.h"
#include "../../RecentBooksStore.h"

struct Rect;

class HomeActivity final : public Activity {
  TaskHandle_t displayTaskHandle = nullptr;
  SemaphoreHandle_t renderingMutex = nullptr;
  int selectorIndex = 0;
  CrossLink::HomeMenu menu;
  CrossLink::Dashboard dashboard;
  bool showingStats = false;
  long clockMinute = -1;
  const std::function<void(CrossLink::Action, int)> openSection;
  void handleTabs();
  void drawDashboard(const CrossLinkTheme& theme);
  bool updateRequired = false;
  bool recentsLoading = false;
  bool recentsLoaded = false;
  bool firstRenderDone = false;
  bool hasOpdsUrl = false;
  bool hasjianguoUrl = false;
  bool hasDataCapsuleUrl = false;  // 数据胶囊配置标志
  bool hasBookmarkNotes = false;   // 书签笔记标志
  bool coverRendered = false;      // Track if cover has been rendered once
  bool coverBufferStored = false;  // Track if cover buffer is stored
  bool showMemWarning = false;     // Show low memory warning dialog
  bool memWarningSelected = false; // false=取消, true=立即重启
  uint8_t* coverBuffer = nullptr;  // HomeActivity's own buffer for cover image
  size_t coverBufferRowBytes = 0;
  size_t coverBufferRows = 0;
  size_t coverBufferXByteOffset = 0;
  size_t coverBufferYStart = 0;
  std::string currentQuote;        // 当前显示的名言
  std::vector<RecentBook> recentBooks;
  const std::function<void(const std::string& path, const std::string& originalSourcePath)> onSelectBook;
  const std::function<void()> onMyLibraryOpen;
  const std::function<void()> onRecentsOpen;
  const std::function<void()> onSettingsOpen;
  const std::function<void()> onFileTransferOpen;
  const std::function<void()> onOpdsBrowserOpen;
  const std::function<void()> onJianGuoYunOpen;
  const std::function<void()> onDataCapsuleOpen;  // 数据胶囊回调
  const std::function<void()> onBookmarkNotesOpen;  // 书签笔记回调


  static void taskTrampoline(void* param);
  [[noreturn]] void displayTaskLoop();
  void render();
  int getMenuItemCount() const;
  bool storeCoverBuffer();    // Store frame buffer for cover image
  bool restoreCoverBuffer();  // Restore frame buffer from stored cover
  void freeCoverBuffer();     // Free the stored cover buffer
  bool computeCoverBufferLayout(size_t& xByteOffset, size_t& yStart, size_t& rowBytes, size_t& rows) const;
  void loadRecentBooks(int maxBooks);
  void loadRecentCovers(int coverWidth, int coverHeight);
  void renderMemWarning();
  static int loadBookProgress(const std::string& path);  // 读取书籍进度

 public:
  explicit HomeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                        const std::function<void(const std::string& path, const std::string& originalSourcePath)>& onSelectBook,
                        const std::function<void()>& onMyLibraryOpen, const std::function<void()>& onRecentsOpen,
                        const std::function<void()>& onSettingsOpen, const std::function<void()>& onFileTransferOpen,
                        const std::function<void()>& onOpdsBrowserOpen, const std::function<void()>& onJianGuoYunOpen,
                        const std::function<void()>& onDataCapsuleOpen,
                        const std::function<void()>& onBookmarkNotesOpen,
                        const std::function<void(CrossLink::Action, int)>& openSection,
                        CrossLink::Tab tab, int row)
      : Activity("Home", renderer, mappedInput),
        openSection(openSection),
        onSelectBook(onSelectBook),
        onMyLibraryOpen(onMyLibraryOpen),
        onRecentsOpen(onRecentsOpen),
        onSettingsOpen(onSettingsOpen),
        onFileTransferOpen(onFileTransferOpen),
        onOpdsBrowserOpen(onOpdsBrowserOpen),
        onJianGuoYunOpen(onJianGuoYunOpen),
        onDataCapsuleOpen(onDataCapsuleOpen),
        onBookmarkNotesOpen(onBookmarkNotesOpen) {
    menu.tab = tab;
    menu.selected = row;
  }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool isHomeActivity() const override { return true; }
};

// 设置需要重新加载名言的标志（自定义状态栏文字后调用）
// 定义在 HomeActivity.cpp 中
void setNeedReloadQuotes();
