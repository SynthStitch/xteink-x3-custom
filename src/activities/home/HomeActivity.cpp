#include "HomeActivity.h"

#include <ArduinoJson.h>
#include <ctime>
#include <Bitmap.h>
#include <Epub.h>
#include <GfxRenderer.h>
#include <SDCardManager.h>
#include <Utf8.h>
#include <Xtc.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <HalPowerManager.h>
#include "CrossPointSettings.h"
#include "I18n.h"
#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "ReadingStatsStore.h"
#include "BookmarkStore.h"
#include "components/UITheme.h"
#include "components/themes/BaseTheme.h"
#include "fontIds.h"
#include "util/StringUtils.h"
//清理字体内存
#include "CustomEpdFont.h"

namespace {
// 标记是否需要重新加载名言（自定义状态栏文字后设为true）
bool needReloadQuotes = false;

const char* getDefaultQuote(int index) {
  // 格言文本统一维护在 I18n.h 的 kQuote1..kQuote15（枚举连续）
  constexpr int QUOTES_COUNT = 15;
  static_assert(static_cast<int>(Str::kQuote15) - static_cast<int>(Str::kQuote1) + 1 == QUOTES_COUNT);
  if (index < 0 || index >= QUOTES_COUNT) index = 0;
  return L(static_cast<Str>(static_cast<int>(Str::kQuote1) + index));
}

constexpr int DEFAULT_QUOTES_COUNT = 15;

// 从SD卡读取自定义名言
std::vector<std::string> loadCustomQuotes() {
  std::vector<std::string> quotes;
  FsFile file = SdMan.open("/top.txt");
  if (file) {
    size_t size = file.size();
    if (size > 0 && size < 32768) {
      std::string content;
      content.resize(size);
      file.read(reinterpret_cast<uint8_t*>(&content[0]), size);
      file.close();
      
      size_t start = 0;
      size_t end = content.find('\n');
      while (end != std::string::npos) {
        std::string line = content.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') {
          line.pop_back();
        }
        if (!line.empty()) {
          quotes.push_back(line);
        }
        start = end + 1;
        end = content.find('\n', start);
      }
      if (start < content.size()) {
        std::string line = content.substr(start);
        if (!line.empty() && line.back() == '\r') {
          line.pop_back();
        }
        if (!line.empty()) {
          quotes.push_back(line);
        }
      }
    }
  }
  return quotes;
}

// 获取随机名言
std::string getRandomQuote(bool forceReload = false) {
  static std::vector<std::string> cachedQuotes;
  static bool loaded = false;
  
  // 只有首次加载或强制重新加载时才读取文件
  if (!loaded || forceReload) {
    cachedQuotes = loadCustomQuotes();
    loaded = true;
  }
  
  if (!cachedQuotes.empty()) {
    int index = random(cachedQuotes.size());
    return cachedQuotes[index];
  } else {
    int index = random(DEFAULT_QUOTES_COUNT);
    return getDefaultQuote(index);
  }
}
}  // namespace

// 设置需要重新加载名言的标志
// 注意：此函数定义在匿名命名空间外，以便其他文件可以链接
void setNeedReloadQuotes() {
  needReloadQuotes = true;
}

void HomeActivity::taskTrampoline(void* param) {
  auto* self = static_cast<HomeActivity*>(param);
  self->displayTaskLoop();
}

int HomeActivity::getMenuItemCount() const {
  int count = 4;  // My Library, Recents, File transfer, Settings
  if (!recentBooks.empty()) {
    count += recentBooks.size();
  }
  if (hasOpdsUrl) {
    count++;
  }
  if (hasjianguoUrl) count++;
  if (hasDataCapsuleUrl) count++;  // 数据胶囊
  if (hasBookmarkNotes) count++;   // 书签笔记
  return count;

}


void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(std::min(static_cast<int>(books.size()), maxBooks));

  for (RecentBook book : books) {
    // Limit to maximum number of recent books
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    // Skip if file no longer exists
    if (!SdMan.exists(book.path.c_str())) {
      continue;
    }

    // 读取书籍进度
    book.progress = loadBookProgress(book.path);

    if (book.title.empty()) book.title = book.path.substr(book.path.find_last_of('/') + 1);
    recentBooks.push_back(book);
  }
}

int HomeActivity::loadBookProgress(const std::string& path) {
  // 根据文件扩展名确定缓存路径和进度文件格式
  std::string cachePath;
  
  if (StringUtils::checkFileExtension(path, ".epub")) {
    // EPUB: 缓存路径在 /.crosspoint/epub_cache/{hash}/
    // 进度文件格式: spineIndex(2字节) + currentPage(2字节) + pageCount(2字节)
    Epub epub(path, "/.crosspoint");
    cachePath = epub.getCachePath();
    if (cachePath.empty()) return 0;
    
    std::string progressPath = cachePath + "/progress.bin";
    FsFile f;
    if (SdMan.openFileForRead("HAP", progressPath, f)) {
      uint8_t data[6];
      if (f.read(data, 6) == 6) {
        int spineIndex = data[0] | (data[1] << 8);
        int currentPage = data[2] | (data[3] << 8);
        int pageCount = data[4] | (data[5] << 8);
        f.close();
        
        // 计算总进度百分比
        if (epub.load(false, true)) {
          float chapterProgress = (pageCount > 0) ? (float)currentPage / pageCount : 0;
          float bookProgress = epub.calculateProgress(spineIndex, chapterProgress) * 100;
          return std::min(100, std::max(0, (int)(bookProgress + 0.5f)));
        }
      }
      f.close();
    }
  } else if (StringUtils::checkFileExtension(path, ".xtc") ||
             StringUtils::checkFileExtension(path, ".xtch")) {
    // XTC: 进度文件格式: currentPage(4字节) + m_loadedMax(4字节)
    Xtc xtc(path, "/.crosspoint");
    cachePath = xtc.getCachePath();
    if (cachePath.empty()) return 0;
    
    std::string progressPath = cachePath + "/progress.bin";
    FsFile f;
    if (SdMan.openFileForRead("HAP", progressPath, f)) {
      uint8_t data[8];
      if (f.read(data, 8) >= 4) {
        const uint32_t currentPage = data[0] | (data[1] << 8) | (data[2] << 16) | (uint32_t(data[3]) << 24);
        f.close();
        
        // XTC 总页数需要从文件读取
        const uint32_t totalPages = xtc.load() ? xtc.getPageCount() : 0;
        if (totalPages > 0) {
          return std::min<uint64_t>(100, (uint64_t(currentPage) * 100) / totalPages);
        }
      }
      f.close();
    }
  }
  // A raw TXT position has no total page count. Hide unavailable percentages on the dashboard.
  return UITheme::getInstance().crossLink() ? -1 : 0;
}

void HomeActivity::loadRecentCovers(int coverWidth, int coverHeight) {
  recentsLoading = true;
  bool showingLoading = false;
  Rect popupRect;

  int progress = 0;
  for (RecentBook& book : recentBooks) {
    if (!book.coverBmpPath.empty()) {
      std::string coverPath = UITheme::getCoverThumbPath(book.coverBmpPath, coverWidth, coverHeight);
      if (!SdMan.exists(coverPath.c_str())) {
        // If epub, try to load the metadata for title/author and cover
        if (StringUtils::checkFileExtension(book.path, ".epub")) {
          {
            Epub epub(book.path, "/.crosspoint");
            // Skip loading css since we only need metadata here
            epub.load(false, true);

            // Try to generate thumbnail image for Continue Reading card
            if (!showingLoading) {
              showingLoading = true;
              popupRect = GUI.drawPopup(renderer, L3("生成封面中...", "生成封面中...", "Creating covers..."));
            }
            GUI.fillPopupProgress(renderer, popupRect, 10 + progress * (90 / recentBooks.size()));
            bool success = epub.generateThumbBmp(coverWidth, coverHeight);
            if (!success) {
              RECENT_BOOKS.updateBook(book.path, book.title, book.author, "");
              book.coverBmpPath = "";
            }
          }  // Epub 对象在此析构，释放内存
        } else if (StringUtils::checkFileExtension(book.path, ".xtch") ||
                   StringUtils::checkFileExtension(book.path, ".xtc")) {
          // XTC files use default cover, no generation needed
          RECENT_BOOKS.updateBook(book.path, book.title, book.author, "");
          book.coverBmpPath = "";
        }
      }
    }
    progress++;
  }

  if (showingLoading) renderer.clearScreen();
  recentsLoaded = true;
  recentsLoading = false;
}

static void loadDashboard(CrossLink::Dashboard& data) {
  FsFile f = SdMan.open("/dashboard.json");
  if (!f || f.size() > 4096) return;
  std::string json(f.size(), '\0');
  if (f.read(&json[0], json.size()) != json.size()) return;
  JsonDocument doc;
  if (deserializeJson(doc, json)) return;
  const int goal = doc["minutes"] | 30;
  if (goal >= 1 && goal <= 1440) data.goal = goal;
  for (int i = 0; i < 5; ++i) data.tasks[i] = doc["tasks"][i] | "";
  if (doc["temp"].is<int>() && doc["high"].is<int>() && doc["low"].is<int>()) {
    data.date = doc["date"] | 0;
    data.temperature = doc["temp"];
    data.high = doc["high"];
    data.low = doc["low"];
  }
}

void HomeActivity::onEnter() {
  Activity::onEnter();

  // 强制竖屏（防止阅读器横屏后未正常退出导致首页横屏）
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  showMemWarning = false;
  memWarningSelected = false;

  // Check min free heap and warn user if memory is critically low
  const uint32_t minFreeHeap = ESP.getMinFreeHeap();
  Serial.printf("[%lu] [Home] Min free heap: %lu bytes\n", millis(), minFreeHeap);
  if (minFreeHeap < 10 * 1024) {
    showMemWarning = true;
    Serial.printf("[%lu] [Home] Low memory warning triggered (min free: %lu bytes)\n", millis(), minFreeHeap);
  }

  renderingMutex = xSemaphoreCreateMutex();

  // 随机选取一条名言显示在状态栏
  // 如果 needReloadQuotes 为 true，则强制重新加载
  currentQuote = getRandomQuote(needReloadQuotes);
  // 重新加载后重置标志
  needReloadQuotes = false;

  // Check if OPDS browser URL is configured
  hasOpdsUrl = strlen(SETTINGS.opdsServerUrl) > 0;
  hasjianguoUrl = strlen(SETTINGS.jgUsername) > 0;
  hasDataCapsuleUrl = strlen(SETTINGS.dcUsername) > 0;  // 数据胶囊配置检查
  hasBookmarkNotes = BookmarkStore::hasAnyBookmarks();  // 书签笔记检查

  selectorIndex = 0;

  auto metrics = UITheme::getInstance().getMetrics();
  loadRecentBooks(metrics.homeRecentBooksCount);
  if (UITheme::getInstance().crossLink()) {
    loadDashboard(dashboard);
    const int row = menu.selected;
    menu.open(menu.tab, recentBooks, hasBookmarkNotes, hasOpdsUrl);
    if (menu.tab == CrossLink::Tab::Books && SETTINGS.uiTheme != CrossPointSettings::CROSSLINK_PIXEL) menu.home();
    if (row >= 0 && row < menu.count) menu.selected = row;
  }

  // Trigger first update
  updateRequired = true;

  xTaskCreate(&HomeActivity::taskTrampoline, "HomeActivityTask",
              8192,               // Stack size
              this,               // Parameters
              1,                  // Priority
              &displayTaskHandle  // Task handle
  );
}

void HomeActivity::onExit() {
  Activity::onExit();

  // Wait until not rendering to delete task to avoid killing mid-instruction to EPD
  xSemaphoreTake(renderingMutex, portMAX_DELAY);
  if (displayTaskHandle) {
    vTaskDelete(displayTaskHandle);
    displayTaskHandle = nullptr;
  }
  vSemaphoreDelete(renderingMutex);
  renderingMutex = nullptr;

  // Free the stored cover buffer if any
  freeCoverBuffer();
}

bool HomeActivity::storeCoverBuffer() {
  size_t xByteOffset = 0;
  size_t yStart = 0;
  size_t rowBytes = 0;
  size_t rows = 0;
  if (!computeCoverBufferLayout(xByteOffset, yStart, rowBytes, rows)) {
    return false;
  }

  const size_t bufferSize = rowBytes * rows;
  uint8_t* frameBuffer = renderer.getFrameBuffer();
  if (!frameBuffer) {
    return false;
  }

  // Free any existing buffer first
  freeCoverBuffer();

  coverBuffer = static_cast<uint8_t*>(malloc(bufferSize));
  if (!coverBuffer) {
    return false;
  }

  for (size_t row = 0; row < rows; ++row) {
    const size_t sourceOffset = (yStart + row) * HalDisplay::DISPLAY_WIDTH_BYTES + xByteOffset;
    memcpy(coverBuffer + row * rowBytes, frameBuffer + sourceOffset, rowBytes);
  }
  coverBufferXByteOffset = xByteOffset;
  coverBufferYStart = yStart;
  coverBufferRowBytes = rowBytes;
  coverBufferRows = rows;
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (!coverBuffer) {
    return false;
  }

  uint8_t* frameBuffer = renderer.getFrameBuffer();
  if (!frameBuffer) {
    return false;
  }

  if (coverBufferRowBytes == 0 || coverBufferRows == 0 ||
      coverBufferXByteOffset + coverBufferRowBytes > HalDisplay::DISPLAY_WIDTH_BYTES ||
      coverBufferYStart + coverBufferRows > HalDisplay::DISPLAY_HEIGHT) {
    return false;
  }

  for (size_t row = 0; row < coverBufferRows; ++row) {
    const size_t destOffset = (coverBufferYStart + row) * HalDisplay::DISPLAY_WIDTH_BYTES + coverBufferXByteOffset;
    memcpy(frameBuffer + destOffset, coverBuffer + row * coverBufferRowBytes, coverBufferRowBytes);
  }
  return true;
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    free(coverBuffer);
    coverBuffer = nullptr;
  }
  coverBufferRowBytes = 0;
  coverBufferRows = 0;
  coverBufferXByteOffset = 0;
  coverBufferYStart = 0;
  coverBufferStored = false;
}

bool HomeActivity::computeCoverBufferLayout(size_t& xByteOffset, size_t& yStart, size_t& rowBytes, size_t& rows) const {
  const auto metrics = UITheme::getInstance().getMetrics();
  const int logicalStripY = metrics.homeTopPadding;
  const int logicalStripHeight = metrics.homeCoverTileHeight;
  if (logicalStripY < 0 || logicalStripHeight <= 0) {
    return false;
  }

  switch (renderer.getOrientation()) {
    case GfxRenderer::Portrait: {
      const int physicalX = logicalStripY;
      const int physicalWidth = logicalStripHeight;
      xByteOffset = physicalX / 8;
      yStart = 0;
      rowBytes = (physicalWidth + 7) / 8;
      rows = HalDisplay::DISPLAY_HEIGHT;
      break;
    }
    case GfxRenderer::PortraitInverted: {
      const int physicalX = HalDisplay::DISPLAY_WIDTH - logicalStripY - logicalStripHeight;
      const int physicalWidth = logicalStripHeight;
      xByteOffset = physicalX / 8;
      yStart = 0;
      rowBytes = (physicalWidth + 7) / 8;
      rows = HalDisplay::DISPLAY_HEIGHT;
      break;
    }
    case GfxRenderer::LandscapeCounterClockwise: {
      xByteOffset = 0;
      yStart = logicalStripY;
      rowBytes = HalDisplay::DISPLAY_WIDTH_BYTES;
      rows = logicalStripHeight;
      break;
    }
    case GfxRenderer::LandscapeClockwise: {
      xByteOffset = 0;
      yStart = HalDisplay::DISPLAY_HEIGHT - logicalStripY - logicalStripHeight;
      rowBytes = HalDisplay::DISPLAY_WIDTH_BYTES;
      rows = logicalStripHeight;
      break;
    }
  }

  if (xByteOffset >= HalDisplay::DISPLAY_WIDTH_BYTES || yStart >= HalDisplay::DISPLAY_HEIGHT || rowBytes == 0 ||
      rows == 0 || xByteOffset + rowBytes > HalDisplay::DISPLAY_WIDTH_BYTES || yStart + rows > HalDisplay::DISPLAY_HEIGHT) {
    return false;
  }

  return true;
}

void HomeActivity::loop() {
  // Handle low memory warning dialog first
  if (showMemWarning) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Left) ||
        mappedInput.wasPressed(MappedInputManager::Button::Up)) {
      memWarningSelected = false;
      updateRequired = true;
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Right) ||
               mappedInput.wasPressed(MappedInputManager::Button::Down)) {
      memWarningSelected = true;
      updateRequired = true;
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      if (memWarningSelected) {
        Serial.printf("[%lu] [Home] User confirmed restart due to low memory\n", millis());
        ESP.restart();
      } else {
        showMemWarning = false;
        updateRequired = true;
      }
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      showMemWarning = false;
      updateRequired = true;
    }
    return;
  }
  if (UITheme::getInstance().crossLink()) {
    const long minute = time(nullptr) / 60;
    if (clockMinute != minute) {
      clockMinute = minute;
      if (menu.tab == CrossLink::Tab::Books) updateRequired = true;
    }
    handleTabs();
    return;
  }

  const bool prevPressed = mappedInput.wasPressed(MappedInputManager::Button::Up) ||
                           mappedInput.wasPressed(MappedInputManager::Button::Left);
  const bool nextPressed = mappedInput.wasPressed(MappedInputManager::Button::Down) ||
                           mappedInput.wasPressed(MappedInputManager::Button::Right);

  const int menuCount = getMenuItemCount();

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    // Calculate dynamic indices based on which options are available
    int idx = 0;
    int menuSelectedIndex = selectorIndex - static_cast<int>(recentBooks.size());
    const int myLibraryIdx = idx++;
    const int recentsIdx = idx++;
    const int opdsLibraryIdx = hasOpdsUrl ? idx++ : -1;
    const int jgLibraryIdx = hasjianguoUrl ? idx++ : -1;
    const int dcLibraryIdx = hasDataCapsuleUrl ? idx++ : -1;  // 数据胶囊
    const int bookmarkNotesIdx = hasBookmarkNotes ? idx++ : -1;  // 书签笔记
    const int fileTransferIdx = idx++;
    const int settingsIdx = idx;

    if (selectorIndex < recentBooks.size()) {
      // 传递原始源文件路径（如果是从 TXT 转换的 EPUB）
      onSelectBook(recentBooks[selectorIndex].path, recentBooks[selectorIndex].originalSourcePath);
    } else if (menuSelectedIndex == myLibraryIdx) {
      onMyLibraryOpen();
    } else if (menuSelectedIndex == recentsIdx) {
      onRecentsOpen();
    } else if (menuSelectedIndex == opdsLibraryIdx) {
      onOpdsBrowserOpen();
    } else if (menuSelectedIndex == jgLibraryIdx) {
      onJianGuoYunOpen();
    } else if (menuSelectedIndex == dcLibraryIdx) {
      onDataCapsuleOpen();  // 数据胶囊点击
    } else if (menuSelectedIndex == bookmarkNotesIdx) {
      onBookmarkNotesOpen();  // 书签笔记点击
    } else if (menuSelectedIndex == fileTransferIdx) {
      onFileTransferOpen();
    } else if (menuSelectedIndex == settingsIdx) {
      onSettingsOpen();
    }
  } else if (prevPressed) {
    selectorIndex = (selectorIndex + menuCount - 1) % menuCount;
    updateRequired = true;
  } else if (nextPressed) {
    selectorIndex = (selectorIndex + 1) % menuCount;
    updateRequired = true;
  }
}

void HomeActivity::handleTabs() {
  using Button = MappedInputManager::Button;
  using namespace CrossLink;
  const bool back = mappedInput.wasPressed(Button::Back);
  const bool ok = mappedInput.wasReleased(Button::Confirm);
  const bool prev = mappedInput.wasPressed(Button::Left) || mappedInput.wasPressed(Button::Up);
  const bool next = mappedInput.wasPressed(Button::Right) || mappedInput.wasPressed(Button::Down);
  if (!(back || ok || prev || next)) return;

  xSemaphoreTake(renderingMutex, portMAX_DELAY);
  const bool pixel = SETTINGS.uiTheme == CrossPointSettings::CROSSLINK_PIXEL;
  if (showingStats) {
    showingStats = false;
  } else if (back) {
    if (pixel && (menu.selected < 0 || menu.dashboard)) menu.open(Tab::Books, recentBooks, hasBookmarkNotes, hasOpdsUrl);
    else if (!pixel && (menu.selected < 0 || (menu.tab == Tab::Books && !menu.dashboard))) menu.home();
    else menu.selected = -1;
  } else if (ok && menu.selected < 0) {
    menu.selected = 0;
  } else if (ok) {
    const int row = menu.selected;
    const Action action = menu.actions[row];
    if (action == Action::Views) {
      menu.home();
    } else if (action == Action::Stats) {
      showingStats = true;
    } else if (action == Action::Reading) {
      menu.open(Tab::Books, recentBooks, hasBookmarkNotes, hasOpdsUrl);
    } else if (action == Action::Clouds) {
      menu.open(Tab::Transfer, recentBooks, hasBookmarkNotes, hasOpdsUrl);
      menu.selected = hasDataCapsuleUrl && !hasjianguoUrl ? 5 : 4;
    } else if (action == Action::ShowTransfer || action == Action::ShowSettings) {
      menu.open(action == Action::ShowTransfer ? Tab::Transfer : Tab::Settings, recentBooks, hasBookmarkNotes, hasOpdsUrl);
    } else {
      // A callback may tear down this activity and wait for its render task.
      xSemaphoreGive(renderingMutex);
      switch (action) {
        case Action::Resume: onSelectBook(recentBooks[row].path, recentBooks[row].originalSourcePath); break;
        case Action::Library: onMyLibraryOpen(); break;
        case Action::History: onRecentsOpen(); break;
        case Action::Notes: onBookmarkNotesOpen(); break;
        case Action::Opds: onOpdsBrowserOpen(); break;
        case Action::Nutstore: onJianGuoYunOpen(); break;
        case Action::Capsule: onDataCapsuleOpen(); break;
        default: openSection(action, row); break;
      }
      return;
    }
  } else {
    menu.move(prev ? -1 : 1, recentBooks, hasBookmarkNotes, hasOpdsUrl);
  }
  updateRequired = true;
  xSemaphoreGive(renderingMutex);
}

void HomeActivity::drawDashboard(const CrossLinkTheme& theme) {
  const bool shelf = SETTINGS.uiTheme == CrossPointSettings::CROSSLINK_PIXEL &&
                     menu.tab == CrossLink::Tab::Books && !menu.dashboard && menu.selected >= 0;
  if (!shelf) theme.drawTabs(renderer, menu.tab, menu.selected < 0, menu.title);
  if (menu.dashboard) {
    theme.drawHome(renderer, dashboard, READING_STATS.getTodaySeconds(), menu.selected);
  } else if (menu.tab == CrossLink::Tab::Books) {
    const auto last = ReadingStatsStore::formatReadingTime(READING_STATS.getSessionReadingTime());
    const auto total = ReadingStatsStore::formatReadingTime(READING_STATS.getTotalReadingTime());
    if (shelf) {
      theme.drawShelf(renderer, recentBooks, menu.selected, showingStats, last.c_str(), total.c_str());
    } else {
      theme.drawBooks(renderer, recentBooks, menu.selected, currentQuote.c_str(), last.c_str(), total.c_str());
    }
  } else {
    theme.drawRows(renderer, menu.rows.data(), menu.count, menu.selected);
  }
  auto hints = mappedInput.mapLabels(L(Str::kBack), L(Str::kConfirm), L(Str::kUp), L(Str::kDown));
  theme.drawButtonHints(renderer, hints.btn1, hints.btn2, hints.btn3, hints.btn4);
  renderer.displayBuffer();
}

void HomeActivity::displayTaskLoop() {
  while (true) {
    if (updateRequired) {
      updateRequired = false;
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      render();
      xSemaphoreGive(renderingMutex);
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void HomeActivity::renderMemWarning() {
  renderer.clearScreen();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);

  const char* line1 = L(Str::kMemLowWarning);
  const char* line2 = L(Str::kMemLowReboot);
  const char* cancelText = L(Str::kCancel);
  const char* restartText = L(Str::kRebootNow);

  const int line1Width = renderer.getTextWidth(UI_12_FONT_ID, line1);
  const int line2Width = renderer.getTextWidth(UI_12_FONT_ID, line2);
  const int cancelWidth = renderer.getTextWidth(UI_12_FONT_ID, cancelText);
  const int restartWidth = renderer.getTextWidth(UI_12_FONT_ID, restartText);

  constexpr int padding = 20;
  constexpr int btnSpacing = 30;
  const int btnRowWidth = cancelWidth + btnSpacing + restartWidth;
  int contentWidth = line1Width;
  if (line2Width > contentWidth) contentWidth = line2Width;
  if (btnRowWidth > contentWidth) contentWidth = btnRowWidth;

  const int boxW = contentWidth + padding * 2;
  const int boxH = lineHeight + 8 + lineHeight + 8 + lineHeight + padding * 3;
  const int boxX = (pageWidth - boxW) / 2;
  const int boxY = (pageHeight - boxH) / 2;

  // Background and border
  renderer.fillRect(boxX - 3, boxY - 3, boxW + 6, boxH + 6, false);
  renderer.drawRect(boxX, boxY, boxW, boxH, true);

  // Message lines
  renderer.drawCenteredText(UI_12_FONT_ID, boxY + padding, line1);
  renderer.drawCenteredText(UI_12_FONT_ID, boxY + padding + lineHeight + 8, line2);

  // Buttons
  const int btnY = boxY + boxH - padding - lineHeight;
  const int cancelX = (pageWidth - btnRowWidth) / 2;
  const int restartX = cancelX + cancelWidth + btnSpacing;

  if (!memWarningSelected) {
    // "取消" selected
    renderer.fillRect(cancelX - 4, btnY - 2, cancelWidth + 8, lineHeight + 4, true);
    renderer.drawText(UI_12_FONT_ID, cancelX, btnY, cancelText, false);
    renderer.drawText(UI_12_FONT_ID, restartX, btnY, restartText, true);
  } else {
    // "立即重启" selected
    renderer.drawText(UI_12_FONT_ID, cancelX, btnY, cancelText, true);
    renderer.fillRect(restartX - 4, btnY - 2, restartWidth + 8, lineHeight + 4, true);
    renderer.drawText(UI_12_FONT_ID, restartX, btnY, restartText, false);
  }

  renderer.displayBuffer();
}

void HomeActivity::render() {
  // Show memory warning dialog if triggered
  if (showMemWarning) {
    renderMemWarning();
    return;
  }

  auto metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  if (const auto* theme = UITheme::getInstance().crossLink()) {
    if (menu.tab == CrossLink::Tab::Books && !menu.dashboard && !recentsLoaded) {
      loadRecentCovers(metrics.homeCoverWidth, metrics.homeCoverThumbHeight);
    }
    drawDashboard(*theme);
    return;
  }
  // Only restore the saved cover buffer when covers don't need re-rendering.
  // If coverRendered=false the saved buffer is stale (e.g. contains the "no cover" black block
  // from a previous render before the thumbnail was generated). Restoring it would pollute the
  // cleared white background, and since drawBitmap1Bit only draws black pixels (white pixels are
  // transparent), the old black fill would bleed through the light areas of the new thumbnail.
  const bool shouldRestoreBuffer = coverRendered && coverBufferStored;
  bool bufferRestored = shouldRestoreBuffer && restoreCoverBuffer();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, currentQuote.c_str());

  GUI.drawRecentBookCover(renderer, Rect{0, metrics.homeTopPadding, pageWidth, metrics.homeCoverTileHeight},
                          recentBooks, selectorIndex, coverRendered, coverBufferStored, bufferRestored,
                          std::bind(&HomeActivity::storeCoverBuffer, this));

  // 菜单项：一行两个的网格布局
  std::vector<const char*> menuItems = {L(Str::kFileManager), L(Str::kReadingHistory)};
  
  // 检测当前主题类型，Fengyan主题使用32x32图标
  bool isFengyanTheme = (UITheme::getInstance().getThemeType() == ThemeType::Fengyan);
  
  std::vector<UIIcon> menuIcons;
  if (isFengyanTheme) {
    menuIcons = {UIIcon::Folder32, UIIcon::History32};
  } else {
    menuIcons = {UIIcon::Library, UIIcon::Recent};
  }

  if (hasOpdsUrl) {
      menuItems.push_back(L(Str::kOPDSBrowser));
      menuIcons.push_back(isFengyanTheme ? UIIcon::Netdisk32 : UIIcon::Hotspot);
  }
  if (hasjianguoUrl) {
      menuItems.push_back(L(Str::kJianGuoDisk));
      menuIcons.push_back(isFengyanTheme ? UIIcon::Netdisk32 : UIIcon::Transfer);
  }
  if (hasDataCapsuleUrl) {
      menuItems.push_back(L(Str::kDataCapsule));
      menuIcons.push_back(isFengyanTheme ? UIIcon::Netdisk32 : UIIcon::Cog);
  }
  if (hasBookmarkNotes) {
      menuItems.push_back(L(Str::kBookmarkNotes));
      menuIcons.push_back(isFengyanTheme ? UIIcon::Shuqian32 : UIIcon::Book);
  }
  menuItems.push_back(L(Str::kNetworkManage));
  menuIcons.push_back(isFengyanTheme ? UIIcon::Wifi32 : UIIcon::Wifi);
  menuItems.push_back(L(Str::kSystemSettings));
  menuIcons.push_back(isFengyanTheme ? UIIcon::Setting32 : UIIcon::Settings);

  // 计算菜单区域
  Rect menuRect = Rect{0,
                       metrics.homeTopPadding + metrics.homeCoverTileHeight + metrics.verticalSpacing,
                       pageWidth,
                       pageHeight - (metrics.headerHeight + metrics.homeTopPadding + metrics.verticalSpacing * 2 +
                                     metrics.buttonHintsHeight)};

  // 使用网格布局绘制菜单（一行两个）
  GUI.drawButtonMenu(
      renderer,
      menuRect,
      static_cast<int>(menuItems.size()),
      selectorIndex - recentBooks.size(),
      [&menuItems](int index) { return std::string(menuItems[index]); },
      [&menuIcons](int index) -> UIIcon { return menuIcons[index]; });

  const auto labels = mappedInput.mapLabels("", L(Str::kSelect), L(Str::kMoveUp), L(Str::kMoveDown));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();

  if (!firstRenderDone) {
    firstRenderDone = true;
    updateRequired = true;
  } else if (!recentsLoaded && !recentsLoading) {
    recentsLoading = true;
    loadRecentCovers(metrics.homeCoverWidth, metrics.homeCoverThumbHeight);
    // 封面生成完成，重置渲染状态使下次渲染重新从 SD 卡读取新生成的缩略图
    coverRendered = false;
    coverBufferStored = false;
    freeCoverBuffer();
    updateRequired = true;
  }
}
