#include <Arduino.h>
#include <EpdFontLoader.h>
#include <Epub.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <SDCardManager.h>
#include <SPI.h>
#include <builtinFonts/all.h>

#include <cstring>

#include <HalPowerManager.h>
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "I18n.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "ReadingStatsStore.h"
#include "RecentBooksStore.h"
#include "activities/boot_sleep/BootActivity.h"
#include "activities/boot_sleep/SleepActivity.h"
#include "activities/browser/OpdsBookBrowserActivity.h"
#include "activities/home/HomeActivity.h"
#include "activities/home/MyLibraryActivity.h"
#include "activities/home/RecentBooksActivity.h"
#include "activities/network/CrossPointWebServerActivity.h"
#include "activities/reader/ReaderActivity.h"
#include "activities/settings/SettingsActivity.h"
#include "activities/settings/SimpleBluetoothActivity.h"
#include "activities/settings/JianGuoYunSettingsActivity.h"
#include "activities/settings/DataCapsuleSettingsActivity.h"
#include "activities/util/FullScreenMessageActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "managers/FontCacheManager.h"
#include "activities/browser/JianGuoBrowserActivity.h"
#include "activities/browser/DataCapsuleBrowserActivity.h"
#include "activities/reader/BookmarkNotesActivity.h"

#include <BluetoothHIDManager.h>
#include "util/ButtonNavigator.h"

#ifdef CROSSPOINT_X3
#include "TiltPageTurnDetector.h"
#include "DS3231RTC.h"
#endif
#include "ReaderClock.h"
#include <WiFi.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include "WifiCredentialStore.h"


HalDisplay display;
HalGPIO gpio;
MappedInputManager mappedInputManager(gpio);
GfxRenderer renderer(display);
Activity* currentActivity;

#ifdef CROSSPOINT_X3
TiltPageTurnDetector tiltDetector;
#endif

// NTP 同步状态机
enum class NtpSyncState {
  IDLE,           // 未开始
  PENDING,        // 等待在主线程执行
  CONNECTING,     // 正在连接WiFi
  SYNCING,        // 正在同步NTP
  CLEANING_UP     // 正在清理WiFi
};

static NtpSyncState ntpSyncState = NtpSyncState::IDLE;
static unsigned long scheduledAt;

void ReaderClock::releaseBootWifi() {
  ntpSyncState = NtpSyncState::IDLE;
}

void syncNtpTime() {
  if (APP_STATE.ntpSyncedThisBoot || !SETTINGS.autoSyncTimeOnBoot) return;
  APP_STATE.ntpSyncedThisBoot = true;
  scheduledAt = millis();
  ntpSyncState = NtpSyncState::PENDING;
}

// Fonts - 只保留 NotoSans 系统字体
#ifndef OMIT_FONTS
EpdFont notosans12RegularFont(&notosans_13_bold);
EpdFont notosans12BoldFont(&notosans_13_bold);
EpdFont notosans12ItalicFont(&notosans_13_bold);
EpdFont notosans12BoldItalicFont(&notosans_13_bold);
EpdFontFamily notosans12FontFamily(&notosans12RegularFont, &notosans12BoldFont, &notosans12ItalicFont,
                                   &notosans12BoldItalicFont);
EpdFont notosans14RegularFont(&notosans_13_bold);
EpdFont notosans14BoldFont(&notosans_13_bold);
EpdFont notosans14ItalicFont(&notosans_13_bold);
EpdFont notosans14BoldItalicFont(&notosans_13_bold);
EpdFontFamily notosans14FontFamily(&notosans14RegularFont, &notosans14BoldFont, &notosans14ItalicFont,
                                   &notosans14BoldItalicFont);
EpdFont notosans16RegularFont(&notosans_13_bold);
EpdFont notosans16BoldFont(&notosans_13_bold);
EpdFont notosans16ItalicFont(&notosans_13_bold);
EpdFont notosans16BoldItalicFont(&notosans_13_bold);
EpdFontFamily notosans16FontFamily(&notosans16RegularFont, &notosans16BoldFont, &notosans16ItalicFont,
                                   &notosans16BoldItalicFont);
EpdFont notosans18RegularFont(&notosans_13_bold);
EpdFont notosans18BoldFont(&notosans_13_bold);
EpdFont notosans18ItalicFont(&notosans_13_bold);
EpdFont notosans18BoldItalicFont(&notosans_13_bold);
EpdFontFamily notosans18FontFamily(&notosans18RegularFont, &notosans18BoldFont, &notosans18ItalicFont,
                                   &notosans18BoldItalicFont);
#endif  // OMIT_FONTS

EpdFont smallFont(&notosans_13_bold);
EpdFontFamily smallFontFamily(&smallFont);

EpdFont ui10RegularFont(&notosans_13_bold);
EpdFont ui10BoldFont(&notosans_13_bold);
EpdFontFamily ui10FontFamily(&ui10RegularFont, &ui10BoldFont);

EpdFont ui12RegularFont(&notosans_13_bold);
EpdFont ui12BoldFont(&notosans_13_bold);
EpdFontFamily ui12FontFamily(&ui12RegularFont, &ui12BoldFont);


// measurement of power button press duration calibration value
unsigned long t1 = 0;
unsigned long t2 = 0;

// Deferred delete: activity objects are not freed immediately in exitActivity()
// to prevent use-after-free when exitActivity() is called from within the
// activity's own call stack (e.g., reader back button callback chain).
static Activity* deferredDeleteActivity = nullptr;

void exitActivity() {
  if (currentActivity) {
    currentActivity->onExit();
    // If there's a previously deferred activity, delete it now (it's no longer
    // in any call stack since we've completed at least one full loop iteration).
    if (deferredDeleteActivity) {
      delete deferredDeleteActivity;
    }
    deferredDeleteActivity = currentActivity;
    currentActivity = nullptr;
  }
}

void enterNewActivity(Activity* activity) {
  currentActivity = activity;
  currentActivity->onEnter();
}

// Verify power button press duration on wake-up from deep sleep
// Pre-condition: isWakeupByPowerButton() == true
void verifyPowerButtonDuration() {
  // If long-press-to-boot is disabled, any press length is sufficient to boot.
  // This is independent of the shortPwrBtn (power button function) setting,
  // because the device is not yet on when this check runs.
  if (!SETTINGS.longPressBoot) {
    return;
  }

  // Long press required to boot (2 seconds), regardless of shortPwrBtn setting.
  const auto start = millis();
  bool abort = false;
  // Subtract the current time, because inputManager only starts counting the HeldTime from the first update()
  // This way, we remove the time we already took to reach here from the duration,
  // assuming the button was held until now from millis()==0 (i.e. device start time).
  const uint16_t calibration = start;
  constexpr uint16_t bootPressDuration = 2000;  // Always 2 seconds to boot
  const uint16_t calibratedPressDuration =
      (calibration < bootPressDuration) ? bootPressDuration - calibration : 1;

  gpio.update();
  // Needed because inputManager.isPressed() may take up to ~500ms to return the correct state
  while (!gpio.isPressed(HalGPIO::BTN_POWER) && millis() - start < 1000) {
    delay(10);  // only wait 10ms each iteration to not delay too much in case of short configured duration.
    gpio.update();
  }

  t2 = millis();
  if (gpio.isPressed(HalGPIO::BTN_POWER)) {
    do {
      delay(10);
      gpio.update();
    } while (gpio.isPressed(HalGPIO::BTN_POWER) && gpio.getHeldTime() < calibratedPressDuration);
    abort = gpio.getHeldTime() < calibratedPressDuration;
  } else {
    abort = true;
  }

  if (abort) {
    // Button released too early. Returning to sleep.
    // IMPORTANT: Re-arm the wakeup trigger before sleeping again
    gpio.startDeepSleep();
  }
}

void waitForPowerRelease() {
  gpio.update();
  while (gpio.isPressed(HalGPIO::BTN_POWER)) {
    delay(50);
    gpio.update();
  }
}

// Enter deep sleep mode
void enterDeepSleep() {
  //等待渲染完成
  uint32_t waitStart = millis();
  const uint32_t MAX_WAIT_TIME = 5000; // 最多等5秒
  while (!APP_STATE.isRenderComplete) {
    Serial.printf("[%lu] [MAIN] Waiting for main render to complete...\n", millis());
    vTaskDelay(100 / portTICK_PERIOD_MS); // 每100ms检查一次
    
    // 超时保护：避免卡死
    if (millis() - waitStart > MAX_WAIT_TIME) {
      Serial.printf("[%lu] [MAIN] Wait timeout, proceed with PNG render\n", millis());
      break;
    }
  }
  //原逻辑

  APP_STATE.lastSleepFromReader = currentActivity && currentActivity->isReaderActivity();
  APP_STATE.saveToFile();

  //bluetooth
  try {
    auto& btMgr = BluetoothHIDManager::getInstance();
    if (btMgr.isEnabled()) {
      Serial.printf("SLP", "Disabling Bluetooth before deep sleep");
      btMgr.disable();
    }
  } catch (...) {
    Serial.printf("SLP", "Could not disable Bluetooth");
  }


  exitActivity();
  enterNewActivity(new SleepActivity(renderer, mappedInputManager));

  display.deepSleep();
  Serial.printf("[%lu] [   ] Power button press calibration value: %lu ms\n", millis(), t2 - t1);
  Serial.printf("[%lu] [   ] Entering deep sleep (display will be powered off by battery latch).\n", millis());

  gpio.startDeepSleep();
}


void onGoHome();
void openHomeTab(CrossLink::Tab tab, int row = 0);
void returnToTransfer() { openHomeTab(CrossLink::Tab::Transfer); }
void returnToHistory() { openHomeTab(CrossLink::Tab::History); }
void onGoToMyLibraryWithPath(const std::string& path);
void onGoToRecentBooks();
// RecentBooksActivity clears its list on exit, so own the paths before closing the activity.
void onGoToReader(std::string initialEpubPath, std::string originalSourcePath = "") {
  exitActivity();
  enterNewActivity(
      new ReaderActivity(renderer, mappedInputManager, initialEpubPath, onGoHome, onGoToMyLibraryWithPath, originalSourcePath));
}

void onGoToFileTransfer() {
  exitActivity();
  enterNewActivity(new CrossPointWebServerActivity(renderer, mappedInputManager, onGoHome));
}

void onGoToSettings() {
  exitActivity();
  enterNewActivity(new SettingsActivity(renderer, mappedInputManager, onGoHome, CrossLink::Group::Count));
}

void onGoToMyLibrary() {
  exitActivity();
  enterNewActivity(new MyLibraryActivity(renderer, mappedInputManager, onGoHome,
                                         [](const std::string& path, const std::string& originalSourcePath) { onGoToReader(path, originalSourcePath); }));
}

void onGoToRecentBooks() {
  exitActivity();
  enterNewActivity(new RecentBooksActivity(renderer, mappedInputManager, returnToHistory,
                                           [](const std::string& path, const std::string& originalSourcePath) { onGoToReader(path, originalSourcePath); }));
}

void onGoToMyLibraryWithPath(const std::string& path) {
  exitActivity();
  enterNewActivity(new MyLibraryActivity(renderer, mappedInputManager, onGoHome,
                                         [](const std::string& p, const std::string& originalSourcePath) { onGoToReader(p, originalSourcePath); }, path));
}

void onGoToBrowser() {
  exitActivity();
  enterNewActivity(new OpdsBookBrowserActivity(renderer, mappedInputManager, returnToTransfer));
}
void onGoToJianGuoYun() {
  exitActivity();
  if (*SETTINGS.jgUsername)
    enterNewActivity(new JianGuoBrowserActivity(renderer, mappedInputManager, returnToTransfer));
  else
    enterNewActivity(new JianGuoYunSettingsActivity(renderer, mappedInputManager, returnToTransfer));
}

void onGoToDataCapsule() {
  exitActivity();
  if (*SETTINGS.dcUsername)
    enterNewActivity(new DataCapsuleBrowserActivity(renderer, mappedInputManager, returnToTransfer));
  else
    enterNewActivity(new DataCapsuleSettingsActivity(renderer, mappedInputManager, returnToTransfer));
}

void onGoToBookmarkNotes() {
  exitActivity();
  enterNewActivity(new BookmarkNotesActivity(
      renderer, mappedInputManager,
      returnToHistory,
      [](const std::string& bookPath, float percentage) {
        // Store pending percentage in APP_STATE so EpubReaderActivity can apply it after loading
        APP_STATE.pendingBookmarkPercent = percentage;
        onGoToReader(bookPath);
      }));
}

void openSection(CrossLink::Action action, int row) {
  using CrossLink::Action;
  if (action != Action::SettingsGroup && action != Action::Bluetooth && action != Action::Wifi &&
      action != Action::Calibre && action != Action::Hotspot) return;
  exitActivity();
  if (action == Action::SettingsGroup) {
    enterNewActivity(new SettingsActivity(renderer, mappedInputManager,
        [row] { openHomeTab(CrossLink::Tab::Settings, row); }, static_cast<CrossLink::Group>(row)));
  } else if (action == Action::Bluetooth) {
    enterNewActivity(new SimpleBluetoothActivity(renderer, mappedInputManager, returnToTransfer));
  } else {
    const auto mode = action == Action::Wifi ? NetworkMode::JOIN_NETWORK :
                      action == Action::Calibre ? NetworkMode::CONNECT_CALIBRE : NetworkMode::CREATE_HOTSPOT;
    enterNewActivity(new CrossPointWebServerActivity(renderer, mappedInputManager, returnToTransfer, mode));
  }
}

void onGoHome() { openHomeTab(CrossLink::Tab::Books); }

void openHomeTab(CrossLink::Tab tab, int row) {
  exitActivity();
  // Web settings may have changed while the transfer activity owned the display.
  UITheme::getInstance().reload();
  enterNewActivity(new HomeActivity(renderer, mappedInputManager,
                                    [](const std::string& path, const std::string& originalSourcePath) { onGoToReader(path, originalSourcePath); },
                                    onGoToMyLibrary, onGoToRecentBooks,
                                    onGoToSettings, onGoToFileTransfer, onGoToBrowser, onGoToJianGuoYun,
                                    onGoToDataCapsule, onGoToBookmarkNotes, openSection, tab, row));
}

void setupDisplayAndFonts() {
  display.begin();
  renderer.begin();
  Serial.printf("[%lu] [   ] Display initialized\n", millis());
#ifndef OMIT_FONTS
  // 只加载 NotoSans 系统内置字体
  renderer.insertFont(NOTOSANS_12_FONT_ID, notosans12FontFamily);
  renderer.insertFont(NOTOSANS_14_FONT_ID, notosans14FontFamily);
  renderer.insertFont(NOTOSANS_16_FONT_ID, notosans16FontFamily);
  renderer.insertFont(NOTOSANS_18_FONT_ID, notosans18FontFamily);
#endif  // OMIT_FONTS
  renderer.insertFont(UI_10_FONT_ID, ui10FontFamily);
  renderer.insertFont(UI_12_FONT_ID, ui12FontFamily);
  renderer.insertFont(SMALL_FONT_ID, smallFontFamily);
  Serial.printf("[%lu] [   ] Fonts setup\n", millis());
}


void setup() {
    // force serial for debugging
    Serial.begin(115200);
    delay(500);
    Serial.printf("[%lu] [DBG] setup() start - FIRMWARE DEBUG BUILD 001\n", millis());

    ReaderClock::applyTimezone();
    Serial.flush();

    t1 = millis();

    gpio.begin();
    powerManager.begin();  // X3 inits I2C fuel gauge; X4 is a no-op for ADC

    // Only start serial if USB connected
    if (gpio.isUsbConnected()) {
        Serial.begin(115200);
        // Wait up to 3 seconds for Serial to be ready to catch early logs
        unsigned long start = millis();
        while (!Serial && (millis() - start) < 3000) {
            delay(10);
        }
    }

    // SD Card Initialization
    if (!SdMan.begin()) {
        Serial.printf("[%lu] [   ] SD card initialization failed\n", millis());
        setupDisplayAndFonts();
        exitActivity();
        enterNewActivity(new FullScreenMessageActivity(renderer, mappedInputManager, "SD card error", EpdFontFamily::BOLD));
        return;
    }

    SETTINGS.loadFromFile();
    KOREADER_STORE.loadFromFile();
    READING_STATS.loadFromFile();
    UITheme::getInstance().reload();

    ButtonNavigator::setMappedInputManager(mappedInputManager);
    
    // 开机时强制不自动启动蓝牙，避免内存不足导致 crash
    // 用户需在蓝牙设置中手动开启；阅读器仅在蓝牙已启用时才自动连接
    SETTINGS.bluetoothEnabled = 0;

    // 设置蓝牙按钮注入回调（仅需设置一次，在开机时完成）
    // 蓝牙的自动连接在 EpubReaderActivity::onEnter() 中同步执行
    try {
        auto& btMgr = BluetoothHIDManager::getInstance();
        btMgr.setButtonInjector([](uint8_t buttonIndex) {
            gpio.injectButtonPress(buttonIndex);
        });
    } catch (...) {
        Serial.printf("[%lu] [MAIN] 蓝牙按钮注入回调设置失败\n", millis());
    }

#ifdef CROSSPOINT_X3
    // ========== 晃动翻页传感器初始化（仅在功能开启时） ==========
    tiltDetector.setActionCallback([](TiltPageTurnDetector::Action action) {
        switch (action) {
            case TiltPageTurnDetector::Action::PREV_PAGE:
                gpio.injectButtonPress(SETTINGS.frontButtonLeft);
                Serial.println("[TILT] -> Prev page");
                break;
            case TiltPageTurnDetector::Action::NEXT_PAGE:
                gpio.injectButtonPress(SETTINGS.frontButtonRight);
                Serial.println("[TILT] -> Next page");
                break;
            case TiltPageTurnDetector::Action::TOGGLE_AUTO_PAGE_TURN:
                SETTINGS.autoPageTurnEnabled = SETTINGS.autoPageTurnEnabled ? 0 : 1;
                SETTINGS.saveToFile();
                Serial.printf("[TILT] -> Auto page turn: %s\n",
                              SETTINGS.autoPageTurnEnabled ? "ON" : "OFF");
                break;
            case TiltPageTurnDetector::Action::OPEN_MENU:
                gpio.injectButtonPress(SETTINGS.frontButtonBack);
                Serial.println("[TILT] -> Open menu");
                break;
            case TiltPageTurnDetector::Action::AUTO_ROTATE:
                // 自动旋转：由 EpubReaderActivity 在 loop 中轮询 detectedOrientation 处理
                // 这里不直接操作，因为方向切换需要 reader 内部的 applyOrientation
                Serial.printf("[ROTATE] -> Orientation change detected: %d\n", 
                              tiltDetector.getDetectedOrientation());
                break;
            default:
                break;
        }
    });
    if (SETTINGS.tiltPageTurnEnabled || SETTINGS.tapPageTurnEnabled || SETTINGS.autoRotateEnabled) {
        tiltDetector.begin(X3_I2C_SDA, X3_I2C_SCL);
        Serial.printf("[%lu] [TILT] 传感器初始化完成 (ready=%d, tilt=%d, tap=%d, rotate=%d)\n", 
                      millis(), tiltDetector.isReady(), SETTINGS.tiltPageTurnEnabled, 
                      SETTINGS.tapPageTurnEnabled, SETTINGS.autoRotateEnabled);
    } else {
        Serial.printf("[%lu] [TILT] 晃动/敲击/旋转均未启用，跳过传感器初始化\n", millis());
    }

    // ========== I2C 总线扫描结果（已确认设备）==========
    // 0x55 - BQ27220 (Fuel Gauge)
    // 0x68 - DS3231/DS1307 (RTC)
    // 0x6B - QMI8658 (IMU)
    // 0x7E - Unknown

    // ========== 从 RTC 恢复系统时钟 ==========
    if (DS3231RTC::syncSystemFromRTC()) {
        struct tm timeinfo;
        time_t now = time(nullptr);
        localtime_r(&now, &timeinfo);
        Serial.printf("[%lu] [RTC] System time: %04d-%02d-%02d %02d:%02d:%02d\n",
                      millis(), timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                      timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    } else {
        Serial.printf("[%lu] [RTC] Failed to sync system clock from RTC\n", millis());
    }

#endif  // CROSSPOINT_X3

    // ... 后面的代码完全保留不变 ...
    
    switch (gpio.getWakeupReason()) {
        case HalGPIO::WakeupReason::PowerButton:
            // Woken by power button: verify the user held long enough
            verifyPowerButtonDuration();
            break;
        case HalGPIO::WakeupReason::AfterFlash:
            break;
        case HalGPIO::WakeupReason::AfterUSBPower:
            break;
        default:
            break;
    }

    Serial.printf("[%lu] [   ] Starting CrossPoint version " CROSSPOINT_VERSION "\n", millis());

    // 初始化字体缓存管理器（Flash 分区 mmap）
    FontCacheManager::begin();
    Serial.printf("[%lu] [DBG] FontCacheManager initialized\n", millis());
    Serial.flush();

    setupDisplayAndFonts();
    Serial.printf("[%lu] [DBG] setupDisplayAndFonts done\n", millis());
    Serial.flush();

    EpdFontLoader::loadFontsFromSd(renderer);
    Serial.printf("[%lu] [DBG] loadFontsFromSd done\n", millis());
    Serial.flush();

    exitActivity();
    enterNewActivity(new BootActivity(renderer, mappedInputManager));

    APP_STATE.loadFromFile();
    RECENT_BOOKS.loadFromFile();

    // Boot to home screen or reader
    if (APP_STATE.openEpubPath.empty() || !APP_STATE.lastSleepFromReader ||
        mappedInputManager.isPressed(MappedInputManager::Button::Back) || APP_STATE.readerActivityLoadCount > 0) {
        Serial.printf("[%lu] [MAIN] home1\n", millis());
        onGoHome();
    } else {
        const auto path = APP_STATE.openEpubPath;
        // 查找最近阅读记录，获取原始源文件路径（如果是从 TXT 转换的 EPUB）
        std::string originalSourcePath;
        const auto& recentBooks = RECENT_BOOKS.getBooks();
        for (const auto& book : recentBooks) {
            if (book.path == path) {
                originalSourcePath = book.originalSourcePath;
                break;
            }
        }
        APP_STATE.openEpubPath = "";
        APP_STATE.readerActivityLoadCount++;
        APP_STATE.saveToFile();
        Serial.printf("[%lu] [MAIN] reader\n", millis());
        onGoToReader(path, originalSourcePath);
    }

#ifdef CROSSPOINT_X3
    syncNtpTime();
#endif

    // Ensure we're not still holding the power button before leaving setup
    waitForPowerRelease();
}
void loop() {
  static unsigned long maxLoopDuration = 0;
  const unsigned long loopStartTime = millis();
  static unsigned long lastMemPrint = 0;

  gpio.update();

  ReaderClock::service();
  // NTP同步状态机（在主线程中执行，避免WiFi驱动问题）
  static unsigned long ntpStartTime = 0;
  static int ntpCredentialIndex = 0;
  switch (ntpSyncState) {
    case NtpSyncState::PENDING: {
      if (millis() - scheduledAt < 10000) break;
      if (WiFi.getMode() != WIFI_OFF) {
        ntpSyncState = NtpSyncState::IDLE;
        break;
      }
      // 检查内存
      const uint32_t freeHeap = ESP.getFreeHeap();
      if (freeHeap < 100000) {  // 提高到100KB
        Serial.printf("[%lu] [NTP] Insufficient memory (%lu bytes), aborting\n", millis(), freeHeap);
        ntpSyncState = NtpSyncState::IDLE;
        break;
      }
      
      // 加载WiFi凭据
      WIFI_STORE.loadFromFile();
      const auto& credentials = WIFI_STORE.getCredentials();
      
      if (credentials.empty()) {
        Serial.printf("[%lu] [NTP] No WiFi credentials, aborting\n", millis());
        ntpSyncState = NtpSyncState::IDLE;
        break;
      }
      
      Serial.printf("[%lu] [NTP] Starting NTP sync in main thread\n", millis());
      WiFi.mode(WIFI_STA);
      ntpCredentialIndex = 0;
      WiFi.begin(credentials[0].ssid.c_str(), credentials[0].password.c_str());
      ntpStartTime = millis();

      ntpSyncState = NtpSyncState::CONNECTING;
      break;
    }
    
    case NtpSyncState::CONNECTING: {
      const auto& credentials = WIFI_STORE.getCredentials();
      
      // 如果正在连接，检查状态
      if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[%lu] [NTP] WiFi connected: %s\n", millis(), WiFi.localIP().toString().c_str());
        ReaderClock::startNtp();

        ntpStartTime = millis();
        ntpSyncState = NtpSyncState::SYNCING;
        break;
      }
      
      // 检查是否超时（8秒）
      if (millis() - ntpStartTime > 8000) {
        // 尝试下一个凭据
        ntpCredentialIndex++;
        if (ntpCredentialIndex >= std::min((int)credentials.size(), 3)) {
          Serial.printf("[%lu] [NTP] All WiFi credentials failed\n", millis());
          ntpSyncState = NtpSyncState::CLEANING_UP;
          break;
        }
        
        // 连接下一个WiFi
        Serial.printf("[%lu] [NTP] Trying WiFi [%d]: %s\n", millis(), ntpCredentialIndex + 1, 
                      credentials[ntpCredentialIndex].ssid.c_str());
        WiFi.disconnect(false);
        WiFi.begin(credentials[ntpCredentialIndex].ssid.c_str(), credentials[ntpCredentialIndex].password.c_str());
        ntpStartTime = millis();
        break;
      }
      break;
    }
    
    case NtpSyncState::SYNCING: {
      // 检查NTP是否同步完成
      if (ReaderClock::synced()) {
        struct tm timeinfo;
        time_t now = time(nullptr);
        localtime_r(&now, &timeinfo);
        Serial.printf("[%lu] [NTP] Time synced: %04d-%02d-%02d %02d:%02d:%02d\n",
                      millis(), timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                      timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        esp_sntp_stop();
        ntpSyncState = NtpSyncState::CLEANING_UP;
        break;
      }
      
      // 检查是否超时（5秒）
      if (millis() - ntpStartTime > 5000) {
        Serial.printf("[%lu] [NTP] NTP sync timeout\n", millis());
        esp_sntp_stop();
        ntpSyncState = NtpSyncState::CLEANING_UP;
        break;
      }
      break;
    }
    
    case NtpSyncState::CLEANING_UP: {
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);

      Serial.printf("[%lu] [NTP] WiFi cleanup complete\n", millis());
      ntpSyncState = NtpSyncState::IDLE;

      break;
    }
    
    case NtpSyncState::IDLE:
    default:
      break;
  }

#ifdef CROSSPOINT_X3
  {
    // tiltScope: 0=仅阅读生效, 1=全局生效
    bool inReader = currentActivity && currentActivity->isReaderActivity();
    bool shouldRun = (SETTINGS.tiltScope == 1) || inReader;
    tiltDetector.setSuspended(!shouldRun);
    tiltDetector.update();
  }
#endif  // CROSSPOINT_X3

    // Check for Bluetooth inactivity timeouts and auto-reconnect
  try {
    BluetoothHIDManager::getInstance().updateActivity();
    BluetoothHIDManager::getInstance().checkAutoReconnect();
    
    // 蓝牙断开通知：在主线程中显示提示
    if (BluetoothHIDManager::getInstance().consumeDisconnectNotify()) {
      GUI.drawPopup(renderer, L(Str::kBluetoothDisconnected));
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    }
  } catch (...) {
    // Ignore errors in Bluetooth management
  }

  renderer.setFadingFix(SETTINGS.fadingFix);

  if (Serial && millis() - lastMemPrint >= 10000) {
    Serial.printf("[%lu] [MEM] Free: %d bytes, Total: %d bytes, Min Free: %d bytes\n", millis(), ESP.getFreeHeap(),
                  ESP.getHeapSize(), ESP.getMinFreeHeap());
    lastMemPrint = millis();
  }

  // Check for any user activity (button press or release) or active background work
  static unsigned long lastActivityTime = millis();
  // Check for physical button presses, virtual button presses, or activity prevention
  bool hasActivity = gpio.wasAnyPressed() || gpio.wasAnyReleased() ||
                     (currentActivity && currentActivity->preventAutoSleep());
  
  // Also check for recent BLE activity to prevent power sleep during BLE use
  try {
    const auto& btMgr = BluetoothHIDManager::getInstance();
    if (btMgr.isEnabled()) {
      // If BLE is enabled, check if there's been recent activity
      // We consider that activity if the manager has been tracking it
      // (This prevents the system from sleeping while using BLE controller)
      hasActivity = hasActivity || btMgr.hasRecentActivity();
    }
  } catch (...) {
    // Ignore BLE check errors
  }
  
  if (hasActivity) {
    lastActivityTime = millis();  // Reset inactivity timer
  }

  const unsigned long sleepTimeoutMs = SETTINGS.getSleepTimeoutMs();
  if (millis() - lastActivityTime >= sleepTimeoutMs) {
    Serial.printf("[%lu] [SLP] Auto-sleep triggered after %lu ms of inactivity\n", millis(), sleepTimeoutMs);
    enterDeepSleep();
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    return;
  }

  // 短按电源键功能处理
  if (gpio.wasReleased(HalGPIO::BTN_POWER)) {
    // 检查短按电源键的设置
    if (SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::FULL_REFRESH) {
      // 全刷功能：在阅读器中跳过（阅读器有自己的刷新管理，避免双重全刷）
      if (currentActivity && currentActivity->isReaderActivity()) {
        Serial.printf("[%lu] [PWR] Full refresh skipped (reader manages its own refresh)\n", millis());
      } else {
        Serial.printf("[%lu] [PWR] Full refresh triggered by power button\n", millis());
        renderer.displayBuffer(HalDisplay::FULL_REFRESH);
      }
    } else if (SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::CONFIRM) {
      // 确认功能：模拟确认键按下和释放
      // 通过注入按钮事件实现
      gpio.injectButtonPress(HalGPIO::BTN_CONFIRM);
    }
  }

  if (gpio.isPressed(HalGPIO::BTN_POWER) && gpio.getHeldTime() > SETTINGS.getPowerButtonDuration()) {
    enterDeepSleep();
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    return;
  }

  // Long press Back button (1.5s) → go home from any non-home page
  static bool longPressBackHomeFired = false;
  if (currentActivity && !currentActivity->isHomeActivity() &&
      mappedInputManager.isPressed(MappedInputManager::Button::Back) &&
      mappedInputManager.getHeldTime() >= 1500) {
    if (!longPressBackHomeFired) {
      longPressBackHomeFired = true;
      onGoHome();
      return;
    }
  } else if (!mappedInputManager.isPressed(MappedInputManager::Button::Back)) {
    longPressBackHomeFired = false;
  }

  const unsigned long activityStartTime = millis();
  if (currentActivity) {
    currentActivity->loop();
  }
  const unsigned long activityDuration = millis() - activityStartTime;

  // Process deferred activity deletion after loop() returns.
  // At this point we're safely outside any activity's call stack.
  if (deferredDeleteActivity) {
    delete deferredDeleteActivity;
    deferredDeleteActivity = nullptr;
  }

  const unsigned long loopDuration = millis() - loopStartTime;
  if (loopDuration > maxLoopDuration) {
    maxLoopDuration = loopDuration;
    if (maxLoopDuration > 50) {
      Serial.printf("[%lu] [LOOP] New max loop duration: %lu ms (activity: %lu ms)\n", millis(), maxLoopDuration,
                    activityDuration);
    }
  }

  // Add delay at the end of the loop to prevent tight spinning
  // When an activity requests skip loop delay (e.g., webserver running), use yield() for faster response
  // Otherwise, use longer delay to save power
  if (currentActivity && currentActivity->skipLoopDelay()) {
    yield();  // Give FreeRTOS a chance to run tasks, but return immediately
  } else {
    delay(10);  // Normal delay when no activity requires fast response
  }
}
