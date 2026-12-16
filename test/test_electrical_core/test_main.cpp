#include <cstring>
#include <unity.h>

#include "UptimeCounter.h"
#include "PulseMeter.h"
#include "DoorDebouncer.h"
#include "StatusLedController.h"
#include "MeterStorageCodec.h"

using electrical::DoorDebouncer;
using electrical::MeterPersistData;
using electrical::MeterStorageCodec;
using electrical::PulseMeter;
using electrical::StatusLedController;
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

void test_door_debouncer_filters_glitches_and_reports_open_close(void) {
    DoorDebouncer d(50U);
    d.reset(false, 1000ULL);
    TEST_ASSERT_FALSE(d.isOpen());
    TEST_ASSERT_EQUAL_STRING("CLOSE", d.stateText());
    // Glitch < 50 ms ignored
    TEST_ASSERT_FALSE(d.update(true, 1010ULL));
    TEST_ASSERT_FALSE(d.update(true, 1059ULL));
    TEST_ASSERT_FALSE(d.update(false, 1059ULL));
    TEST_ASSERT_FALSE(d.isOpen());
    // Stable >= 50 ms transitions once
    TEST_ASSERT_FALSE(d.update(true, 1100ULL));
    TEST_ASSERT_TRUE(d.update(true, 1150ULL));
    TEST_ASSERT_TRUE(d.isOpen());
    TEST_ASSERT_EQUAL_STRING("OPEN", d.stateText());
    TEST_ASSERT_FALSE(d.update(true, 1200ULL));
}

void test_status_led_pulse_flash_and_offline_blink(void) {
    StatusLedController led(30U, 100U, 1000U);
    TEST_ASSERT_FALSE(led.update(true, 0ULL));
    // Pulse flash 30 ms while online
    led.triggerPulse(100ULL);
    TEST_ASSERT_TRUE(led.update(true, 100ULL));
    TEST_ASSERT_TRUE(led.update(true, 129ULL));
    TEST_ASSERT_FALSE(led.update(true, 130ULL));
    // Offline blink: 100 ms ON / 900 ms OFF
    TEST_ASSERT_TRUE(led.update(false, 1000ULL));
    TEST_ASSERT_TRUE(led.update(false, 1099ULL));
    TEST_ASSERT_FALSE(led.update(false, 1100ULL));
    TEST_ASSERT_FALSE(led.update(false, 1999ULL));
    TEST_ASSERT_TRUE(led.update(false, 2000ULL));
    // Back online immediately turns OFF
    TEST_ASSERT_FALSE(led.update(true, 2010ULL));
}

void test_storage_codec_roundtrip_and_wire_layout(void) {
    MeterPersistData in{107961280ULL, 0x0000000512345678ULL, 42U};
    uint8_t buf[MeterStorageCodec::RECORD_SIZE];
    MeterStorageCodec::encode(in, buf);
    // Magic 0x454C4331 little-endian
    TEST_ASSERT_EQUAL_HEX8(0x31, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x43, buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x4C, buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0x45, buf[3]);

    MeterPersistData out{};
    TEST_ASSERT_TRUE(MeterStorageCodec::decode(buf, sizeof(buf), out));
    TEST_ASSERT_EQUAL_UINT64(in.flat7Ticks, out.flat7Ticks);
    TEST_ASSERT_EQUAL_UINT64(in.flat8Ticks, out.flat8Ticks);
    TEST_ASSERT_EQUAL_UINT32(in.saveSeq, out.saveSeq);
}

void test_storage_codec_rejects_corruption_and_bad_headers(void) {
    MeterPersistData in{123ULL, 456ULL, 1U};
    uint8_t buf[MeterStorageCodec::RECORD_SIZE];
    MeterStorageCodec::encode(in, buf);
    MeterPersistData out{};

    // Wrong length or null
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(nullptr, sizeof(buf), out));
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(buf, sizeof(buf) - 1U, out));

    // Bit flip in payload
    uint8_t badPayload[MeterStorageCodec::RECORD_SIZE];
    std::memcpy(badPayload, buf, sizeof(buf));
    badPayload[10] ^= 0x01U;
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(badPayload, sizeof(badPayload), out));

    // Bit flip in CRC
    uint8_t badCrc[MeterStorageCodec::RECORD_SIZE];
    std::memcpy(badCrc, buf, sizeof(buf));
    badCrc[31] ^= 0x80U;
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(badCrc, sizeof(badCrc), out));

    // Unsupported version with recomputed CRC
    uint8_t badVer[MeterStorageCodec::RECORD_SIZE];
    std::memcpy(badVer, buf, sizeof(buf));
    badVer[4] = 2U;
    const uint32_t c = MeterStorageCodec::crc32(badVer, 28U);
    badVer[28] = static_cast<uint8_t>(c & 0xFFU);
    badVer[29] = static_cast<uint8_t>((c >> 8) & 0xFFU);
    badVer[30] = static_cast<uint8_t>((c >> 16) & 0xFFU);
    badVer[31] = static_cast<uint8_t>((c >> 24) & 0xFFU);
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(badVer, sizeof(badVer), out));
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
    RUN_TEST(test_door_debouncer_filters_glitches_and_reports_open_close);
    RUN_TEST(test_status_led_pulse_flash_and_offline_blink);
    RUN_TEST(test_storage_codec_roundtrip_and_wire_layout);
    RUN_TEST(test_storage_codec_rejects_corruption_and_bad_headers);
    return UNITY_END();
}
