#include "UITheme.h"

#include <GfxRenderer.h>

#include "RecentBooksStore.h"
#include "components/themes/lyra/LyraTheme.h"
#include "components/themes/crosslink/CrossLinkTheme.h"
#include "components/themes/fengyan/FengyanTheme.h"
#include "util/StringUtils.h"

UITheme UITheme::instance;

UITheme::UITheme() { reload(); }

void UITheme::reload() {
  // Fixed lifetime: changing theme must not leak the old theme or invalidate in-flight draws.
  static const LyraTheme lyra;
  static const FengyanTheme fengyan;
  static const CrossLinkTheme classic(CrossLinkTheme::Style::Classic);
  static const CrossLinkTheme pixel(CrossLinkTheme::Style::Pixel);
  static const CrossLinkTheme sigil(CrossLinkTheme::Style::Sigil);
  static const CrossLinkTheme y2k(CrossLinkTheme::Style::Y2K);
  currentCrossLink = nullptr;
  switch (SETTINGS.uiTheme) {
    case CrossPointSettings::CLASSIC:
      currentTheme = &fengyan;
      currentMetrics = &FengyanMetrics::values;
      currentThemeType = ThemeType::Fengyan;
      break;
    case CrossPointSettings::LYRA:
      currentTheme = &lyra;
      currentMetrics = &LyraMetrics::values;
      currentThemeType = ThemeType::Lyra;
      break;
    case CrossPointSettings::Y2K:
      currentCrossLink = &y2k;
      currentThemeType = ThemeType::Y2K;
      break;
    case CrossPointSettings::CYBER_SIGIL:
      currentCrossLink = &sigil;
      currentThemeType = ThemeType::CyberSigil;
      break;
    case CrossPointSettings::CROSSLINK_PIXEL:
      currentCrossLink = &pixel;
      currentThemeType = ThemeType::CrossLinkPixel;
      break;
    default:
      currentCrossLink = &classic;
      currentThemeType = ThemeType::CrossLinkV2;
  }
  if (currentCrossLink) {
    currentTheme = currentCrossLink;
    currentMetrics = &CrossLink::metrics;
  }
}

Rect UITheme::listBounds(const GfxRenderer& renderer) const {
  const auto& m = *currentMetrics;
  const int top = currentCrossLink ? CrossLink::cardTop : m.topPadding + m.headerHeight + m.verticalSpacing;
  const int bottom = currentCrossLink ? CrossLink::footerHeight : m.buttonHintsHeight + m.verticalSpacing;
  return Rect{0, top, renderer.getScreenWidth(), renderer.getScreenHeight() - top - bottom};
}

int UITheme::getNumberOfItemsPerPage(const GfxRenderer& renderer, bool hasHeader, bool hasTabBar, bool hasButtonHints,
                                     bool hasSubtitle) {
  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();
  int reservedHeight = metrics.topPadding;
  if (hasHeader) {
    reservedHeight += metrics.headerHeight + metrics.verticalSpacing;
  }
  if (hasTabBar) {
    reservedHeight += metrics.tabBarHeight;
  }
  if (hasButtonHints) {
    reservedHeight += metrics.verticalSpacing + metrics.buttonHintsHeight;
  }
  const int availableHeight = renderer.getScreenHeight() - reservedHeight;
  int rowHeight = hasSubtitle ? metrics.listWithSubtitleRowHeight : metrics.listRowHeight;
  return availableHeight / rowHeight;
}

std::string UITheme::getCoverThumbPath(std::string coverBmpPath, int coverWidth, int coverHeight) {
  // Replace [WIDTH] placeholder first
  size_t posW = coverBmpPath.find("[WIDTH]", 0);
  if (posW != std::string::npos) {
    coverBmpPath.replace(posW, 7, std::to_string(coverWidth));
  }
  // Replace [HEIGHT] placeholder
  size_t posH = coverBmpPath.find("[HEIGHT]", 0);
  if (posH != std::string::npos) {
    coverBmpPath.replace(posH, 8, std::to_string(coverHeight));
  }
  return coverBmpPath;
}

UIIcon UITheme::getFileIcon(const std::string& filename) {
  // Check if it's a directory (ends with '/')
  if (!filename.empty() && filename.back() == '/') {
    return UIIcon::Folder;
  }
  // Check for book file extensions
  if (StringUtils::checkFileExtension(filename, ".epub") ||
      StringUtils::checkFileExtension(filename, ".xtc") ||
      StringUtils::checkFileExtension(filename, ".xtch")) {
    return UIIcon::Book;
  }
  // Check for text file extensions
  if (StringUtils::checkFileExtension(filename, ".txt") ||
      StringUtils::checkFileExtension(filename, ".md")) {
    return UIIcon::Text;
  }
  // Check for image file extensions
  if (StringUtils::checkFileExtension(filename, ".bmp") ||
      StringUtils::checkFileExtension(filename, ".png") ||
      StringUtils::checkFileExtension(filename, ".jpg") ||
      StringUtils::checkFileExtension(filename, ".jpeg")) {
    return UIIcon::Image;
  }
  // Check for font file extensions
  if (StringUtils::checkFileExtension(filename, ".epdfont")) {
    return UIIcon::Text;  // 使用文本图标表示字体文件
  }
  // Default to generic file icon
  return UIIcon::File;
}
