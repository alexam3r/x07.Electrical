#include <unity.h>

#include "UptimeCounter.h"
#include "PulseMeter.h"

using electrical::PulseMeter;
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

void test_pulse_meter_first_tick_sets_anchor_no_spike(void) {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.onPulses(1U, 50000ULL);
    TEST_ASSERT_EQUAL_UINT64(1ULL, m.totalTicks());
    TEST_ASSERT_EQUAL_UINT32(0U, m.powerWatts());
    TEST_ASSERT_FALSE(m.update(50000ULL));
}

void test_pulse_meter_exact_power_and_throttle(void) {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    // 700 ms per pulse => 1607 W (verified against kwt.xlsx)
    uint64_t t = 1000ULL;
    m.onPulses(1U, t);  // anchor
    for (int i = 0; i < 14; ++i) {
        t += 700ULL;
        m.onPulses(1U, t);
    }
    // t = 10800 ms, elapsed since lastPublishMs (0) >= 10000 ms
    TEST_ASSERT_FALSE(m.update(9999ULL));
    TEST_ASSERT_TRUE(m.update(10800ULL));
    TEST_ASSERT_EQUAL_UINT64(15ULL, m.totalTicks());
    TEST_ASSERT_EQUAL_UINT32(1607U, m.powerWatts());
    // 15 ticks / 3200 = 4.6875 Wh -> rounds to 5 mWh (0.005 kWh)
    TEST_ASSERT_EQUAL_UINT64(5ULL, m.energyMilliKwh());
}

void test_pulse_meter_smooth_upper_bound_decay_and_zero_timeout(void) {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.onPulses(1U, 1000ULL);    // anchor
    m.onPulses(20U, 12250ULL);  // 20 ticks in 11250 ms => 2000 W
    TEST_ASSERT_TRUE(m.update(12250ULL));
    TEST_ASSERT_EQUAL_UINT32(2000U, m.powerWatts());

    // Load turns OFF: 10 s later (22250 ms) upper bound = 1125000 / 10000 = 112 W
    TEST_ASSERT_TRUE(m.update(22250ULL));
    TEST_ASSERT_EQUAL_UINT32(112U, m.powerWatts());

    // 20 s since last tick (32250 ms): upper bound = 1125000 / 20000 = 56 W
    TEST_ASSERT_TRUE(m.update(32250ULL));
    TEST_ASSERT_EQUAL_UINT32(56U, m.powerWatts());

    // 120 s since last tick (132250 ms): forced zero
    TEST_ASSERT_TRUE(m.update(132250ULL));
    TEST_ASSERT_EQUAL_UINT32(0U, m.powerWatts());
}

void test_pulse_meter_low_night_load_no_60s_sawtooth(void) {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.onPulses(1U, 1000ULL);   // anchor
    m.onPulses(1U, 76000ULL);  // 75000 ms => 15 W
    TEST_ASSERT_TRUE(m.update(76000ULL));
    TEST_ASSERT_EQUAL_UINT32(15U, m.powerWatts());

    // 60 s later (136000 ms): upper bound = 1125000 / 60000 = 18 W >= 15 W => stays 15 W, heartbeat publishes
    TEST_ASSERT_TRUE(m.update(136000ULL));
    TEST_ASSERT_EQUAL_UINT32(15U, m.powerWatts());
}

void test_pulse_meter_dial_sync_and_same_ms_guard(void) {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.setEnergyMilliKwh(33737900ULL, 5000ULL);  // 33737.900 kWh
    TEST_ASSERT_EQUAL_UINT64(107961280ULL, m.totalTicks());
    TEST_ASSERT_EQUAL_UINT64(33737900ULL, m.energyMilliKwh());
    TEST_ASSERT_EQUAL_UINT32(0U, m.powerWatts());
    TEST_ASSERT_TRUE(m.update(5000ULL));  // immediate publish after dial sync

    // Review Focus #4: same-ms pulse drain must not divide by zero
    m.onPulses(1U, 6000ULL);
    m.onPulses(2U, 6000ULL);
    TEST_ASSERT_FALSE(m.update(16000ULL));
    TEST_ASSERT_EQUAL_UINT32(0U, m.powerWatts());
    TEST_ASSERT_EQUAL_UINT64(107961283ULL, m.totalTicks());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_uptime_initial_and_accumulation);
    RUN_TEST(test_uptime_handles_uint32_rollover_and_exceeds_32bit_ms);
    RUN_TEST(test_pulse_meter_first_tick_sets_anchor_no_spike);
    RUN_TEST(test_pulse_meter_exact_power_and_throttle);
    RUN_TEST(test_pulse_meter_smooth_upper_bound_decay_and_zero_timeout);
    RUN_TEST(test_pulse_meter_low_night_load_no_60s_sawtooth);
    RUN_TEST(test_pulse_meter_dial_sync_and_same_ms_guard);
    return UNITY_END();
}
