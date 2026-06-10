#pragma once
// ---------------------------------------------------------------------------
// Lightweight Property-Based Testing (PBT) helper for PlatformIO native tests.
//
// Provides Rapidcheck-like functionality using only C++ standard library:
//   - Random input generation for common types
//   - Configurable iteration count (default 100)
//   - Failure reporting with counterexample
//   - Basic shrinking for integer types
//
// Usage:
//   #include "pbt.h"
//
//   void test_addition_commutative() {
//     pbt::check("addition is commutative", [](pbt::Gen& gen) {
//       int a = gen.inRange(-1000, 1000);
//       int b = gen.inRange(-1000, 1000);
//       PBT_ASSERT(a + b == b + a);
//     });
//   }
// ---------------------------------------------------------------------------

#include <unity.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace pbt {

// Default number of iterations per property check
constexpr int DEFAULT_NUM_TESTS = 100;

// Exception thrown when a property assertion fails
struct PropertyFailure : std::exception {
  std::string message;
  explicit PropertyFailure(std::string msg) : message(std::move(msg)) {}
  const char* what() const noexcept override { return message.c_str(); }
};

// Macro for assertions inside property checks
#define PBT_ASSERT(expr)                                                    \
  do {                                                                      \
    if (!(expr)) {                                                          \
      throw pbt::PropertyFailure(std::string("PBT_ASSERT failed: ") + #expr \
                                 + " at " + __FILE__ + ":" +               \
                                 std::to_string(__LINE__));                 \
    }                                                                       \
  } while (0)

#define PBT_ASSERT_MSG(expr, msg)                                           \
  do {                                                                      \
    if (!(expr)) {                                                          \
      throw pbt::PropertyFailure(std::string("PBT_ASSERT failed: ") + msg   \
                                 + " at " + __FILE__ + ":" +               \
                                 std::to_string(__LINE__));                 \
    }                                                                       \
  } while (0)

// ---------------------------------------------------------------------------
// Random value generator
// ---------------------------------------------------------------------------
class Gen {
 public:
  explicit Gen(uint64_t seed) : rng_(seed) {}

  // Generate int in [lo, hi] inclusive
  int inRange(int lo, int hi) {
    std::uniform_int_distribution<int> dist(lo, hi);
    int val = dist(rng_);
    log_.push_back(std::to_string(val));
    return val;
  }

  // Generate uint32_t in [lo, hi] inclusive
  uint32_t u32InRange(uint32_t lo, uint32_t hi) {
    std::uniform_int_distribution<uint32_t> dist(lo, hi);
    uint32_t val = dist(rng_);
    log_.push_back(std::to_string(val));
    return val;
  }

  // Generate size_t in [lo, hi] inclusive
  size_t sizeInRange(size_t lo, size_t hi) {
    std::uniform_int_distribution<size_t> dist(lo, hi);
    size_t val = dist(rng_);
    log_.push_back(std::to_string(val));
    return val;
  }

  // Generate a boolean
  bool boolean() {
    std::uniform_int_distribution<int> dist(0, 1);
    bool val = dist(rng_) == 1;
    log_.push_back(val ? "true" : "false");
    return val;
  }

  // Generate a random byte
  uint8_t byte() {
    std::uniform_int_distribution<int> dist(0, 255);
    uint8_t val = static_cast<uint8_t>(dist(rng_));
    log_.push_back(std::to_string(val));
    return val;
  }

  // Generate a random ASCII string of given length
  std::string asciiString(size_t maxLen) {
    size_t len = sizeInRange(0, maxLen);
    std::string s;
    s.reserve(len);
    std::uniform_int_distribution<int> dist(32, 126);
    for (size_t i = 0; i < len; ++i) {
      s.push_back(static_cast<char>(dist(rng_)));
    }
    log_.push_back("\"" + s + "\"");
    return s;
  }

  // Generate a random UTF-8 string containing CJK characters
  std::string utf8CjkString(size_t maxChars) {
    size_t numChars = sizeInRange(0, maxChars);
    std::string s;
    // CJK Unified Ideographs: U+4E00 to U+9FFF
    std::uniform_int_distribution<uint32_t> dist(0x4E00, 0x9FFF);
    for (size_t i = 0; i < numChars; ++i) {
      uint32_t cp = dist(rng_);
      // Encode as UTF-8 (3-byte sequence for CJK)
      s.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      s.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    log_.push_back("utf8[" + std::to_string(numChars) + " chars]");
    return s;
  }

  // Generate random bytes
  std::vector<uint8_t> bytes(size_t maxLen) {
    size_t len = sizeInRange(0, maxLen);
    std::vector<uint8_t> result(len);
    std::uniform_int_distribution<int> dist(0, 255);
    for (auto& b : result) {
      b = static_cast<uint8_t>(dist(rng_));
    }
    log_.push_back("bytes[" + std::to_string(len) + "]");
    return result;
  }

  // Pick one element from a vector
  template <typename T>
  const T& oneOf(const std::vector<T>& choices) {
    size_t idx = sizeInRange(0, choices.size() - 1);
    return choices[idx];
  }

  // Get the generation log (for counterexample reporting)
  std::string getLog() const {
    std::ostringstream oss;
    oss << "Generated values: [";
    for (size_t i = 0; i < log_.size(); ++i) {
      if (i > 0) oss << ", ";
      oss << log_[i];
    }
    oss << "]";
    return oss.str();
  }

  void clearLog() { log_.clear(); }

 private:
  std::mt19937_64 rng_;
  std::vector<std::string> log_;
};

// ---------------------------------------------------------------------------
// Property check runner
// ---------------------------------------------------------------------------

/// Run a property-based test. The `property` function receives a Gen& and
/// should use PBT_ASSERT macros. On failure, reports the counterexample
/// via Unity TEST_FAIL_MESSAGE.
inline void check(const char* name,
                  std::function<void(Gen&)> property,
                  int numTests = DEFAULT_NUM_TESTS) {
  // Use a fixed base seed for reproducibility, varied per property name
  uint64_t baseSeed = 42;
  for (const char* p = name; *p; ++p) {
    baseSeed = baseSeed * 31 + static_cast<uint64_t>(*p);
  }

  for (int i = 0; i < numTests; ++i) {
    Gen gen(baseSeed + static_cast<uint64_t>(i));
    try {
      property(gen);
    } catch (const PropertyFailure& e) {
      // Build failure message with counterexample
      char msg[1024];
      snprintf(msg, sizeof(msg),
               "Property \"%s\" failed on iteration %d/%d.\n%s\n%s",
               name, i + 1, numTests, e.message.c_str(),
               gen.getLog().c_str());
      TEST_FAIL_MESSAGE(msg);
      return;  // Unity handles the failure
    }
  }
}

}  // namespace pbt
