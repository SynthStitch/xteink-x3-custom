#include "RecentBooksActivity.h"
#include "I18n.h"

#include <GfxRenderer.h>
#include <SDCardManager.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/themes/crosslink/CrossLinkTheme.h"
#include "fontIds.h"
#include "util/StringUtils.h"

namespace {
constexpr int SKIP_PAGE_MS = 700;
constexpr unsigned long GO_HOME_MS = 1000;
}  // namespace

void RecentBooksActivity::taskTrampoline(void* param) {
  auto* self = static_cast<RecentBooksActivity*>(param);
  self->displayTaskLoop();
}

void RecentBooksActivity::loadRecentBooks() {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(books.size());

  for (const auto& book : books) {
    // Skip if file no longer exists
    if (!SdMan.exists(book.path.c_str())) {
      continue;
    }
    recentBooks.push_back(book);
  }
}

void RecentBooksActivity::onEnter() {
  Activity::onEnter();

  renderingMutex = xSemaphoreCreateMutex();

  // Load data
  loadRecentBooks();

  selectorIndex = 0;
  updateRequired = true;

  xTaskCreate(&RecentBooksActivity::taskTrampoline, "RecentBooksActivityTask",
              4096,               // Stack size
              this,               // Parameters
              1,                  // Priority
              &displayTaskHandle  // Task handle
  );
}

void RecentBooksActivity::onExit() {
  Activity::onExit();

  // Wait until not rendering to delete task to avoid killing mid-instruction to EPD
  xSemaphoreTake(renderingMutex, portMAX_DELAY);
  if (displayTaskHandle) {
    vTaskDelete(displayTaskHandle);
    displayTaskHandle = nullptr;
  }
  vSemaphoreDelete(renderingMutex);
  renderingMutex = nullptr;

  recentBooks.clear();
}

void RecentBooksActivity::loop() {
  const bool upReleased = mappedInput.wasReleased(MappedInputManager::Button::Left) ||
                          mappedInput.wasReleased(MappedInputManager::Button::Up);
  ;
  const bool downReleased = mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                            mappedInput.wasReleased(MappedInputManager::Button::Down);

  const bool skipPage = mappedInput.getHeldTime() > SKIP_PAGE_MS;
  auto& ui = UITheme::getInstance();
  const int available = ui.listBounds(renderer).height;
  const int pageItems = available / ui.getMetrics().listRowHeight;

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!recentBooks.empty() && selectorIndex < static_cast<int>(recentBooks.size())) {
      Serial.printf("Selected recent book: %s\n", recentBooks[selectorIndex].path.c_str());
      // 传递原始源文件路径（如果是从 TXT 转换的 EPUB）
      onSelectBook(recentBooks[selectorIndex].path, recentBooks[selectorIndex].originalSourcePath);
      return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
    return;
  }
  if (recentBooks.empty()) return;

  int listSize = static_cast<int>(recentBooks.size());
  if (upReleased) {
    if (skipPage) {
      selectorIndex = std::max(static_cast<int>((selectorIndex / pageItems - 1) * pageItems), 0);
    } else {
      selectorIndex = (selectorIndex + listSize - 1) % listSize;
    }
    updateRequired = true;
  } else if (downReleased) {
    if (skipPage) {
      selectorIndex = std::min(static_cast<int>((selectorIndex / pageItems + 1) * pageItems), listSize - 1);
    } else {
      selectorIndex = (selectorIndex + 1) % listSize;
    }
    updateRequired = true;
  }
}

void RecentBooksActivity::displayTaskLoop() {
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

void RecentBooksActivity::render() const {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto bounds = UITheme::getInstance().listBounds(renderer);
  if (const auto* theme = UITheme::getInstance().crossLink()) {
    theme->drawTabs(renderer, CrossLink::Tab::History, false, L(Str::kReadingHistory));
  } else {
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, L(Str::kReadingHistory));
  }

  // Recent tab
  if (recentBooks.empty()) {
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, bounds.y + 20, L(Str::kNoReadingHistory));
  } else {
    GUI.drawList(
        renderer, bounds, recentBooks.size(), selectorIndex,
        [this](int index) { return recentBooks[index].title; },
        nullptr,
        [](int index) -> UIIcon { return UIIcon::Book; },  // All items are books
        nullptr);
  }

  // Help text
  const auto labels = mappedInput.mapLabels(L3("« 主页", "« 主頁", "« Home"), L(Str::kOpen), L(Str::kMoveUp), L(Str::kMoveDown));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
