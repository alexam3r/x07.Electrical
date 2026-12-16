# x07.Electrical Firmware Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Rewrite the `x07.Electrical` hallway dual electricity meter (2× Нева 103 1SO, `3200 imp/kW·h`) and door Hall sensor firmware from legacy NodeMCU Lua to tested, production-ready C++14 on PlatformIO for Wemos D1 mini (`ESP8266`) with MQTT, LittleFS CRC32 persistence, and `ArduinoOTA`.

**Architecture:** Platform-independent C++14 core library in `lib/electrical_core/src/` (7 pure modules without `<Arduino.h>`, 100% unit-tested via Unity on `env:native`) paired with a thin non-blocking ESP8266 hardware/network layer in `src/` (`StorageService`, `WifiService`, `MqttService`, `OtaService`, `main.cpp`). All counters use 64-bit monotonic ticks with exact integer kWh formatting, `ΔE/Δt` Watt calculation with smooth upper-bound decay, and atomic CRC32 LittleFS persistence.

**Tech Stack:** PlatformIO (`espressif8266`, `board = d1_mini`, `board_build.filesystem = littlefs`, Arduino framework), `knolleary/PubSubClient@^2.8`, `ArduinoOTA`, `LittleFS`, Unity test framework (`env:native`, `g++` C++14, `-DUNITY_SUPPORT_64`), `graphify`.

**Spec:** [docs/superpowers/specs/2026-12-16-electrical-firmware-design.md](../specs/2026-12-16-electrical-firmware-design.md)

## Global Constraints

- **Strictly read-only legacy/CAD assets:** Never edit, move, or delete files in `docs/legacy/`, `Altium/`, `box.STL`, `box.SLDPRT`, `Electric.crv3d`, `kwt.xlsx`.
- **Zero compiler warnings:** `-Wall -Wextra` clean on both `env:native` (`-std=c++14 -DUNITY_SUPPORT_64`) and `env:d1_mini`.
- **No blocking or heap churn in `loop()`:** Never call `delay()` or allocate Arduino `String` in `loop()` or services; use fixed `char[]` buffers and `snprintf` truncation checks (`written < 0 || static_cast<size_t>(written) >= capacity`).
- **No `%llu` / `PRIu64` in `snprintf`:** ESP8266 `newlib-nano` does not support 64-bit format specifiers; format `uint64_t` exclusively via `formatUint64()`.
- **Pin safety (5V external pull-ups/Schmitt inverter on PCB):** `GPIO13` (`D7`, `flat7`), `GPIO12` (`D6`, `flat8`), and `GPIO5` (`D1`, `door`) must be configured strictly as `INPUT` (never `INPUT_PULLUP`, never `OUTPUT`). `GPIO2` (`D4`, `LED_BUILTIN`, active-LOW) is initialized `OUTPUT` + `HIGH` (OFF) in `setup()`.
- **Secrets isolation:** Static `include/Secrets.h` strictly in `.gitignore`; commit only `include/Secrets.h.example`; guard `#include "Secrets.h"` with `#if !__has_include("Secrets.h")`. Never copy credentials from `docs/legacy/`.
- **Git commits:** Detailed Russian commit messages; never commit `include/Secrets.h` or `.pio/`.
- **Living docs & graph:** Maintain `AGENTS.md`, `README.md`, and update the `graphify` project graph after each logical iteration.

## Review Focus

1. **Non-NUL-terminated MQTT payloads with trailing buffer garbage** (`PubSubClient` shares a mutable buffer): `CommandRouter::route` must parse strictly by `length` and never read past `payload[length - 1]` — pinned in Task 5.
2. **Zero-length echo payloads after retained-command auto-clearing** (`""`, `retain=true` published to `flat7/energy/set`, `flat8/energy/set`, `sys/restart/set`): `CommandRouter::route` must return `CommandAction::None` for `length == 0` so clearing never re-triggers restart or zeroing — pinned in Task 5.
3. **Malformed, negative, or overflow `energy/set` payloads** (`"-1"`, `"1000000000"`, `"12."`, `".5"`, `"12.3.4"`, `" 12.3"`, `"12a"`): `CommandRouter::route` must return `CommandAction::Invalid` without mutating meter state — pinned in Task 5.
4. **Same-millisecond pulse drain (`dtMs == 0`) and first pulse after boot or calibration**: `PulseMeter` must never divide by zero and must never emit a bogus startup power spike — pinned in Task 2.
5. **64-bit values exceeding `UINT32_MAX` and undersized output buffers** (uptime > 49.7 days, large `totalTicks`, 1-byte-short `snprintf` buffers): `StatusFormatter` must format without `%llu` and return `false` cleanly on truncation — pinned in Task 5.

---

## File Map

- `platformio.ini` — 3 PlatformIO environments (`d1_mini` with `littlefs`, `d1_mini_ota`, `native`).
- `.gitignore` — excludes `.pio/`, `.vscode/`, `include/Secrets.h`, temporary build artifacts.
- `include/Config.h` — hardware pin constants, meter parameters (`3200 imp/kW·h`), timings, base topic `home/hall/electric`.
- `include/Secrets.h.example` — template credentials for Wi-Fi, MQTT, OTA.
- `lib/electrical_core/src/UptimeCounter.{h,cpp}` — 64-bit rollover-safe millisecond/second uptime tracker.
- `lib/electrical_core/src/PulseMeter.{h,cpp}` — monotonic tick counter, exact integer `milliKwh`, `ΔE/Δt` Watt power with smooth upper-bound decay and 120 s zero timeout.
- `lib/electrical_core/src/DoorDebouncer.{h,cpp}` — 50 ms Hall sensor debouncer (`LOW=CLOSE`, `HIGH=OPEN`).
- `lib/electrical_core/src/StatusLedController.{h,cpp}` — non-blocking 30 ms pulse flash + 100/900 ms offline blink state machine.
- `lib/electrical_core/src/MeterStorageCodec.{h,cpp}` — 32-byte little-endian binary codec with `magic=0x454C4331`, `version=1`, IEEE 802.3 CRC32.
- `lib/electrical_core/src/CommandRouter.{h,cpp}` — length-safe parser for `flat7/energy/set`, `flat8/energy/set`, `sys/restart/set`.
- `lib/electrical_core/src/StatusFormatter.{h,cpp}` — `formatUint64()`, `formatMilliKwh()`, `formatStatusJson()` with truncation guards.
- `test/test_electrical_core/test_main.cpp` — Unity native unit test suite covering all 7 core modules.
- `src/StorageService.{h,cpp}` — LittleFS mount + atomic `/meters.tmp` → `/meters.bin` persistence using `MeterStorageCodec`.
- `src/WifiService.{h,cpp}` — Wi-Fi STA auto-reconnect + `formatIp()` without `String`.
- `src/MqttService.{h,cpp}` — `PubSubClient` (512 B buffer), LWT, backoff `2..30 s`, channel/door/sys publishing, retained command auto-clear.
- `src/OtaService.{h,cpp}` — `ArduinoOTA` with safe `onStart`/`onError` callbacks.
- `src/main.cpp` — GPIO setup, `IRAM_ATTR` ISRs with `20 ms` blanking + wrap-safe disarm, non-blocking `loop()`.
- `AGENTS.md`, `README.md`, `graphify-out/` — project documentation and knowledge graph.

---

### Task 1: Project Scaffolding, Configuration Headers, and `UptimeCounter`

**Files:**
- Create: `platformio.ini`
- Create: `.gitignore`
- Create: `include/Config.h`
- Create: `include/Secrets.h.example`
- Create: `lib/electrical_core/src/UptimeCounter.h`
- Create: `lib/electrical_core/src/UptimeCounter.cpp`
- Create: `test/test_electrical_core/test_main.cpp`

**Interfaces:**
- Consumes: none.
- Produces:
  - `namespace config` in `include/Config.h`:
    - `PIN_FLAT7_PULSE = 13`, `PIN_FLAT8_PULSE = 12`, `PIN_DOOR_HALL = 5`, `PIN_STATUS_LED = 2`
    - `IMPULSES_PER_KWH = 3200U`, `PULSE_MIN_INTERVAL_US = 20000U`, `ISR_IDLE_DISARM_MS = 1000U`
    - `MIN_CHANNEL_PUBLISH_MS = 10000U`, `MAX_CHANNEL_PUBLISH_MS = 60000U`, `ZERO_POWER_TIMEOUT_MS = 120000U`
    - `DOOR_DEBOUNCE_MS = 50U`, `LED_PULSE_FLASH_MS = 30U`, `LED_OFFLINE_ON_MS = 100U`, `LED_OFFLINE_PERIOD_MS = 1000U`
    - `STORAGE_SAVE_INTERVAL_MS = 900000U`, `TELEMETRY_INTERVAL_MS = 60000U`, `RESTART_DELAY_MS = 200U`
    - `MQTT_BUFFER_SIZE = 512U`, `MQTT_KEEPALIVE_SEC = 60U`, `MQTT_SOCKET_TIMEOUT_SEC = 2U`
    - `MQTT_BASE_TOPIC = "home/hall/electric"`
  - `namespace electrical { class UptimeCounter { public: void update(uint32_t nowMs); uint64_t totalMs() const; uint64_t seconds() const; }; }`

- [ ] **Step 1: Create `platformio.ini`, `.gitignore`, `include/Config.h`, and `include/Secrets.h.example`**

  - `platformio.ini`: environments `d1_mini` (`platform = espressif8266`, `board = d1_mini`, `framework = arduino`, `board_build.filesystem = littlefs`, `monitor_speed = 115200`, `lib_deps = knolleary/PubSubClient@^2.8`, `build_flags = -Wall -Wextra`), `d1_mini_ota` (`extends = env:d1_mini`, `upload_protocol = espota`), and `native` (`platform = native`, `test_framework = unity`, `build_flags = -std=c++14 -DUNITY_SUPPORT_64 -Wall -Wextra`).
  - `.gitignore`: ignore `.pio/`, `.vscode/`, `include/Secrets.h`, `*.pyc`, `__pycache__/`.
  - `include/Config.h`: all constants listed in Produces.
  - `include/Secrets.h.example`: `namespace secrets` matching the handoff template (`WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_HOST`, `MQTT_PORT`, `MQTT_USER`, `MQTT_PASSWORD`, `OTA_HOSTNAME = "x07-electrical"`, `OTA_PASSWORD`).

- [ ] **Step 2: Write the failing tests for `UptimeCounter` in `test/test_electrical_core/test_main.cpp`**

```cpp
void test_uptime_initial_and_accumulation() {
    UptimeCounter counter;
    TEST_ASSERT_EQUAL_UINT64(0ULL, counter.totalMs());
    TEST_ASSERT_EQUAL_UINT64(0ULL, counter.seconds());
    counter.update(1000U);
    TEST_ASSERT_EQUAL_UINT64(0ULL, counter.totalMs());
    counter.update(3500U);
    TEST_ASSERT_EQUAL_UINT64(2500ULL, counter.totalMs());
    TEST_ASSERT_EQUAL_UINT64(2ULL, counter.seconds());
}

void test_uptime_handles_uint32_rollover_and_exceeds_32bit_ms() {
    UptimeCounter counter;
    counter.update(0xFFFFFF00U);
    counter.update(0x00000100U);  // +512 ms across wrap
    TEST_ASSERT_EQUAL_UINT64(512ULL, counter.totalMs());
    // Advance two full 2^31 steps to exceed UINT32_MAX ms
    counter.update(0x80000100U);
    counter.update(0x00000100U);
    counter.update(0x80000100U);
    TEST_ASSERT_EQUAL_UINT64(512ULL + 3ULL * 0x80000000ULL, counter.totalMs());
    TEST_ASSERT_EQUAL_UINT64((512ULL + 3ULL * 0x80000000ULL) / 1000ULL, counter.seconds());
}
```

- [ ] **Step 3: Run native tests to verify they fail**

  Run: `pio test -e native -v`
  Expected: FAIL (missing `UptimeCounter.h`).

- [ ] **Step 4: Implement `UptimeCounter` in `lib/electrical_core/src/UptimeCounter.{h,cpp}`**

  Track `bool initialized_ = false`, `uint32_t lastMs_ = 0`, `uint64_t totalMs_ = 0`. First `update(nowMs)` records `lastMs_ = nowMs`; subsequent calls add `static_cast<uint32_t>(nowMs - lastMs_)` to `totalMs_` and update `lastMs_`.

- [ ] **Step 5: Run native tests to verify they pass with 0 warnings**

  Run: `pio test -e native -v`
  Expected: PASS (2 tests passed, 0 compiler warnings).

- [ ] **Step 6: Commit**

  Commit `platformio.ini`, `.gitignore`, `include/Config.h`, `include/Secrets.h.example`, `lib/electrical_core/src/UptimeCounter.{h,cpp}`, `test/test_electrical_core/test_main.cpp` with a detailed Russian commit message.

---

### Task 2: `PulseMeter` (Lossless Tick Counter, Exact Energy, Smooth-Decay Power)

**Files:**
- Create: `lib/electrical_core/src/PulseMeter.h`
- Create: `lib/electrical_core/src/PulseMeter.cpp`
- Modify: `test/test_electrical_core/test_main.cpp`

**Interfaces:**
- Consumes: `uint64_t nowMs` timestamps from `UptimeCounter::totalMs()`.
- Produces:
  ```cpp
  namespace electrical {
  class PulseMeter {
  public:
      explicit PulseMeter(uint32_t impulsesPerKwh = 3200U,
                          uint32_t minPublishMs = 10000U,
                          uint32_t maxPublishMs = 60000U,
                          uint32_t zeroPowerTimeoutMs = 120000U);

      void initTicks(uint64_t totalTicks, uint64_t nowMs);
      void setEnergyMilliKwh(uint64_t milliKwh, uint64_t nowMs);
      void onPulses(uint32_t count, uint64_t nowMs);
      bool update(uint64_t nowMs);  // returns true when channel values should be published

      uint64_t totalTicks() const;
      uint64_t energyMilliKwh() const;
      uint32_t powerWatts() const;

      static uint64_t ticksToMilliKwh(uint64_t ticks, uint32_t impulsesPerKwh = 3200U);
      static uint64_t milliKwhToTicks(uint64_t milliKwh, uint32_t impulsesPerKwh = 3200U);
  };
  }
  ```

- [ ] **Step 1: Write the failing unit tests for `PulseMeter` in `test/test_electrical_core/test_main.cpp`**

```cpp
void test_pulse_meter_first_tick_sets_anchor_no_spike() {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.onPulses(1U, 50000ULL);
    TEST_ASSERT_EQUAL_UINT64(1ULL, m.totalTicks());
    TEST_ASSERT_EQUAL_UINT32(0U, m.powerWatts());
    TEST_ASSERT_FALSE(m.update(50000ULL));
}

void test_pulse_meter_exact_power_and_throttle() {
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

void test_pulse_meter_smooth_upper_bound_decay_and_zero_timeout() {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.onPulses(1U, 1000ULL);        // anchor
    m.onPulses(20U, 12250ULL);      // 20 ticks in 11250 ms => 2000 W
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

void test_pulse_meter_low_night_load_no_60s_sawtooth() {
    PulseMeter m;
    m.initTicks(0ULL, 0ULL);
    m.onPulses(1U, 1000ULL);        // anchor
    m.onPulses(1U, 76000ULL);       // 75000 ms => 15 W
    TEST_ASSERT_TRUE(m.update(76000ULL));
    TEST_ASSERT_EQUAL_UINT32(15U, m.powerWatts());

    // 60 s later (136000 ms): upper bound = 1125000 / 60000 = 18 W >= 15 W => stays 15 W, heartbeat publishes
    TEST_ASSERT_TRUE(m.update(136000ULL));
    TEST_ASSERT_EQUAL_UINT32(15U, m.powerWatts());
}

void test_pulse_meter_dial_sync_and_same_ms_guard() {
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
```

- [ ] **Step 2: Run native tests to verify they fail**

  Run: `pio test -e native -v`
  Expected: FAIL (missing `PulseMeter.h`).

- [ ] **Step 3: Implement `PulseMeter` in `lib/electrical_core/src/PulseMeter.{h,cpp}`**

  - Constant energy-per-pulse numerator: `uint64_t wattMsPerPulse = 3600000000ULL / impulsesPerKwh` (`1125000ULL` for `3200`).
  - `ticksToMilliKwh`: `(ticks * 1000ULL + impulsesPerKwh / 2ULL) / impulsesPerKwh`.
  - `milliKwhToTicks`: `(milliKwh * impulsesPerKwh + 500ULL) / 1000ULL`.
  - `onPulses(count, nowMs)`: if `count == 0` return; `totalTicks_ += count`; if `!hasAnchor_` set `hasAnchor_ = true; windowStartTickMs_ = nowMs; lastTickMs_ = nowMs; windowTicks_ = count - 1U;` else `windowTicks_ += count; lastTickMs_ = nowMs;`.
  - `update(nowMs)`:
    1. If `forcePublish_` (set by `setEnergyMilliKwh`): clear `forcePublish_`, set `lastPublishMs_ = nowMs`, return `true`.
    2. Compute `sincePublish = nowMs - lastPublishMs_`. If `sincePublish < minPublishMs_`, return `false`.
    3. If `windowTicks_ > 0`:
       - If `lastTickMs_ > windowStartTickMs_`: compute `dtMs = lastTickMs_ - windowStartTickMs_`, `powerW_ = static_cast<uint32_t>((windowTicks_ * wattMsPerPulse + dtMs / 2ULL) / dtMs)`, advance `windowStartTickMs_ = lastTickMs_`, `windowTicks_ = 0`, `lastPublishMs_ = nowMs`, return `true`.
       - Else (`dtMs == 0`, same-ms drain): fall through to heartbeat check without dividing by zero.
    4. Idle branch (`windowTicks_ == 0`):
       - Check decay if `hasAnchor_` and `nowMs > lastTickMs_`:
         - `elapsed = nowMs - lastTickMs_`.
         - If `elapsed >= zeroPowerTimeoutMs_`: if `powerW_ != 0`, set `powerW_ = 0; lastPublishMs_ = nowMs; return true;`.
         - Else `upperW = static_cast<uint32_t>(wattMsPerPulse / elapsed)`; if `powerW_ > upperW`, set `powerW_ = upperW; lastPublishMs_ = nowMs; return true;`.
       - Periodic heartbeat: if `sincePublish >= maxPublishMs_`, set `lastPublishMs_ = nowMs; return true;`.
    5. Otherwise return `false`.

- [ ] **Step 4: Run native tests to verify they pass with 0 warnings**

  Run: `pio test -e native -v`
  Expected: PASS (all Task 1 + Task 2 tests green, 0 warnings).

- [ ] **Step 5: Commit**

  Commit `PulseMeter.{h,cpp}` and `test_main.cpp` with a Russian commit message.

---

### Task 3: `DoorDebouncer` and `StatusLedController`

**Files:**
- Create: `lib/electrical_core/src/DoorDebouncer.h`
- Create: `lib/electrical_core/src/DoorDebouncer.cpp`
- Create: `lib/electrical_core/src/StatusLedController.h`
- Create: `lib/electrical_core/src/StatusLedController.cpp`
- Modify: `test/test_electrical_core/test_main.cpp`

**Interfaces:**
- Consumes: `uint64_t nowMs`.
- Produces:
  ```cpp
  namespace electrical {
  class DoorDebouncer {
  public:
      explicit DoorDebouncer(uint32_t debounceMs = 50U);
      void reset(bool rawHigh, uint64_t nowMs);
      bool update(bool rawHigh, uint64_t nowMs);  // true only on debounced state change
      bool isOpen() const;                         // HIGH => true ("OPEN"), LOW => false ("CLOSE")
      const char* stateText() const;               // "OPEN" or "CLOSE"
  };

  class StatusLedController {
  public:
      explicit StatusLedController(uint32_t pulseFlashMs = 30U,
                                   uint32_t offlineOnMs = 100U,
                                   uint32_t offlinePeriodMs = 1000U);
      void triggerPulse(uint64_t nowMs);
      bool update(bool online, uint64_t nowMs);  // returns logical LED ON state (true = lit)
      bool isOn() const;
  };
  }
  ```

- [ ] **Step 1: Write failing unit tests for `DoorDebouncer` and `StatusLedController` in `test/test_electrical_core/test_main.cpp`**

```cpp
void test_door_debouncer_filters_glitches_and_reports_open_close() {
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

void test_status_led_pulse_flash_and_offline_blink() {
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
```

- [ ] **Step 2: Run native tests to verify they fail**

  Run: `pio test -e native -v`
  Expected: FAIL (missing headers).

- [ ] **Step 3: Implement `DoorDebouncer` and `StatusLedController`**

  - `DoorDebouncer`: track `rawState_`, `stableState_`, `lastChangeMs_`; change `stableState_` only when `rawHigh != stableState_` has persisted for `nowMs - lastChangeMs_ >= debounceMs_`.
  - `StatusLedController`: track `pulseActive_`, `pulseStartMs_`, `offlineAnchorMs_`, `wasOnline_`, `isOn_`. When `pulseActive_` and `nowMs - pulseStartMs_ < pulseFlashMs_`, LED is ON; otherwise if `!online`, LED is ON during `((nowMs - offlineAnchorMs_) % offlinePeriodMs_) < offlineOnMs_`; otherwise OFF.

- [ ] **Step 4: Run native tests to verify they pass**

  Run: `pio test -e native -v`
  Expected: PASS (0 warnings).

- [ ] **Step 5: Commit**

  Commit `DoorDebouncer.{h,cpp}`, `StatusLedController.{h,cpp}`, and `test_main.cpp` with a Russian commit message.

---

### Task 4: `MeterStorageCodec` (32-Byte Little-Endian + IEEE 802.3 CRC32)

**Files:**
- Create: `lib/electrical_core/src/MeterStorageCodec.h`
- Create: `lib/electrical_core/src/MeterStorageCodec.cpp`
- Modify: `test/test_electrical_core/test_main.cpp`

**Interfaces:**
- Consumes: none.
- Produces:
  ```cpp
  namespace electrical {
  struct MeterPersistData {
      uint64_t flat7Ticks = 0ULL;
      uint64_t flat8Ticks = 0ULL;
      uint32_t saveSeq    = 0U;
  };

  class MeterStorageCodec {
  public:
      static constexpr size_t   RECORD_SIZE = 32U;
      static constexpr uint32_t MAGIC       = 0x454C4331U;  // "ELC1"
      static constexpr uint16_t VERSION     = 1U;

      static void encode(const MeterPersistData& data, uint8_t out[RECORD_SIZE]);
      static bool decode(const uint8_t* in, size_t len, MeterPersistData& out);
      static uint32_t crc32(const uint8_t* data, size_t len);
  };
  }
  ```

- [ ] **Step 1: Write failing unit tests for `MeterStorageCodec` in `test/test_electrical_core/test_main.cpp`**

```cpp
void test_storage_codec_roundtrip_and_wire_layout() {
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

void test_storage_codec_rejects_corruption_and_bad_headers() {
    MeterPersistData in{123ULL, 456ULL, 1U};
    uint8_t buf[MeterStorageCodec::RECORD_SIZE];
    MeterStorageCodec::encode(in, buf);
    MeterPersistData out{};

    // Wrong length or null
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(nullptr, sizeof(buf), out));
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(buf, sizeof(buf) - 1U, out));

    // Bit flip in payload
    uint8_t badPayload[MeterStorageCodec::RECORD_SIZE];
    memcpy(badPayload, buf, sizeof(buf));
    badPayload[10] ^= 0x01U;
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(badPayload, sizeof(badPayload), out));

    // Bit flip in CRC
    uint8_t badCrc[MeterStorageCodec::RECORD_SIZE];
    memcpy(badCrc, buf, sizeof(buf));
    badCrc[31] ^= 0x80U;
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(badCrc, sizeof(badCrc), out));

    // Unsupported version with recomputed CRC
    uint8_t badVer[MeterStorageCodec::RECORD_SIZE];
    memcpy(badVer, buf, sizeof(buf));
    badVer[4] = 2U;
    uint32_t c = MeterStorageCodec::crc32(badVer, 28U);
    badVer[28] = static_cast<uint8_t>(c & 0xFFU);
    badVer[29] = static_cast<uint8_t>((c >> 8) & 0xFFU);
    badVer[30] = static_cast<uint8_t>((c >> 16) & 0xFFU);
    badVer[31] = static_cast<uint8_t>((c >> 24) & 0xFFU);
    TEST_ASSERT_FALSE(MeterStorageCodec::decode(badVer, sizeof(badVer), out));
}
```

- [ ] **Step 2: Run native tests to verify they fail**

  Run: `pio test -e native -v`
  Expected: FAIL (missing `MeterStorageCodec.h`).

- [ ] **Step 3: Implement `MeterStorageCodec` in `lib/electrical_core/src/MeterStorageCodec.{h,cpp}`**

  Explicit little-endian helpers (`writeLe16/32/64`, `readLe16/32/64`) and standard reflected IEEE 802.3 CRC32 (polynomial `0xEDB88320U`, initial `0xFFFFFFFFU`, final XOR `0xFFFFFFFFU`). `decode()` validates `in != nullptr`, `len == RECORD_SIZE`, CRC32 over bytes `0..27`, `magic == MAGIC`, and `version == VERSION` before populating `out`.

- [ ] **Step 4: Run native tests to verify they pass**

  Run: `pio test -e native -v`
  Expected: PASS (0 warnings).

- [ ] **Step 5: Commit**

  Commit `MeterStorageCodec.{h,cpp}` and `test_main.cpp` with a Russian commit message.

---

### Task 5: `CommandRouter` and `StatusFormatter`

**Files:**
- Create: `lib/electrical_core/src/CommandRouter.h`
- Create: `lib/electrical_core/src/CommandRouter.cpp`
- Create: `lib/electrical_core/src/StatusFormatter.h`
- Create: `lib/electrical_core/src/StatusFormatter.cpp`
- Modify: `test/test_electrical_core/test_main.cpp`

**Interfaces:**
- Consumes: none.
- Produces:
  ```cpp
  namespace electrical {
  enum class CommandAction : uint8_t {
      None = 0,
      SetFlat7Energy,
      SetFlat8Energy,
      Restart,
      Invalid
  };

  struct CommandResult {
      CommandAction action     = CommandAction::None;
      uint64_t      milliKwh   = 0ULL;
  };

  class CommandRouter {
  public:
      explicit CommandRouter(const char* baseTopic);
      CommandResult route(const char* topic, const uint8_t* payload, size_t length) const;
      static bool parseMilliKwh(const uint8_t* payload, size_t length, uint64_t& outMilliKwh);
  };

  struct DeviceStatus {
      uint64_t    flat7Ticks;
      uint64_t    flat7MilliKwh;
      uint32_t    flat7PowerW;
      uint64_t    flat8Ticks;
      uint64_t    flat8MilliKwh;
      uint32_t    flat8PowerW;
      bool        doorOpen;
      uint64_t    uptimeSec;
      uint32_t    freeHeap;
      int32_t     rssi;
      const char* ip;
  };

  bool formatUint64(uint64_t value, char* buf, size_t capacity);
  bool formatMilliKwh(uint64_t milliKwh, char* buf, size_t capacity);
  bool formatStatusJson(const DeviceStatus& status, char* buf, size_t capacity);
  }
  ```

- [ ] **Step 1: Write failing unit tests for `CommandRouter` and `StatusFormatter` in `test/test_electrical_core/test_main.cpp`**

  Cover Review Focus #1, #2, #3, #5:
```cpp
void test_command_router_length_safe_and_empty_echo() {
    CommandRouter r("home/hall/electric");
    // Review Focus #1: non-NUL-terminated buffer with trailing garbage
    const uint8_t raw[] = {'3','3','7','3','7','.','9','9','9','9'};
    CommandResult res = r.route("home/hall/electric/flat7/energy/set", raw, 7U);
    TEST_ASSERT_EQUAL(CommandAction::SetFlat7Energy, res.action);
    TEST_ASSERT_EQUAL_UINT64(33737900ULL, res.milliKwh);

    // 4th fractional digit rounds up: "1.2346" -> 1235
    const uint8_t rnd[] = "1.2346";
    res = r.route("home/hall/electric/flat8/energy/set", rnd, 6U);
    TEST_ASSERT_EQUAL(CommandAction::SetFlat8Energy, res.action);
    TEST_ASSERT_EQUAL_UINT64(1235ULL, res.milliKwh);

    // Max allowed: 999999999.999
    const uint8_t maxv[] = "999999999.999";
    res = r.route("home/hall/electric/flat7/energy/set", maxv, 13U);
    TEST_ASSERT_EQUAL(CommandAction::SetFlat7Energy, res.action);
    TEST_ASSERT_EQUAL_UINT64(999999999999ULL, res.milliKwh);

    // Review Focus #2: empty retained-clear echoes return None
    TEST_ASSERT_EQUAL(CommandAction::None, r.route("home/hall/electric/flat7/energy/set", nullptr, 0U).action);
    TEST_ASSERT_EQUAL(CommandAction::None, r.route("home/hall/electric/flat8/energy/set", nullptr, 0U).action);
    TEST_ASSERT_EQUAL(CommandAction::None, r.route("home/hall/electric/sys/restart/set", nullptr, 0U).action);

    // Non-empty restart triggers Restart
    const uint8_t one[] = "1";
    TEST_ASSERT_EQUAL(CommandAction::Restart, r.route("home/hall/electric/sys/restart/set", one, 1U).action);
}

void test_command_router_rejects_malformed_energy_payloads() {
    CommandRouter r("home/hall/electric");
    // Review Focus #3
    const char* bad[] = {"-1", "1000000000", "999999999.9996", "12.", ".5", "12.3.4", "12a", " 12.3"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        CommandResult res = r.route("home/hall/electric/flat7/energy/set",
                                    reinterpret_cast<const uint8_t*>(bad[i]), strlen(bad[i]));
        TEST_ASSERT_EQUAL(CommandAction::Invalid, res.action);
    }
    TEST_ASSERT_EQUAL(CommandAction::Invalid,
                      r.route("home/hall/electric/flat7/energy/set", nullptr, 3U).action);
    // Unknown topic / wrong base topic
    const uint8_t ok[] = "10";
    TEST_ASSERT_EQUAL(CommandAction::None, r.route("other/base/flat7/energy/set", ok, 2U).action);
    TEST_ASSERT_EQUAL(CommandAction::None, r.route("home/hall/electric/unknown", ok, 2U).action);
}

void test_status_formatter_64bit_milli_kwh_and_json_truncation() {
    char buf[32];
    // Review Focus #5: 64-bit without %llu
    TEST_ASSERT_TRUE(formatUint64(0ULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("0", buf);
    TEST_ASSERT_TRUE(formatUint64(18446744073709551615ULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("18446744073709551615", buf);
    TEST_ASSERT_FALSE(formatUint64(18446744073709551615ULL, buf, 20U));

    TEST_ASSERT_TRUE(formatMilliKwh(0ULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("0.000", buf);
    TEST_ASSERT_TRUE(formatMilliKwh(5ULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("0.005", buf);
    TEST_ASSERT_TRUE(formatMilliKwh(33737900ULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("33737.900", buf);

    DeviceStatus st{107961280ULL, 33737900ULL, 1607U, 0ULL, 0ULL, 0U,
                    false, 5000000000ULL, 41232U, -58, "10.10.10.42"};
    char json[384];
    TEST_ASSERT_TRUE(formatStatusJson(st, json, sizeof(json)));
    TEST_ASSERT_EQUAL_STRING(
        "{\"flat7_ticks\":107961280,\"flat7_energy\":33737.900,\"flat7_power\":1607,"
        "\"flat8_ticks\":0,\"flat8_energy\":0.000,\"flat8_power\":0,"
        "\"door\":\"CLOSE\",\"uptime\":5000000000,\"heap\":41232,\"rssi\":-58,\"ip\":\"10.10.10.42\"}",
        json);
    // 1 byte too small -> false
    TEST_ASSERT_FALSE(formatStatusJson(st, json, strlen(json)));
}
```

- [ ] **Step 2: Run native tests to verify they fail**

  Run: `pio test -e native -v`
  Expected: FAIL (missing headers).

- [ ] **Step 3: Implement `CommandRouter` and `StatusFormatter`**

  - `CommandRouter::parseMilliKwh`: integer-only parser (`D+` or `D+.D+`), cap `whole <= 999999999ULL`, accumulate first 3 fractional digits, round on 4th digit (`>= '5'` increments `milliKwh`, reject if result exceeds `999999999999ULL`), reject trailing/leading non-digits.
  - `StatusFormatter`: `formatUint64` writes digits in reverse into stack buffer and reverses into `buf`; `formatMilliKwh` formats whole part with `formatUint64` + `.` + 3 zero-padded digits; `formatStatusJson` uses `formatUint64`/`formatMilliKwh` into fixed stack buffers, `PRIu32`/`PRId32` for 32-bit fields, and verifies `written >= 0 && static_cast<size_t>(written) < capacity`.

- [ ] **Step 4: Run native tests to verify all 7 core modules pass with 0 warnings**

  Run: `pio test -e native -v`
  Expected: PASS (all tests green, 0 warnings).

- [ ] **Step 5: Commit**

  Commit `CommandRouter.{h,cpp}`, `StatusFormatter.{h,cpp}`, and `test_main.cpp` with a Russian commit message.

---

### Task 6: ESP8266 Services (`StorageService`, `WifiService`, `MqttService`, `OtaService`) and `src/main.cpp`

**Files:**
- Create: `src/StorageService.h`
- Create: `src/StorageService.cpp`
- Create: `src/WifiService.h`
- Create: `src/WifiService.cpp`
- Create: `src/MqttService.h`
- Create: `src/MqttService.cpp`
- Create: `src/OtaService.h`
- Create: `src/OtaService.cpp`
- Create: `src/main.cpp`

**Interfaces:**
- Consumes: `include/Config.h`, `include/Secrets.h` (with `#if !__has_include("Secrets.h")` guard), and all 7 modules from `lib/electrical_core/src/`.
- Produces: complete flashable ESP8266 firmware (`env:d1_mini` and `env:d1_mini_ota`).

- [ ] **Step 1: Implement `StorageService.{h,cpp}`**

  - `bool begin()` mounts `LittleFS.begin()`.
  - `bool load(electrical::MeterPersistData& out)` tries `/meters.bin` then fallback `/meters.tmp`, reading exactly `32` bytes and validating with `MeterStorageCodec::decode()`.
  - `bool save(const electrical::MeterPersistData& data)` encodes 32 bytes with `MeterStorageCodec::encode()`, writes `/meters.tmp`, `flush()` + `close()`, and atomically `LittleFS.rename("/meters.tmp", "/meters.bin")`.

- [ ] **Step 2: Implement `WifiService.{h,cpp}`**

  - `void begin()`: `WiFi.mode(WIFI_STA)`, `WiFi.persistent(false)`, `WiFi.setAutoReconnect(true)`, `WiFi.hostname(secrets::OTA_HOSTNAME)`, `WiFi.begin(secrets::WIFI_SSID, secrets::WIFI_PASSWORD)`.
  - `bool isConnected() const`, `int32_t rssi() const`, `bool formatIp(char* buf, size_t capacity) const` (using `IPAddress` octets + `snprintf("%u.%u.%u.%u", ...)` without `String`).

- [ ] **Step 3: Implement `MqttService.{h,cpp}`**

  - Owns `WiFiClient`, `PubSubClient` (`setBufferSize(config::MQTT_BUFFER_SIZE)`, `setKeepAlive(config::MQTT_KEEPALIVE_SEC)`, `setSocketTimeout(config::MQTT_SOCKET_TIMEOUT_SEC)`), `electrical::CommandRouter(config::MQTT_BASE_TOPIC)`, and preformatted `char[64]` topic buffers built once in `begin()`.
  - Unique `clientId`: `snprintf(clientId_, sizeof(clientId_), "electrical-%06x", ESP.getChipId())`.
  - LWT: `<base>/availability` = `"offline"`, QoS `0`, `retain = true`.
  - Exponential reconnect backoff `2s -> 4s -> 8s -> 16s -> 30s` (reset on Wi-Fi recovery or successful connect).
  - On connect: publishes `availability = online` (`retain=true`), subscribes to `flat7/energy/set`, `flat8/energy/set`, `sys/restart/set`, invokes `onConnected` callback so `main.cpp` publishes current `flat7/*`, `flat8/*`, `door/state`, and initial `sys/{ip,heap,uptime,rssi}` (`includeStatusJson = false`).
  - Exposes `publishMeter(uint8_t channelIndex, uint64_t ticks, uint64_t milliKwh, uint32_t powerW)`, `publishDoor(bool open)`, `publishAvailability(bool online)`, `publishTelemetry(const electrical::DeviceStatus& status, bool includeStatusJson)`, `clearRetainedTopic(const char* topic)`.
  - In incoming callback: routes via `CommandRouter`; if action is `SetFlat7Energy`, `SetFlat8Energy`, or `Restart`, calls `clearRetainedTopic(topic)` (`publish(topic, "", true)`) and invokes command callback.

- [ ] **Step 4: Implement `OtaService.{h,cpp}`**

  - Starts `ArduinoOTA.begin()` once when `wifiConnected` first becomes true (`started_` flag); sets hostname (`secrets::OTA_HOSTNAME`) and password (`secrets::OTA_PASSWORD`).
  - `onStart`: calls user `onStartCb` (detach pulse interrupts, drain & save LittleFS, LED OFF, publish `availability = offline`).
  - `onError`: calls user `onErrorCb` (re-attach interrupts, publish `availability = online`, republish states).
  - `loop(bool wifiConnected)`: starts if needed, calls `ArduinoOTA.handle()`.

- [ ] **Step 5: Implement `src/main.cpp`**

  - `IRAM_ATTR` ISRs `isrFlat7()` and `isrFlat8()` with `20 ms` (`PULSE_MIN_INTERVAL_US`) blanking + volatile `armed` flag cleared in `loop()` after `1 s` idle (`ISR_IDLE_DISARM_MS`) so `micros()` 71.6-minute rollover cannot drop pulses.
  - `setup()`:
    1. `Serial.begin(115200)`.
    2. `pinMode(config::PIN_STATUS_LED, OUTPUT); digitalWrite(config::PIN_STATUS_LED, HIGH);` (OFF).
    3. `pinMode(config::PIN_FLAT7_PULSE, INPUT); pinMode(config::PIN_FLAT8_PULSE, INPUT); pinMode(config::PIN_DOOR_HALL, INPUT);` (strictly `INPUT`).
    4. Initialize `UptimeCounter`, `DoorDebouncer::reset(digitalRead(config::PIN_DOOR_HALL) == HIGH, nowMs)`.
    5. Mount `StorageService`, load persisted `flat7Ticks`/`flat8Ticks`/`saveSeq` into `gFlat7` & `gFlat8`.
    6. `attachPulseInterrupts()` (`RISING` on `GPIO13`, `GPIO12`).
    7. Start `WifiService`, `OtaService`, `MqttService`.
  - Non-blocking `loop()`:
    - Update `UptimeCounter`, drain `pendingPulses` atomically under `noInterrupts()/interrupts()`, feed `gFlat7`/`gFlat8` and `gLed.triggerPulse(nowMs)`.
    - Update `gFlat7`/`gFlat8` → publish on ready; update `gDoor` → publish immediately on change.
    - Update `gWifi`, `gOta`, `gMqtt`; update `gLed` (`digitalWrite(PIN_STATUS_LED, on ? LOW : HIGH)`).
    - Every `15 min` (`STORAGE_SAVE_INTERVAL_MS`): save to LittleFS only if ticks changed since last save.
    - Every `60 s` (`TELEMETRY_INTERVAL_MS`): publish `sys/{ip,heap,uptime,rssi}` + `sys/status` JSON.
    - Deferred restart: when `gRestartPending` and `nowMs - gRestartStartMs >= 200`, call `ESP.restart()`.

- [ ] **Step 6: Verify native tests and full ESP8266 firmware compilation (0 warnings)**

  - Run `pio test -e native -v` → PASS.
  - For ESP8266 build verification: if `include/Secrets.h` is not present locally, temporarily copy `include/Secrets.h.example` to `include/Secrets.h`, run `pio run -e d1_mini`, verify `0` warnings and healthy RAM/Flash usage, and immediately delete the temporary `include/Secrets.h` (confirming `git status` is clean of secrets).

- [ ] **Step 7: Commit**

  Commit `src/*.{h,cpp}` with a detailed Russian commit message including `pio test` and `pio run` results.

---

### Task 7: Documentation (`AGENTS.md`, `README.md`) and Project Knowledge Graph (`graphify`)

**Files:**
- Create: `AGENTS.md`
- Create: `README.md`
- Create/Update: `graphify-out/` (generated by `graphify`)

**Interfaces:**
- Consumes: verified pinout, MQTT protocol, build/OTA/test commands, and completed codebase from Tasks 1–6.
- Produces: living developer/agent guide (`AGENTS.md`), GitHub overview (`README.md`), and persistent project knowledge graph (`graphify-out/`).

- [ ] **Step 1: Write `AGENTS.md`**

  Document: architecture (`lib/electrical_core/` + `src/`), verified pinout table (including Altium PCB connector swap note and 5V `INPUT`-only rule), complete MQTT topic table + `sys/status` JSON format, LittleFS persistence format & wear-protection rules, build/test/USB/OTA commands on Ubuntu (`~/.platformio/penv/bin/pio`, `dialout`, `brltty`, `PLATFORMIO_UPLOAD_FLAGS`), Git rules (Russian commits, no `Secrets.h`/`.pio/`), read-only rules (`docs/legacy/`, `Altium/`, CAD, server), and `graphify` update workflow.

- [ ] **Step 2: Write `README.md`**

  Concise project overview for GitHub: device purpose, hardware (Wemos D1 mini + 2× Нева 103 1SO + Hall sensor), quick start (`Secrets.h.example` → `Secrets.h`, `pio test -e native`, `pio run -e d1_mini -t upload`, OTA upload), MQTT topic reference, and Home Assistant / Zabbix integration notes.

- [ ] **Step 3: Build the `graphify` project knowledge graph**

  Run the `graphify` skill pipeline over the repository (excluding `.pio/`, `docs/legacy/` or indexing project sources cleanly) so `graphify-out/graph.json` and `graphify-out/GRAPH_REPORT.md` are created and verified.

- [ ] **Step 4: Run final verification (`pio test -e native -v` + `git status`) and commit**

  Verify all unit tests pass, `include/Secrets.h` is not tracked, and commit `AGENTS.md`, `README.md` (and `graphify-out/` if tracked, or verify `.gitignore` policy) with a detailed Russian commit message.
