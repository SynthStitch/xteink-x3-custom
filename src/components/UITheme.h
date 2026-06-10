#pragma once

#include <functional>
#include <vector>

#include "CrossPointSettings.h"
#include "components/themes/BaseTheme.h"

enum class ThemeType { Lyra, Fengyan };

class UITheme {
  // Static instance
  static UITheme instance;

 public:
  UITheme();
  static UITheme& getInstance() { return instance; }

  const ThemeMetrics& getMetrics() { return *currentMetrics; }
  const BaseTheme& getTheme() { return *currentTheme; }
  ThemeType getThemeType() { return currentThemeType; }
  void reload();
  static int getNumberOfItemsPerPage(const GfxRenderer& renderer, bool hasHeader, bool hasTabBar, bool hasButtonHints,
                                     bool hasSubtitle);
  static std::string getCoverThumbPath(std::string coverBmpPath, int coverWidth, int coverHeight);
  static UIIcon getFileIcon(const std::string& filename);

 private:
  const ThemeMetrics* currentMetrics;
  const BaseTheme* currentTheme;
  ThemeType currentThemeType;
};

// Helper macro to access current theme
#define GUI UITheme::getInstance().getTheme()
