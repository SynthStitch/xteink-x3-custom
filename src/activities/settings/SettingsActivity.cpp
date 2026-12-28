#include "SettingsActivity.h"

#include <GfxRenderer.h>
#include <HardwareSerial.h>

#include "ButtonRemapActivity.h"
#include "CalibreSettingsActivity.h"
#include "ClearCacheActivity.h"
#include "CrossPointSettings.h"
#include "I18n.h"
#include "KOReaderSettingsActivity.h"
#include "MappedInputManager.h"
#include "NumberSelectionActivity.h"
#include "OnlineOtaActivity.h"
#include "OtaUpdateActivity.h"
#include "SimpleBluetoothActivity.h"
#include "components/UITheme.h"
#include <EpdFontLoader.h>
#include "FontSelectionActivity.h"
#include "fontIds.h"
#include "JianGuoYunSettingsActivity.h"
#include "DataCapsuleSettingsActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "ResetSettingsActivity.h"
#include <SDCardManager.h>

#include "SettingsLists.h"
#include "activities/home/HomeActivity.h"

using CrossLink::Group;

// 引入版本号宏
#ifndef CROSSPOINT_VERSION
#define CROSSPOINT_VERSION "unknown"
#endif



const char* SettingsActivity::categoryNames[categoryCount] = {"Display", "Controls", "System"};

namespace {
constexpr int changeTabsMs = 700;

}  // namespace

void SettingsActivity::taskTrampoline(void* param) {
  auto* self = static_cast<SettingsActivity*>(param);
  self->displayTaskLoop();
}

void SettingsActivity::onEnter() {
  Activity::onEnter();
  renderingMutex = xSemaphoreCreateMutex();

  buildSettingsLists();

  // Reset selection to first category
  selectedCategoryIndex = 0;
  selectedSettingIndex = 0;

  // Legacy home opens the category strip. A CrossLink group opens directly on its first item.
  switch (group) {
    case Group::Buttons: currentSettings = &controlsSettings; break;
    case Group::Time: currentSettings = &timeSettings; break;
    case Group::System: currentSettings = &systemSettings; break;
    default: currentSettings = &displaySettings; break;
  }
  settingsCount = static_cast<int>(currentSettings->size());
  if (group != Group::Count && settingsCount) selectedSettingIndex = 1;

  // Trigger first update
  updateRequired = true;

  xTaskCreate(&SettingsActivity::taskTrampoline, "SettingsActivityTask",
              4096,               // Stack size
              this,               // Parameters
              1,                  // Priority
              &displayTaskHandle  // Task handle
  );
}

void SettingsActivity::buildSettingsLists() {
  // Build per-category vectors from the shared settings list
  displaySettings.clear();
  timeSettings.clear();
  controlsSettings.clear();
  systemSettings.clear();

  for (auto& setting : getSettingsList()) {
    if (!setting.category) continue;
    if (strcmp(setting.category, "Display") == 0) {
      displaySettings.push_back(std::move(setting));
    } else if (strcmp(setting.category, "Controls") == 0) {
      controlsSettings.push_back(std::move(setting));
    } else if (strcmp(setting.category, "System") == 0) {
      if (group != Group::Count && (setting.valuePtr == &CrossPointSettings::autoSyncTimeOnBoot ||
                                    setting.valuePtr == &CrossPointSettings::sleepTimeout)) {
        timeSettings.push_back(std::move(setting));
      } else {
        systemSettings.push_back(std::move(setting));
      }
    }
    // Web-only categories (Reader, KOReader Sync, OPDS Browser) are skipped for device UI
  }

  // Append device-only ACTION items (use key as stable identifier for matching)
  {
    auto act = SettingInfo::Action(L(Str::kRemapFrontButtons));
    act.key = "remapButtons";
    controlsSettings.insert(controlsSettings.begin(), std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kCustomStatusBarText));
    act.key = "customStatusBar";
    displaySettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kBluetoothSettings));
    act.key = "bluetooth";
    systemSettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kKOReaderSync));
    act.key = "koreader";
    systemSettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kJianGuoConfig));
    act.key = "jianguo";
    systemSettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kDataCapsuleConfig));
    act.key = "dataCapsule";
    systemSettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kClearCache));
    act.key = "clearCache";
    systemSettings.push_back(std::move(act));
  }
  if (SdMan.exists("/update/firmware.bin")) {
    auto act = SettingInfo::Action(L(Str::kSdCardUpdate));
    act.key = "sdOta";
    systemSettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kResetSettings));
    act.key = "resetSettings";
    systemSettings.push_back(std::move(act));
  }
  {
    auto act = SettingInfo::Action(L(Str::kCheckUpdate));
    act.key = "checkUpdate";
    systemSettings.push_back(std::move(act));
  }

  if (currentSettings) {
    settingsCount = static_cast<int>(currentSettings->size());
    if (selectedSettingIndex < 0 || selectedSettingIndex > settingsCount) selectedSettingIndex = 0;
    if (group != Group::Count && !selectedSettingIndex && settingsCount) selectedSettingIndex = 1;
  }
}

void SettingsActivity::onExit() {
  ActivityWithSubactivity::onExit();

  // Wait until not rendering to delete task to avoid killing mid-instruction to EPD
  xSemaphoreTake(renderingMutex, portMAX_DELAY);
  if (displayTaskHandle) {
    vTaskDelete(displayTaskHandle);
    displayTaskHandle = nullptr;
  }
  vSemaphoreDelete(renderingMutex);
  renderingMutex = nullptr;

  UITheme::getInstance().reload();  // Re-apply theme in case it was changed
}

void SettingsActivity::loop() {
  if (subActivity) {
    subActivity->loop();
    if (resetFinished) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      resetFinished = false;
      exitActivity();
      UITheme::getInstance().reload();
      buildSettingsLists();
      updateRequired = true;
      xSemaphoreGive(renderingMutex);
    }
    return;
  }
  bool hasChangedCategory = false;

  // Handle actions with early return
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (group == Group::Count && selectedSettingIndex == 0) {
      selectedCategoryIndex = (selectedCategoryIndex < categoryCount - 1) ? (selectedCategoryIndex + 1) : 0;
      hasChangedCategory = true;
      updateRequired = true;
    } else {
      toggleCurrentSetting();
      updateRequired = true;
      return;
    }
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    SETTINGS.saveToFile();
    EpdFontLoader::loadFontsFromSd(renderer);
    onGoHome();
    return;
  }

  const bool upReleased = mappedInput.wasReleased(MappedInputManager::Button::Up);
  const bool downReleased = mappedInput.wasReleased(MappedInputManager::Button::Down);
  const bool leftReleased = mappedInput.wasReleased(MappedInputManager::Button::Left);
  const bool rightReleased = mappedInput.wasReleased(MappedInputManager::Button::Right);
  const bool changeTab = mappedInput.getHeldTime() > changeTabsMs;

  if (group != Group::Count) {
    if (settingsCount && (upReleased || downReleased || leftReleased || rightReleased)) {
      const int delta = (upReleased || leftReleased) ? -1 : 1;
      selectedSettingIndex = 1 + (selectedSettingIndex - 1 + settingsCount + delta) % settingsCount;
      updateRequired = true;
    }
    return;
  }

  // Handle navigation
  if (upReleased && changeTab) {
    hasChangedCategory = true;
    selectedCategoryIndex = (selectedCategoryIndex > 0) ? (selectedCategoryIndex - 1) : (categoryCount - 1);
    updateRequired = true;
  } else if (downReleased && changeTab) {
    hasChangedCategory = true;
    selectedCategoryIndex = (selectedCategoryIndex < categoryCount - 1) ? (selectedCategoryIndex + 1) : 0;
    updateRequired = true;
  } else if (upReleased || leftReleased) {
    selectedSettingIndex = (selectedSettingIndex > 0) ? (selectedSettingIndex - 1) : (settingsCount);
    updateRequired = true;
  } else if (rightReleased || downReleased) {
    selectedSettingIndex = (selectedSettingIndex < settingsCount) ? (selectedSettingIndex + 1) : 0;
    updateRequired = true;
  }

  if (hasChangedCategory) {
    selectedSettingIndex = (selectedSettingIndex == 0) ? 0 : 1;
    switch (selectedCategoryIndex) {
      case 0:  // Display
        currentSettings = &displaySettings;
        break;
      case 1:  // Controls
        currentSettings = &controlsSettings;
        break;
      case 2:  // System
        currentSettings = &systemSettings;
        break;
    }
     settingsCount = static_cast<int>(currentSettings->size());
  }
}

void SettingsActivity::toggleCurrentSetting() {
  int selectedSetting = selectedSettingIndex - 1;
  if (selectedSetting < 0 || selectedSetting >= settingsCount) {
    return;
  }

  const auto& setting = (*currentSettings)[selectedSetting];

  if (setting.type == SettingType::TOGGLE && setting.valuePtr != nullptr) {
    // Toggle the boolean value using the member pointer
    const bool currentValue = SETTINGS.*(setting.valuePtr);
    SETTINGS.*(setting.valuePtr) = !currentValue;
  } else if (setting.type == SettingType::ENUM && setting.valuePtr != nullptr) {
    const uint8_t currentValue = SETTINGS.*(setting.valuePtr);
    SETTINGS.*(setting.valuePtr) = (currentValue + 1) % static_cast<uint8_t>(setting.enumValues.size());
    if (setting.valuePtr == &CrossPointSettings::uiTheme) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      UITheme::getInstance().reload();
      xSemaphoreGive(renderingMutex);
    }
    if (setting.valuePtr == &CrossPointSettings::systemLanguage) {
      // Setting names were resolved with the old language; rebuild them ("setting" is invalid afterwards)
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      buildSettingsLists();
      xSemaphoreGive(renderingMutex);
      SETTINGS.saveToFile();
      return;
    }
#ifdef CROSSPOINT_X3
    // 切换到全局生效时，自动开启晃动翻页
    if (setting.valuePtr == &CrossPointSettings::tiltScope &&
        SETTINGS.tiltScope == 1 && !SETTINGS.tiltPageTurnEnabled) {
      SETTINGS.tiltPageTurnEnabled = 1;
    }
#endif
  } else if (setting.type == SettingType::ENUM && setting.valueGetter && setting.valueSetter) {
    const uint8_t currentIndex = setting.valueGetter();
    setting.valueSetter((currentIndex + 1) % static_cast<uint8_t>(setting.enumValues.size()));
} else if (setting.type == SettingType::VALUE && setting.signedValuePtr != nullptr) {
    // 有符号数值类型：打开数字选择器
    const int currentValue = SETTINGS.*(setting.signedValuePtr);
    NumberSelectionActivity::Config config;
    config.title = (*currentSettings)[selectedSetting].name;
    config.minValue = setting.valueRange.min;
    config.maxValue = setting.valueRange.max;
    config.smallStep = setting.valueRange.step;
    config.largeStep = setting.valueRange.step * 5;
    config.isSigned = true;
    
    auto signedPtr = setting.signedValuePtr;
    xSemaphoreTake(renderingMutex, portMAX_DELAY);
    exitActivity();
    enterNewActivity(new NumberSelectionActivity(
        renderer, mappedInput, config, currentValue,
        [this, signedPtr](int value) {
          SETTINGS.*(signedPtr) = static_cast<int8_t>(value);
          SETTINGS.saveToFile();
          exitActivity();
          updateRequired = true;
        },
        [this]() {
          exitActivity();
          updateRequired = true;
        }));
    xSemaphoreGive(renderingMutex);
    return;  // 不在这里保存，回调里保存
} else if (setting.type == SettingType::VALUE && setting.valuePtr != nullptr) {
    // 无符号数值类型：打开数字选择器
    const int currentValue = SETTINGS.*(setting.valuePtr);
    NumberSelectionActivity::Config config;
    config.title = (*currentSettings)[selectedSetting].name;
    config.minValue = setting.valueRange.min;
    config.maxValue = setting.valueRange.max;
    config.smallStep = setting.valueRange.step;
    config.largeStep = setting.valueRange.step * 5;
    config.isSigned = false;
    // 根据设置名称设置单位或格式化函数
    if (strcmp(setting.name, L(Str::kRefreshFrequency)) == 0) {
      config.displayFormatter = [](int v) -> std::string {
        return std::to_string(v) + L(Str::kValPagesFullRefresh);
      };
    } else if (strcmp(setting.name, L(Str::kLineSpacing)) == 0) {
      config.displayFormatter = [](int v) -> std::string {
        return std::to_string(v / 10) + "." + std::to_string(v % 10) + L(Str::kValTimes);
      };
    }
    
    auto valuePtr = setting.valuePtr;
    xSemaphoreTake(renderingMutex, portMAX_DELAY);
    exitActivity();
    enterNewActivity(new NumberSelectionActivity(
        renderer, mappedInput, config, currentValue,
        [this, valuePtr](int value) {
          SETTINGS.*(valuePtr) = static_cast<uint8_t>(value);
          SETTINGS.saveToFile();
          exitActivity();
          updateRequired = true;
        },
        [this]() {
          exitActivity();
          updateRequired = true;
        }));
    xSemaphoreGive(renderingMutex);
    return;  // 不在这里保存，回调里保存
} else if (setting.type == SettingType::ACTION) {
    // Use key (stable identifier) for ACTION matching, not name (which is translated)
    const char* actKey = setting.key ? setting.key : "";
    if (strcmp(actKey, "remapButtons") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new ButtonRemapActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "koreader") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new KOReaderSettingsActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "opds") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new CalibreSettingsActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
            }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "jianguo") == 0) {
    xSemaphoreTake(renderingMutex, portMAX_DELAY);
    exitActivity();
    enterNewActivity(new JianGuoYunSettingsActivity(renderer, mappedInput, [this] {
      exitActivity();
      updateRequired = true;
    }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "dataCapsule") == 0) {
    xSemaphoreTake(renderingMutex, portMAX_DELAY);
    exitActivity();
    enterNewActivity(new DataCapsuleSettingsActivity(renderer, mappedInput, [this] {
      exitActivity();
      updateRequired = true;
    }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "clearCache") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new ClearCacheActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "sdOta") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new SdOtaUpdateActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "sdOta") == 0) {
      // duplicate sdOta key handled above
      ;
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new SdOtaUpdateActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "checkUpdate") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new OnlineOtaActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "bluetooth") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new SimpleBluetoothActivity(renderer, mappedInput, [this] {
        exitActivity();
        updateRequired = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "resetSettings") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new ResetSettingsActivity(renderer, mappedInput, [this] {
        // Rebuild after the child's loop returns, so the callback stays alive.
        resetFinished = true;
      }));
      xSemaphoreGive(renderingMutex);
    } else if (strcmp(actKey, "customStatusBar") == 0) {
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      exitActivity();
      enterNewActivity(new KeyboardEntryActivity(
          renderer, mappedInput, L(Str::kEnterStatusBarText), "", 10, 50, false,
          [this](const std::string& text) {
            // 追加到 /top.txt 文件
            if (!text.empty()) {
              FsFile file = SdMan.open("/top.txt", O_APPEND | O_WRITE | O_CREAT);
              if (file) {
                // 如果文件不为空，先写入换行符
                if (file.size() > 0) {
                  file.write('\n');
                }
                file.write(text.c_str(), text.length());
                file.close();
                // 设置标志，通知 HomeActivity 下次进入时需要重新加载名言
                setNeedReloadQuotes();
              }
            }
            exitActivity();
            updateRequired = true;
          },
          [this]() {
            exitActivity();
            updateRequired = true;
          }));
      xSemaphoreGive(renderingMutex);
    }
  } else {
    return;
  }

  SETTINGS.saveToFile();
}

void SettingsActivity::displayTaskLoop() {
  while (true) {
    if (updateRequired && !subActivity) {
      updateRequired = false;
      xSemaphoreTake(renderingMutex, portMAX_DELAY);
      render();
      xSemaphoreGive(renderingMutex);
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void SettingsActivity::render() const {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  auto metrics = UITheme::getInstance().getMetrics();

  int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  int bottom = metrics.buttonHintsHeight + metrics.verticalSpacing;
  if (group != Group::Count) {
    const char* title = CrossLink::groupRow(group).title;
    if (const auto* theme = UITheme::getInstance().crossLink()) {
      theme->drawTabs(renderer, CrossLink::Tab::Settings, false, title);
      const auto bounds = UITheme::getInstance().listBounds(renderer);
      contentTop = bounds.y;
      bottom = pageHeight - bounds.y - bounds.height;
    } else {
      GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, title);
    }
  } else {
    contentTop += metrics.tabBarHeight;
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, L(Str::kSystemSettings));

    std::vector<TabInfo> tabs;
    tabs.reserve(categoryCount);
    for (int i = 0; i < categoryCount; i++) {
      const char* tabName;
      switch (i) {
        case 0: tabName = L(Str::kCategoryDisplay); break;
        case 1: tabName = L(Str::kCategoryControls); break;
        case 2: tabName = L(Str::kCategorySystem); break;
        default: tabName = ""; break;
      }
      tabs.push_back({tabName, selectedCategoryIndex == i});
    }
    GUI.drawTabBar(renderer, Rect{0, metrics.topPadding + metrics.headerHeight + 4, pageWidth, metrics.tabBarHeight}, tabs,
                   selectedSettingIndex == 0);
  }

  const auto& settings = *currentSettings;        
  GUI.drawList(
      renderer,
      Rect{0, contentTop, pageWidth, pageHeight - contentTop - bottom},
      settingsCount, selectedSettingIndex - 1, 
      // 设置项名称：直接显示 name（已通过 L() 国际化）
      [&settings](int index) { 
          return std::string(settings[index].name); 
      },
      nullptr, nullptr,
      // 第二个回调：设置项值（国际化显示）
      [&settings](int i) {
        std::string valueText = "";
        if (settings[i].type == SettingType::TOGGLE && settings[i].valuePtr != nullptr) {
          const bool value = SETTINGS.*(settings[i].valuePtr);
          valueText = value ? L(Str::kOn) : L(Str::kOff);
        } else if (settings[i].type == SettingType::ENUM && settings[i].valuePtr != nullptr) {
          const uint8_t value = SETTINGS.*(settings[i].valuePtr);
          if (value < settings[i].enumValues.size()) valueText = settings[i].enumValues[value];
        } else if (settings[i].type == SettingType::ENUM && settings[i].valueGetter) {
          const uint8_t idx = settings[i].valueGetter();
          if (idx < static_cast<uint8_t>(settings[i].enumValues.size())) {
            valueText = settings[i].enumValues[idx];
          }
        } else if (settings[i].type == SettingType::VALUE && settings[i].signedValuePtr != nullptr) {
          valueText = std::to_string(static_cast<int>(SETTINGS.*(settings[i].signedValuePtr)));
        } else if (settings[i].type == SettingType::VALUE && settings[i].valuePtr != nullptr) {
          // 数值型：特殊处理行间距显示为X.X倍格式
          const int v = SETTINGS.*(settings[i].valuePtr);
          if (settings[i].key && strcmp(settings[i].key, "lineSpacing") == 0) {
            valueText = std::to_string(v / 10) + "." + std::to_string(v % 10) + L(Str::kValTimes);
          } else if (settings[i].key && strcmp(settings[i].key, "refreshFrequency") == 0) {
            valueText = std::to_string(v) + L(Str::kValPagesFullRefresh);
          } else {
            valueText = std::to_string(v);
          }
        } else if (settings[i].type == SettingType::ACTION &&
            settings[i].key && strcmp(settings[i].key, "bluetooth") == 0) {
          // 显示蓝牙状态
          try {
            auto& btMgr = BluetoothHIDManager::getInstance();
            valueText = btMgr.isEnabled() ? L(Str::kOn) : L(Str::kOff);
          } catch (...) {
            valueText = L(Str::kError);
          }
        } else if (settings[i].type == SettingType::ACTION &&
            settings[i].key && strcmp(settings[i].key, "checkUpdate") == 0) {
          // 显示版本号
          valueText = CROSSPOINT_VERSION;
        }
        return valueText;
      });

  // Draw help text
  const auto labels = mappedInput.mapLabels(L(Str::kBack), L(Str::kToggle), L(Str::kUp), L(Str::kDown));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  // Always use standard refresh for settings screen
  renderer.displayBuffer();
}
