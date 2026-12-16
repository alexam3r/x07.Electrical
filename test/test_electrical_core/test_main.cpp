#include <unity.h>

#include "UptimeCounter.h"

using electrical::UptimeCounter;

void setUp(void) {}
void tearDown(void) {}

void test_uptime_initial_and_accumulation(void) {
    UptimeCounter counter;
    TEST_ASSERT_EQUAL_UINT64(0ULL, counter.totalMs());
    TEST_ASSERT_EQUAL_UINT64(0ULL, counter.seconds());
    counter.update(1000U);
    TEST_ASSERT_EQUAL_UINT64(0ULL, counter.totalMs());
    counter.update(3500U);
    TEST_ASSERT_EQUAL_UINT64(2500ULL, counter.totalMs());
    TEST_ASSERT_EQUAL_UINT64(2ULL, counter.seconds());
}

void test_uptime_handles_uint32_rollover_and_exceeds_32bit_ms(void) {
    UptimeCounter counter;
    counter.update(0xFFFFFF00U);
    counter.update(0x00000100U);  // +512 ms across wrap
    TEST_ASSERT_EQUAL_UINT64(512ULL, counter.totalMs());
    // Advance three 2^31 steps to exceed UINT32_MAX ms
    counter.update(0x80000100U);
    counter.update(0x00000100U);
    counter.update(0x80000100U);
    const uint64_t expectedMs = 512ULL + 3ULL * 0x80000000ULL;
    TEST_ASSERT_EQUAL_UINT64(expectedMs, counter.totalMs());
    TEST_ASSERT_EQUAL_UINT64(expectedMs / 1000ULL, counter.seconds());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_uptime_initial_and_accumulation);
    RUN_TEST(test_uptime_handles_uint32_rollover_and_exceeds_32bit_ms);
    return UNITY_END();
}
