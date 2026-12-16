#include <Arduino.h>
#include <cinttypes>
#include <cstdint>

#include "CommandRouter.h"
#include "Config.h"
#include "DoorDebouncer.h"
#include "MeterStorageCodec.h"
#include "MqttService.h"
#include "OtaService.h"
#include "PulseMeter.h"
#include "StatusFormatter.h"
#include "StatusLedController.h"
#include "StorageService.h"
#include "UptimeCounter.h"
#include "WifiService.h"

namespace {

struct IsrPulseChannel {
    volatile uint32_t pending        = 0U;
    volatile uint32_t lastAcceptedUs = 0U;
    volatile bool     blankingArmed  = false;
};

IsrPulseChannel gIsrFlat7;
IsrPulseChannel gIsrFlat8;

static inline void IRAM_ATTR recordPulseIsr(IsrPulseChannel& ch) {
    const uint32_t nowUs = micros();
    if (ch.blankingArmed &&
        static_cast<uint32_t>(nowUs - ch.lastAcceptedUs) < config::PULSE_MIN_INTERVAL_US) {
        return;
    }
    ch.lastAcceptedUs = nowUs;
    ch.blankingArmed  = true;
    ++ch.pending;
}

void IRAM_ATTR isrFlat7() {
    recordPulseIsr(gIsrFlat7);
}

void IRAM_ATTR isrFlat8() {
    recordPulseIsr(gIsrFlat8);
}

electrical::UptimeCounter       gUptime;
electrical::PulseMeter          gFlat7(config::IMPULSES_PER_KWH,
                                       config::MIN_CHANNEL_PUBLISH_MS,
                                       config::MAX_CHANNEL_PUBLISH_MS,
                                       config::ZERO_POWER_TIMEOUT_MS);
electrical::PulseMeter          gFlat8(config::IMPULSES_PER_KWH,
                                       config::MIN_CHANNEL_PUBLISH_MS,
                                       config::MAX_CHANNEL_PUBLISH_MS,
                                       config::ZERO_POWER_TIMEOUT_MS);
electrical::DoorDebouncer       gDoor(config::DOOR_DEBOUNCE_MS);
electrical::StatusLedController gLed(config::LED_PULSE_FLASH_MS,
                                     config::LED_OFFLINE_ON_MS,
                                     config::LED_OFFLINE_PERIOD_MS);

StorageService gStorage;
WifiService    gWifi;
MqttService    gMqtt;
OtaService     gOta;

uint64_t gSavedFlat7Ticks    = 0ULL;
uint64_t gSavedFlat8Ticks    = 0ULL;
uint32_t gSaveSeq            = 0U;
uint64_t gLastSaveCheckMs    = 0ULL;
uint64_t gLastTelemetryMs    = 0ULL;
uint64_t gLastPulseFlat7Ms   = 0ULL;
uint64_t gLastPulseFlat8Ms   = 0ULL;
bool     gRestartPending     = false;
uint64_t gRestartRequestedMs = 0ULL;
bool     gLastLedOutputOn    = false;

void attachPulseInterrupts() {
    attachInterrupt(digitalPinToInterrupt(config::PIN_FLAT7_PULSE), isrFlat7, RISING);
    attachInterrupt(digitalPinToInterrupt(config::PIN_FLAT8_PULSE), isrFlat8, RISING);
}

void detachPulseInterrupts() {
    detachInterrupt(digitalPinToInterrupt(config::PIN_FLAT7_PULSE));
    detachInterrupt(digitalPinToInterrupt(config::PIN_FLAT8_PULSE));
}

void setLedHardware(bool on) {
    // Wemos D1 mini LED_BUILTIN (GPIO2) is active-LOW.
    digitalWrite(config::PIN_STATUS_LED, on ? LOW : HIGH);
    gLastLedOutputOn = on;
}

void drainIsrPulses(uint64_t nowMs) {
    const bool idle7 = (nowMs >= gLastPulseFlat7Ms) &&
                       ((nowMs - gLastPulseFlat7Ms) >= config::ISR_IDLE_DISARM_MS);
    const bool idle8 = (nowMs >= gLastPulseFlat8Ms) &&
                       ((nowMs - gLastPulseFlat8Ms) >= config::ISR_IDLE_DISARM_MS);

    noInterrupts();
    const uint32_t p7 = gIsrFlat7.pending;
    gIsrFlat7.pending = 0U;
    if (p7 == 0U && idle7) {
        gIsrFlat7.blankingArmed = false;
    }

    const uint32_t p8 = gIsrFlat8.pending;
    gIsrFlat8.pending = 0U;
    if (p8 == 0U && idle8) {
        gIsrFlat8.blankingArmed = false;
    }
    interrupts();

    if (p7 > 0U) {
        gFlat7.onPulses(p7, nowMs);
        gLastPulseFlat7Ms = nowMs;
    }
    if (p8 > 0U) {
        gFlat8.onPulses(p8, nowMs);
        gLastPulseFlat8Ms = nowMs;
    }
    if (p7 > 0U || p8 > 0U) {
        gLed.triggerPulse(nowMs);
    }
}

void saveMetersIfDirty(uint64_t nowMs) {
    const uint64_t f7 = gFlat7.totalTicks();
    const uint64_t f8 = gFlat8.totalTicks();
    if (f7 == gSavedFlat7Ticks && f8 == gSavedFlat8Ticks) {
        return;
    }

    electrical::MeterPersistData data{};
    data.flat7Ticks = f7;
    data.flat8Ticks = f8;
    data.saveSeq    = gSaveSeq + 1U;

    if (gStorage.save(data)) {
        gSavedFlat7Ticks = f7;
        gSavedFlat8Ticks = f8;
        gSaveSeq         = data.saveSeq;
        gLastSaveCheckMs = nowMs;
        char b7[21];
        char b8[21];
        electrical::formatUint64(f7, b7, sizeof(b7));
        electrical::formatUint64(f8, b8, sizeof(b8));
        Serial.printf("[Storage] Saved seq=%" PRIu32 " flat7=%s flat8=%s\n", gSaveSeq, b7, b8);
    }
}

electrical::DeviceStatus buildStatus(char* ipBuf, size_t ipCap) {
    gWifi.formatIp(ipBuf, ipCap);
    electrical::DeviceStatus st{};
    st.flat7Ticks    = gFlat7.totalTicks();
    st.flat7MilliKwh = gFlat7.energyMilliKwh();
    st.flat7PowerW   = gFlat7.powerWatts();
    st.flat8Ticks    = gFlat8.totalTicks();
    st.flat8MilliKwh = gFlat8.energyMilliKwh();
    st.flat8PowerW   = gFlat8.powerWatts();
    st.doorOpen      = gDoor.isOpen();
    st.uptimeSec     = gUptime.seconds();
    st.freeHeap      = static_cast<uint32_t>(ESP.getFreeHeap());
    st.rssi          = gWifi.rssi();
    st.ip            = ipBuf;
    return st;
}

void publishAllStates(bool includeStatusJson) {
    gMqtt.publishMeter(7U, gFlat7.totalTicks(), gFlat7.energyMilliKwh(), gFlat7.powerWatts());
    gMqtt.publishMeter(8U, gFlat8.totalTicks(), gFlat8.energyMilliKwh(), gFlat8.powerWatts());
    gMqtt.publishDoor(gDoor.isOpen());

    char ipBuf[16];
    const electrical::DeviceStatus st = buildStatus(ipBuf, sizeof(ipBuf));
    gMqtt.publishTelemetry(st, includeStatusJson);
}

void onMqttConnected() {
    publishAllStates(false);
}

void onMqttCommand(const electrical::CommandResult& cmd) {
    gUptime.update(millis());
    const uint64_t nowMs = gUptime.totalMs();

    switch (cmd.action) {
        case electrical::CommandAction::SetFlat7Energy:
            drainIsrPulses(nowMs);
            gFlat7.setEnergyMilliKwh(cmd.milliKwh, nowMs);
            saveMetersIfDirty(nowMs);
            if (gFlat7.update(nowMs)) {
                gMqtt.publishMeter(7U, gFlat7.totalTicks(), gFlat7.energyMilliKwh(), gFlat7.powerWatts());
            }
            Serial.println(F("[CMD] Updated flat7 energy from MQTT"));
            break;

        case electrical::CommandAction::SetFlat8Energy:
            drainIsrPulses(nowMs);
            gFlat8.setEnergyMilliKwh(cmd.milliKwh, nowMs);
            saveMetersIfDirty(nowMs);
            if (gFlat8.update(nowMs)) {
                gMqtt.publishMeter(8U, gFlat8.totalTicks(), gFlat8.energyMilliKwh(), gFlat8.powerWatts());
            }
            Serial.println(F("[CMD] Updated flat8 energy from MQTT"));
            break;

        case electrical::CommandAction::Restart:
            Serial.println(F("[CMD] Restart requested via MQTT"));
            drainIsrPulses(nowMs);
            saveMetersIfDirty(nowMs);
            gMqtt.publishAvailability(false);
            gRestartPending     = true;
            gRestartRequestedMs = nowMs;
            break;

        case electrical::CommandAction::None:
        case electrical::CommandAction::Invalid:
            break;
    }
}

void onOtaStart(bool isFilesystemUpdate) {
    detachPulseInterrupts();
    setLedHardware(false);
    gUptime.update(millis());
    const uint64_t nowMs = gUptime.totalMs();
    drainIsrPulses(nowMs);
    saveMetersIfDirty(nowMs);
    if (isFilesystemUpdate) {
        gStorage.end();
    }
    gMqtt.publishAvailability(false);
}

void onOtaError() {
    gStorage.begin();
    attachPulseInterrupts();
    gMqtt.publishAvailability(true);
    publishAllStates(false);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.println();
    Serial.println(F("[Boot] x07.Electrical starting..."));

    // Safe GPIO initialization: LED OFF first, all sensor pins strictly INPUT.
    pinMode(config::PIN_STATUS_LED, OUTPUT);
    setLedHardware(false);
    pinMode(config::PIN_FLAT7_PULSE, INPUT);
    pinMode(config::PIN_FLAT8_PULSE, INPUT);
    pinMode(config::PIN_DOOR_HALL, INPUT);

    gUptime.update(millis());
    const uint64_t nowMs = gUptime.totalMs();

    // Initialize debouncer with current physical Hall sensor level (no spurious boot edge).
    gDoor.reset(digitalRead(config::PIN_DOOR_HALL) == HIGH, nowMs);

    // Mount LittleFS and restore persisted meter ticks.
    electrical::MeterPersistData persisted{};
    if (gStorage.begin() && gStorage.load(persisted)) {
        gSavedFlat7Ticks = persisted.flat7Ticks;
        gSavedFlat8Ticks = persisted.flat8Ticks;
        gSaveSeq         = persisted.saveSeq;
    }
    gFlat7.initTicks(gSavedFlat7Ticks, nowMs);
    gFlat8.initTicks(gSavedFlat8Ticks, nowMs);

    gLastSaveCheckMs  = nowMs;
    gLastTelemetryMs  = nowMs;
    gLastPulseFlat7Ms = nowMs;
    gLastPulseFlat8Ms = nowMs;

    attachPulseInterrupts();

    gWifi.begin();
    gOta.begin(onOtaStart, onOtaError);
    gMqtt.begin(onMqttConnected, onMqttCommand);
}

void loop() {
    const uint32_t rawMs = millis();
    gUptime.update(rawMs);
    const uint64_t nowMs = gUptime.totalMs();

    drainIsrPulses(nowMs);

    const bool wifiOk = gWifi.isConnected();
    gOta.loop(wifiOk);
    gMqtt.loop(wifiOk, nowMs);

    if (gRestartPending) {
        if ((nowMs - gRestartRequestedMs) >= config::RESTART_DELAY_MS) {
            saveMetersIfDirty(nowMs);
            ESP.restart();
        }
        return;
    }

    if (gFlat7.update(nowMs)) {
        gMqtt.publishMeter(7U, gFlat7.totalTicks(), gFlat7.energyMilliKwh(), gFlat7.powerWatts());
    }
    if (gFlat8.update(nowMs)) {
        gMqtt.publishMeter(8U, gFlat8.totalTicks(), gFlat8.energyMilliKwh(), gFlat8.powerWatts());
    }

    if (gDoor.update(digitalRead(config::PIN_DOOR_HALL) == HIGH, nowMs)) {
        gMqtt.publishDoor(gDoor.isOpen());
    }

    const bool online = wifiOk && gMqtt.isConnected();
    const bool ledOn  = gLed.update(online, nowMs);
    if (ledOn != gLastLedOutputOn) {
        setLedHardware(ledOn);
    }

    if ((nowMs - gLastSaveCheckMs) >= config::STORAGE_SAVE_INTERVAL_MS) {
        gLastSaveCheckMs = nowMs;
        saveMetersIfDirty(nowMs);
    }

    if ((nowMs - gLastTelemetryMs) >= config::TELEMETRY_INTERVAL_MS) {
        gLastTelemetryMs = nowMs;
        char ipBuf[16];
        const electrical::DeviceStatus st = buildStatus(ipBuf, sizeof(ipBuf));
        gMqtt.publishTelemetry(st, true);
    }
}
