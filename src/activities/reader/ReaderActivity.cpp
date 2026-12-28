#include "ReaderActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>

#include "CrossPointSettings.h"
#include "I18n.h"
#include "Epub.h"
#include "EpubReaderActivity.h"
#include "GbkToUtf8.h"
#include "Txt.h"
#include "TxtReaderActivity.h"
#include "TxtToEpubConverter.h"
#include "Xtc.h"
#include "XtcReaderActivity.h"
#include "activities/util/FullScreenMessageActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/StringUtils.h"

std::string ReaderActivity::extractFolderPath(const std::string& filePath) {
  const auto lastSlash = filePath.find_last_of('/');
  if (lastSlash == std::string::npos || lastSlash == 0) {
    return "/";
  }
  return filePath.substr(0, lastSlash);
}

bool ReaderActivity::isXtcFile(const std::string& path) {
  return StringUtils::checkFileExtension(path, ".xtc") || StringUtils::checkFileExtension(path, ".xtch");
}

bool ReaderActivity::isTxtFile(const std::string& path) {
  return StringUtils::checkFileExtension(path, ".txt") ||
         StringUtils::checkFileExtension(path, ".md");  // Treat .md as txt files (until we have a markdown reader)
}

std::unique_ptr<Epub> ReaderActivity::loadEpub(const std::string& path) {
  if (!SdMan.exists(path.c_str())) {
    Serial.printf("[%lu] [   ] File does not exist: %s\n", millis(), path.c_str());
    return nullptr;
  }

  auto epub = std::unique_ptr<Epub>(new Epub(path, "/.crosspoint"));
  if (epub->load()) {
    return epub;
  }

  Serial.printf("[%lu] [   ] Failed to load epub\n", millis());
  return nullptr;
}

std::unique_ptr<Xtc> ReaderActivity::loadXtc(const std::string& path) {
  if (!SdMan.exists(path.c_str())) {
    Serial.printf("[%lu] [   ] File does not exist: %s\n", millis(), path.c_str());
    return nullptr;
  }

  auto xtc = std::unique_ptr<Xtc>(new Xtc(path, "/.crosspoint"));
  if (xtc->load()) {
    return xtc;
  }

  Serial.printf("[%lu] [   ] Failed to load XTC\n", millis());
  return nullptr;
}

std::unique_ptr<Txt> ReaderActivity::loadTxt(const std::string& path) {
  if (!SdMan.exists(path.c_str())) {
    Serial.printf("[%lu] [   ] File does not exist: %s\n", millis(), path.c_str());
    return nullptr;
  }

  auto txt = std::unique_ptr<Txt>(new Txt(path, "/.crosspoint"));
  if (txt->load()) {
    return txt;
  }

  Serial.printf("[%lu] [   ] Failed to load TXT\n", millis());
  return nullptr;
}

// 检测TXT文件是否需要GBK转UTF-8转换
bool ReaderActivity::needsGbkToUtf8Conversion(const std::string& path) {
  FsFile probeFile;
  if (!SdMan.openFileForRead("TXT", path, probeFile)) {
    return false;
  }
  
  static uint8_t sample[512];
  const int n = probeFile.read(sample, sizeof(sample));
  probeFile.close();
  
  if (n <= 0) {
    return false;
  }
  
  bool hasUtf8Bom = (n >= 3 && sample[0] == 0xEF && sample[1] == 0xBB && sample[2] == 0xBF);
  if (hasUtf8Bom) {
    return false;  // UTF-8 with BOM
  }
  
  if (isValidUtf8(sample, static_cast<size_t>(n))) {
    return false;  // Valid UTF-8
  }
  
  // 需要GBK转换，检查缓存是否已存在
  const size_t hash = std::hash<std::string>{}(path);
  std::string cachePath = "/.crosspoint/txt_" + std::to_string(hash) + "/utf8.txt";
  return !SdMan.exists(cachePath.c_str());
}

void ReaderActivity::goToLibrary(const std::string& fromBookPath) {
  // If coming from a book, start in that book's folder; otherwise start from root
  const auto initialPath = fromBookPath.empty() ? "/" : extractFolderPath(fromBookPath);
  onGoToLibrary(initialPath);
}

void ReaderActivity::onGoToEpubReader(std::unique_ptr<Epub> epub) {
  const auto epubPath = epub->getPath();
  currentBookPath = epubPath;
  exitActivity();
  // 如果有 originalSourcePath（从最近阅读或睡眠恢复时传入），则传递给 EpubReaderActivity
  enterNewActivity(new EpubReaderActivity(
      renderer, mappedInput, std::move(epub), [this, epubPath] { goToLibrary(epubPath); }, [this] { onGoBack(); },
      originalSourcePath));
}

void ReaderActivity::onGoToXtcReader(std::unique_ptr<Xtc> xtc) {
  const auto xtcPath = xtc->getPath();
  currentBookPath = xtcPath;
  exitActivity();
  enterNewActivity(new XtcReaderActivity(
      renderer, mappedInput, std::move(xtc), [this, xtcPath] { goToLibrary(xtcPath); }, [this] { onGoBack(); }));
}

void ReaderActivity::onGoToTxtReader(std::unique_ptr<Txt> txt) {
  const auto txtPath = txt->getPath();
  constexpr auto cacheDir = "/.crosspoint";

  // 根据设置决定是直接读取TXT还是转换为EPUB
  if (SETTINGS.directTxtRead) {
    // 直读TXT模式
    currentBookPath = txtPath;
    exitActivity();
    enterNewActivity(new TxtReaderActivity(
        renderer, mappedInput, std::move(txt),
        [this, txtPath] { goToLibrary(txtPath); },
        [this] { onGoBack(); }));
    return;
  }

  // 转换为EPUB模式
  // Check cache validity; convert if needed
  if (!TxtToEpubConverter::isCacheValid(txtPath, cacheDir)) {
    const Rect popupRect = GUI.drawPopup(renderer, L3("正在转换TXT...", "正在轉換TXT...", "Converting TXT..."));
    renderer.displayBuffer();
    int lastProgressPct = -1;
    if (!TxtToEpubConverter::convert(txtPath, cacheDir, [&](int pct) {
          if (pct - lastProgressPct >= 5 || pct >= 100) {
            GUI.fillPopupProgress(renderer, popupRect, pct);
            renderer.displayBuffer();
            lastProgressPct = pct;
          }
        })) {
      // Conversion failed, fall back to TXT reader
      Serial.printf("[%lu] [RDR] TXT->EPUB conversion failed, falling back\n", millis());
      currentBookPath = txtPath;
      exitActivity();
      enterNewActivity(new TxtReaderActivity(
          renderer, mappedInput, std::move(txt),
          [this, txtPath] { goToLibrary(txtPath); }, [this] { onGoBack(); }));
      return;
    }
  }

  // Load the cached EPUB
  const auto epubPath = TxtToEpubConverter::getCachedEpubPath(txtPath, cacheDir);
  auto epub = loadEpub(epubPath);
  if (!epub) {
    // EPUB load failed, fall back to TXT reader
    Serial.printf("[%lu] [RDR] Cached EPUB load failed, falling back\n", millis());
    currentBookPath = txtPath;
    exitActivity();
    enterNewActivity(new TxtReaderActivity(
        renderer, mappedInput, std::move(txt),
        [this, txtPath] { goToLibrary(txtPath); }, [this] { onGoBack(); }));
    return;
  }

  // Open EpubReaderActivity with the converted book
  currentBookPath = txtPath;
  exitActivity();
  enterNewActivity(new EpubReaderActivity(
      renderer, mappedInput, std::move(epub),
      [this, txtPath] { goToLibrary(txtPath); }, [this] { onGoBack(); }, txtPath));
}

// 加载TXT文件并在需要GBK转换时显示提示
std::unique_ptr<Txt> ReaderActivity::loadTxtWithConversion(const std::string& path) {
  // 检测是否需要GBK转UTF-8转换
  if (needsGbkToUtf8Conversion(path)) {
    const Rect popupRect = GUI.drawPopup(renderer, L3("正在转换为UTF-8编码...", "正在轉換為UTF-8編碼...", "Converting to UTF-8..."));
    renderer.displayBuffer();
  }
  
  auto txt = loadTxt(path);
  
  if (txt) {
    // 转换完成，清除弹框
    renderer.clearScreen();
    renderer.displayBuffer();
  }
  
  return txt;
}

void ReaderActivity::onEnter() {
  ActivityWithSubactivity::onEnter();

  // Titles the book parsers generate themselves follow the UI language
  txtSectionTitleFormat = L3("第%d节", "第%d節", "Section %d");
  txtChapterTitleFormat = L3("第%d章", "第%d章", "Chapter %d");
  xtc::defaultChapterTitle = L3("全书", "全書", "Whole book");

  if (initialBookPath.empty()) {
    goToLibrary();  // Start from root when entering via Browse
    return;
  }

  // Show loading indicator only on first open (cache directory does not exist yet)
  {
    constexpr auto cacheBase = "/.crosspoint";
    const size_t hashVal = std::hash<std::string>{}(initialBookPath);
    std::string bookCacheDir;
    if (isXtcFile(initialBookPath)) {
      bookCacheDir = std::string(cacheBase) + "/xtc_" + std::to_string(hashVal);
    } else if (isTxtFile(initialBookPath)) {
      bookCacheDir = std::string(cacheBase) + "/txt_" + std::to_string(hashVal);
    } else {
      bookCacheDir = std::string(cacheBase) + "/epub_" + std::to_string(hashVal);
    }
    if (!SdMan.exists(bookCacheDir.c_str())) {
      renderer.clearScreen();
      renderer.drawCenteredText(UI_10_FONT_ID, renderer.getScreenHeight() / 2, L3("正在加载...章节多的书耗时较长", "正在載入...章節多的書耗時較長", "Loading... big books take longer"), true,
                                EpdFontFamily::BOLD);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    }
  }

  currentBookPath = initialBookPath;

  if (isXtcFile(initialBookPath)) {
    auto xtc = loadXtc(initialBookPath);
    if (!xtc) {
      onGoBack();
      return;
    }
    onGoToXtcReader(std::move(xtc));
  } else if (isTxtFile(initialBookPath)) {
    auto txt = loadTxtWithConversion(initialBookPath);
    if (!txt) {
      onGoBack();
      return;
    }
    onGoToTxtReader(std::move(txt));
  } else {
    auto epub = loadEpub(initialBookPath);
    if (!epub) {
      onGoBack();
      return;
    }
    onGoToEpubReader(std::move(epub));
  }
}
