#include "ReaderClock.h"
#include <Arduino.h>
#include <esp_sntp.h>
#include <atomic>
#ifdef CROSSPOINT_X3
#include "DS3231RTC.h"
#endif

namespace ReaderClock {
constexpr char timezoneRule[] = "CST6CDT,M3.2.0,M11.1.0";
static std::atomic<bool> received{false};
static std::atomic<bool> pending{false};

void applyTimezone() {
  setenv("TZ", timezoneRule, 1);
  tzset();
}

void startNtp() {
  esp_sntp_stop();
  received = false;
  sntp_set_time_sync_notification_cb([](timeval*) {
    pending = true;
    received = true;
  });
  configTzTime(timezoneRule, "pool.ntp.org", "time.cloudflare.com");
}

bool synced() { return received.load(); }

void service() {
  if (!pending.exchange(false)) return;
#ifdef CROSSPOINT_X3
  // I2C runs on the main loop, outside the lwIP callback.
  if (!DS3231RTC::syncRTCFromSystem()) Serial.println("[RTC] NTP write failed");
#endif
}
}
