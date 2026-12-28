#pragma once

#include <functional>
#include <vector>

#include "CrossPointSettings.h"
#include "components/themes/BaseTheme.h"

class CrossLinkTheme;
enum class ThemeType { Lyra, Fengyan, CrossLinkV2, CrossLinkPixel, CyberSigil, Y2K };

class UITheme {
  // Static instance
  static UITheme instance;

 public:
  UITheme();
  static UITheme& getInstance() { return instance; }

  const ThemeMetrics& getMetrics() { return *currentMetrics; }
  const BaseTheme& getTheme() { return *currentTheme; }
  ThemeType getThemeType() { return currentThemeType; }
  const CrossLinkTheme* crossLink() const { return currentCrossLink; }
  void reload();
  Rect listBounds(const GfxRenderer& renderer) const;
  static int getNumberOfItemsPerPage(const GfxRenderer& renderer, bool hasHeader, bool hasTabBar, bool hasButtonHints,
                                     bool hasSubtitle);
  static std::string getCoverThumbPath(std::string coverBmpPath, int coverWidth, int coverHeight);
  static UIIcon getFileIcon(const std::string& filename);

 private:
  const CrossLinkTheme* currentCrossLink = nullptr;
  const ThemeMetrics* currentMetrics;
  const BaseTheme* currentTheme;
  ThemeType currentThemeType;
};

// Helper macro to access current theme
#define GUI UITheme::getInstance().getTheme()
