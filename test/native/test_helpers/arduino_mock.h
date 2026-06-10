#pragma once
// ---------------------------------------------------------------------------
// Arduino mock stubs for PlatformIO native desktop test environment.
//
// Provides minimal no-op implementations of Arduino APIs used by the
// project's platform-independent library code (Serial, millis, etc.)
// so that pure-logic functions can be compiled and tested on desktop.
// ---------------------------------------------------------------------------

#ifdef NATIVE_TEST_ENV

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// ---- millis / delay -------------------------------------------------------

inline unsigned long millis() { return 0; }
inline void delay(unsigned long /*ms*/) {}

// ---- Serial mock ----------------------------------------------------------

class MockSerial {
 public:
  void begin(unsigned long /*baud*/) {}

  void print(const char* /*s*/) {}
  void print(int /*v*/) {}
  void println(const char* /*s*/ = "") {}
  void println(int /*v*/) {}

  int printf(const char* /*fmt*/, ...) { return 0; }

  operator bool() const { return true; }
};

#ifndef Serial
inline MockSerial Serial;
#endif

// ---- vTaskDelay (FreeRTOS stub) -------------------------------------------

inline void vTaskDelay(int /*ticks*/) {}

// ---- Minimal FsFile stub --------------------------------------------------
// Only needed if test code transitively includes headers that reference FsFile.
// For actual file I/O in tests, use <fstream> instead.

#ifndef FSFILE_MOCK_DEFINED
#define FSFILE_MOCK_DEFINED

#include <fstream>

class FsFile {
 public:
  bool open(const char* /*path*/, int /*mode*/ = 0) { return false; }
  void close() {}
  int read(void* /*buf*/, size_t /*len*/) { return 0; }
  size_t write(const void* /*buf*/, size_t /*len*/) { return 0; }
  bool seek(uint64_t /*pos*/) { return false; }
  uint64_t size() { return 0; }
  operator bool() const { return false; }
};

// Common SdFat open mode constants
constexpr int FILE_READ = 0;
constexpr int FILE_WRITE = 1;

#endif  // FSFILE_MOCK_DEFINED

// ---- Minimal SDCardManager stub -------------------------------------------

class MockSDCardManager {
 public:
  bool exists(const char* /*path*/) { return false; }
  bool openFileForRead(const char* /*tag*/, const std::string& /*path*/, FsFile& /*file*/) {
    return false;
  }
  bool remove(const char* /*path*/) { return false; }
  bool removeDir(const char* /*path*/) { return false; }
  bool mkdir(const char* /*path*/) { return false; }
};

#ifndef SdMan
inline MockSDCardManager SdMan;
#endif

// ---- HardwareSerial.h compatibility ---------------------------------------
// Some source files include <HardwareSerial.h>; this satisfies the include.
#ifndef HardwareSerial_h
#define HardwareSerial_h
#endif

#endif  // NATIVE_TEST_ENV
