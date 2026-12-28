#include "ReadingStatsStore.h"

#include <Arduino.h>
#include <SDCardManager.h>
#include <Serialization.h>

#include <ctime>
#include <algorithm>
#include <cstdio>
#include <cstring>

#include "I18n.h"

// 静态实例
ReadingStatsStore ReadingStatsStore::instance;

// ReadingStats 实现

bool ReadingStats::saveToFile() const {
  // 确保目录存在
  SdMan.mkdir("/.crosspoint");

  FsFile outputFile;
  if (!SdMan.openFileForWrite("RST", STATS_FILE, outputFile)) {
    return false;
  }

  // 写入总阅读时长
  serialization::writePod(outputFile, totalReadingTime);
  serialization::writePod(outputFile, dayKey);
  serialization::writePod(outputFile, todaySeconds);
  outputFile.close();
  return true;
}

bool ReadingStats::loadFromFile() {
  FsFile inputFile;
  if (!SdMan.openFileForRead("RST", STATS_FILE, inputFile)) {
    // 文件不存在，使用默认值
    totalReadingTime = 0;
    return false;
  }

  // 读取总阅读时长
  serialization::readPod(inputFile, totalReadingTime);
  // Older files contain just the lifetime total.
  if (inputFile.size() >= 3 * sizeof(int)) {
    serialization::readPod(inputFile, dayKey);
    serialization::readPod(inputFile, todaySeconds);
  }
  inputFile.close();
  return true;
}

static int localDay(tm& local) {
  const time_t now = time(nullptr);
  if (!localtime_r(&now, &local) || local.tm_year < 120) return 0;
  return (1900 + local.tm_year) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday;
}

int ReadingStats::today() const {
  tm local{};
  const int day = localDay(local);
  return !day ? -1 : day == dayKey ? todaySeconds : 0;
}

void ReadingStats::startSession() {
  sessionStartTime = millis();
  sessionReadingTime = 0;
}

void ReadingStats::endSession() {
  if (sessionStartTime > 0) {
    unsigned long currentTime = millis();
    // 计算本次阅读时长（秒），使用无符号减法避免溢出问题
    sessionReadingTime = (int)((currentTime - sessionStartTime) / 1000);
    totalReadingTime += sessionReadingTime;
    tm local{};
    const int day = localDay(local);
    if (day) {
      if (dayKey != day) todaySeconds = 0;
      dayKey = day;
      const int sinceMidnight = local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
      todaySeconds += std::min(sessionReadingTime, sinceMidnight);
    }
    sessionStartTime = 0;
  }
}

void ReadingStats::reset() {
  dayKey = todaySeconds = 0;
  totalReadingTime = 0;
  sessionReadingTime = 0;
  sessionStartTime = 0;
}

// ReadingStatsStore 实现

std::string ReadingStatsStore::formatReadingTime(int seconds) {
  if (seconds < 0) {
    seconds = 0;
  }
  
  int days = seconds / 86400;
  int hours = (seconds % 86400) / 3600;
  int minutes = (seconds % 3600) / 60;
  int secs = seconds % 60;
  
  char buffer[64];
  buffer[0] = '\0';
  
  if (days > 0) {
    snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "%d%s", days, L(Str::kDayUnit));
  }
  if (hours > 0) {
    snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "%d%s", hours, L(Str::kHourUnit));
  }
  if (minutes > 0) {
    snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "%d%s", minutes, L(Str::kMinuteUnit));
  }
  // 如果时长为0，显示"0分钟"
  if (days == 0 && hours == 0 && minutes == 0) {
    if (secs > 0) {
      snprintf(buffer + strlen(buffer), sizeof(buffer) - strlen(buffer), "%d%s", secs, L(Str::kSecondUnit));
    } else {
      strcpy(buffer, L(Str::kZeroMinutes));
    }
  }
  
  return std::string(buffer);
}
