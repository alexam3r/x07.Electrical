#pragma once

#include <cstdint>

namespace config {

// GPIO pins on Wemos D1 mini (ESP8266).
// IMPORTANT: PIN_FLAT7_PULSE, PIN_FLAT8_PULSE, and PIN_DOOR_HALL have external
// +5V pull-ups / 5V Schmitt-trigger inverter on PCB — ALWAYS keep as INPUT!
constexpr uint8_t PIN_FLAT7_PULSE = 13;  // D7 (GPIO13) — Flat 7 meter (RISING after SN74LVC2G14)
constexpr uint8_t PIN_FLAT8_PULSE = 12;  // D6 (GPIO12) — Flat 8 meter (RISING after SN74LVC2G14)
constexpr uint8_t PIN_DOOR_HALL   = 5;   // D1 (GPIO5)  — Door Hall sensor (LOW=CLOSE, HIGH=OPEN)
constexpr uint8_t PIN_STATUS_LED  = 2;   // D4 (GPIO2)  — Onboard LED_BUILTIN (active-LOW)

// Meter parameters (Нева 103 1SO: 3200 imp/kW·h)
constexpr uint32_t IMPULSES_PER_KWH      = 3200U;
constexpr uint32_t PULSE_MIN_INTERVAL_US = 20000U;  // 20 ms blanking (~56.25 kW max)
constexpr uint32_t ISR_IDLE_DISARM_MS    = 1000U;   // Disarm micros() blanking after 1 s idle

// Metering & publishing timings
constexpr uint32_t MIN_CHANNEL_PUBLISH_MS = 10000U;   // 10 s minimum per-channel publish interval
constexpr uint32_t MAX_CHANNEL_PUBLISH_MS = 60000U;   // 60 s heartbeat publish interval
constexpr uint32_t ZERO_POWER_TIMEOUT_MS  = 120000U;  // 120 s without pulses => 0 W

// Door Hall sensor & status LED timings
constexpr uint32_t DOOR_DEBOUNCE_MS      = 50U;
constexpr uint32_t LED_PULSE_FLASH_MS    = 30U;
constexpr uint32_t LED_OFFLINE_ON_MS     = 100U;
constexpr uint32_t LED_OFFLINE_PERIOD_MS = 1000U;

// Persistence, telemetry & restart timings
constexpr uint32_t STORAGE_SAVE_INTERVAL_MS = 900000U;  // 15 minutes (only when dirty)
constexpr uint32_t TELEMETRY_INTERVAL_MS    = 60000U;   // 60 s sys/* + sys/status JSON
constexpr uint32_t RESTART_DELAY_MS         = 200U;     // Non-blocking deferred restart

// MQTT parameters
constexpr uint16_t MQTT_BUFFER_SIZE        = 512U;
constexpr uint16_t MQTT_KEEPALIVE_SEC      = 60U;
constexpr uint16_t MQTT_SOCKET_TIMEOUT_SEC = 2U;
constexpr uint32_t MQTT_BACKOFF_MIN_MS     = 2000U;
constexpr uint32_t MQTT_BACKOFF_MAX_MS     = 30000U;
constexpr const char* MQTT_BASE_TOPIC      = "home/hall/electric";

}  // namespace config
