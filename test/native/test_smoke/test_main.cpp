// ---------------------------------------------------------------------------
// Smoke test for PlatformIO native test environment.
//
// Verifies that the native build toolchain, Unity test framework, and
// the lightweight property-based testing helper are correctly configured.
// ---------------------------------------------------------------------------

#include <unity.h>

#include <cstdint>
#include <string>
#include <vector>

// Local PBT helper
#include "../test_helpers/pbt.h"

// ---- Basic Unity tests ----------------------------------------------------

void test_native_env_compiles() {
  // If we get here, the native environment compiled successfully
  TEST_ASSERT_TRUE(true);
}

void test_stdcpp14_features() {
  // Verify C++14 features work (auto return type, generic lambdas, etc.)
  auto p = std::make_pair(1, 2);
  TEST_ASSERT_EQUAL(1, p.first);
  TEST_ASSERT_EQUAL(2, p.second);
}

void test_vector_operations() {
  std::vector<size_t> offsets = {0, 100, 200, 300};
  TEST_ASSERT_EQUAL(4, offsets.size());
  TEST_ASSERT_EQUAL(0, offsets[0]);
  TEST_ASSERT_EQUAL(300, offsets[3]);
}

void test_utf8_string_basics() {
  // Verify UTF-8 string handling works on native platform
  std::string chinese = "\xe7\xac\xac\xe4\xb8\x80\xe7\xab\xa0 \xe6\xb5\x8b\xe8\xaf\x95";
  // "第" is 3 bytes, "一" is 3, "章" is 3, space is 1, "测" is 3, "试" is 3 = 16
  TEST_ASSERT_EQUAL(16, chinese.size());
}

// ---- Property-based tests -------------------------------------------------

void test_pbt_addition_commutative() {
  pbt::check("addition is commutative", [](pbt::Gen& gen) {
    int a = gen.inRange(-10000, 10000);
    int b = gen.inRange(-10000, 10000);
    PBT_ASSERT(a + b == b + a);
  });
}

void test_pbt_string_generation() {
  pbt::check("generated strings have valid length", [](pbt::Gen& gen) {
    std::string s = gen.asciiString(50);
    PBT_ASSERT(s.size() <= 50);
  });
}

void test_pbt_utf8_cjk_generation() {
  pbt::check("CJK strings are valid 3-byte UTF-8", [](pbt::Gen& gen) {
    std::string s = gen.utf8CjkString(20);
    // Each CJK character is exactly 3 bytes in UTF-8
    PBT_ASSERT(s.size() % 3 == 0);
    // Verify each 3-byte sequence starts with 0xE0-0xEF
    for (size_t i = 0; i < s.size(); i += 3) {
      uint8_t b0 = static_cast<uint8_t>(s[i]);
      uint8_t b1 = static_cast<uint8_t>(s[i + 1]);
      uint8_t b2 = static_cast<uint8_t>(s[i + 2]);
      PBT_ASSERT(b0 >= 0xE0 && b0 <= 0xEF);
      PBT_ASSERT((b1 & 0xC0) == 0x80);
      PBT_ASSERT((b2 & 0xC0) == 0x80);
    }
  });
}

// ---- Test runner ----------------------------------------------------------

void setUp() {}
void tearDown() {}

int main(int /*argc*/, char** /*argv*/) {
  UNITY_BEGIN();

  RUN_TEST(test_native_env_compiles);
  RUN_TEST(test_stdcpp14_features);
  RUN_TEST(test_vector_operations);
  RUN_TEST(test_utf8_string_basics);
  RUN_TEST(test_pbt_addition_commutative);
  RUN_TEST(test_pbt_string_generation);
  RUN_TEST(test_pbt_utf8_cjk_generation);

  return UNITY_END();
}
