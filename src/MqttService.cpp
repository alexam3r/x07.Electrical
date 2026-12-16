#include "MqttService.h"

#include <Arduino.h>
#include <cinttypes>
#include <cstdio>

#include "Config.h"

#if !__has_include("Secrets.h")
#error "Copy include/Secrets.h.example to include/Secrets.h and fill in your credentials"
#endif
#include "Secrets.h"

MqttService* MqttService::instance_ = nullptr;

MqttService::MqttService()
    : client_(wifiClient_),
      router_(config::MQTT_BASE_TOPIC),
      backoffMs_(config::MQTT_BACKOFF_MIN_MS) {
    clientId_[0]            = '\0';
    topicAvailability_[0]   = '\0';
    topicDoorState_[0]      = '\0';
    topicFlat7Ticks_[0]     = '\0';
    topicFlat7Energy_[0]    = '\0';
    topicFlat7Power_[0]     = '\0';
    topicFlat7EnergySet_[0] = '\0';
    topicFlat8Ticks_[0]     = '\0';
    topicFlat8Energy_[0]    = '\0';
    topicFlat8Power_[0]     = '\0';
    topicFlat8EnergySet_[0] = '\0';
    topicSysIp_[0]          = '\0';
    topicSysHeap_[0]        = '\0';
    topicSysUptime_[0]      = '\0';
    topicSysRssi_[0]        = '\0';
    topicSysStatus_[0]      = '\0';
    topicSysRestartSet_[0]  = '\0';
}

void MqttService::buildTopics() {
    const char* base = config::MQTT_BASE_TOPIC;
    std::snprintf(clientId_, sizeof(clientId_), "electrical-%06" PRIx32,
                  static_cast<uint32_t>(ESP.getChipId() & 0xFFFFFFU));

    std::snprintf(topicAvailability_, sizeof(topicAvailability_), "%s/availability", base);
    std::snprintf(topicDoorState_, sizeof(topicDoorState_), "%s/door/state", base);

    std::snprintf(topicFlat7Ticks_, sizeof(topicFlat7Ticks_), "%s/flat7/ticks", base);
    std::snprintf(topicFlat7Energy_, sizeof(topicFlat7Energy_), "%s/flat7/energy", base);
    std::snprintf(topicFlat7Power_, sizeof(topicFlat7Power_), "%s/flat7/power", base);
    std::snprintf(topicFlat7EnergySet_, sizeof(topicFlat7EnergySet_), "%s/flat7/energy/set", base);

    std::snprintf(topicFlat8Ticks_, sizeof(topicFlat8Ticks_), "%s/flat8/ticks", base);
    std::snprintf(topicFlat8Energy_, sizeof(topicFlat8Energy_), "%s/flat8/energy", base);
    std::snprintf(topicFlat8Power_, sizeof(topicFlat8Power_), "%s/flat8/power", base);
    std::snprintf(topicFlat8EnergySet_, sizeof(topicFlat8EnergySet_), "%s/flat8/energy/set", base);

    std::snprintf(topicSysIp_, sizeof(topicSysIp_), "%s/sys/ip", base);
    std::snprintf(topicSysHeap_, sizeof(topicSysHeap_), "%s/sys/heap", base);
    std::snprintf(topicSysUptime_, sizeof(topicSysUptime_), "%s/sys/uptime", base);
    std::snprintf(topicSysRssi_, sizeof(topicSysRssi_), "%s/sys/rssi", base);
    std::snprintf(topicSysStatus_, sizeof(topicSysStatus_), "%s/sys/status", base);
    std::snprintf(topicSysRestartSet_, sizeof(topicSysRestartSet_), "%s/sys/restart/set", base);
}

void MqttService::begin(ConnectedCallback onConnected, CommandCallback onCommand) {
    instance_    = this;
    onConnected_ = onConnected;
    onCommand_   = onCommand;
    buildTopics();

    client_.setServer(secrets::MQTT_HOST, secrets::MQTT_PORT);
    client_.setBufferSize(config::MQTT_BUFFER_SIZE);
    client_.setKeepAlive(config::MQTT_KEEPALIVE_SEC);
    client_.setSocketTimeout(config::MQTT_SOCKET_TIMEOUT_SEC);
    client_.setCallback(staticCallback);
}

void MqttService::staticCallback(char* topic, uint8_t* payload, unsigned int length) {
    if (instance_ != nullptr) {
        instance_->handleMessage(topic, payload, length);
    }
}

const char* MqttService::commandTopicForAction(electrical::CommandAction action) const {
    switch (action) {
        case electrical::CommandAction::SetFlat7Energy:
            return topicFlat7EnergySet_;
        case electrical::CommandAction::SetFlat8Energy:
            return topicFlat8EnergySet_;
        case electrical::CommandAction::Restart:
            return topicSysRestartSet_;
        case electrical::CommandAction::None:
        case electrical::CommandAction::Invalid:
            break;
    }
    return nullptr;
}

void MqttService::handleMessage(char* topic, uint8_t* payload, unsigned int length) {
    const electrical::CommandResult res = router_.route(topic, payload, static_cast<size_t>(length));
    if (res.action == electrical::CommandAction::None) {
        return;
    }

    if (res.action == electrical::CommandAction::Invalid) {
        Serial.printf("[MQTT] Invalid payload on %s (len=%u)\n", topic, length);
        return;
    }

    // Clear any accidentally retained command message on the broker using our
    // own static topic buffer (never alias PubSubClient's internal rx buffer!).
    clearRetainedTopic(commandTopicForAction(res.action));

    if (onCommand_ != nullptr) {
        onCommand_(res);
    }
}

void MqttService::clearRetainedTopic(const char* topic) {
    if (client_.connected() && topic != nullptr) {
        client_.publish(topic, "", true);
    }
}

void MqttService::publishTopic(const char* topic, const char* payload, bool retained) {
    if (!client_.connected() || topic == nullptr || payload == nullptr) {
        return;
    }
    client_.publish(topic, payload, retained);
}

void MqttService::attemptConnect(uint64_t nowMs) {
    Serial.printf("[MQTT] Connecting to %s:%u as %s...\n",
                  secrets::MQTT_HOST,
                  static_cast<unsigned>(secrets::MQTT_PORT),
                  clientId_);

    const bool ok = client_.connect(clientId_,
                                    secrets::MQTT_USER,
                                    secrets::MQTT_PASSWORD,
                                    topicAvailability_,
                                    0,
                                    true,
                                    "offline");
    if (ok) {
        Serial.println(F("[MQTT] Connected"));
        wasMqttConnected_ = true;
        backoffMs_        = config::MQTT_BACKOFF_MIN_MS;
        nextAttemptMs_    = nowMs;
        publishAvailability(true);
        client_.subscribe(topicFlat7EnergySet_);
        client_.subscribe(topicFlat8EnergySet_);
        client_.subscribe(topicSysRestartSet_);
        if (onConnected_ != nullptr) {
            onConnected_();
        }
    } else {
        Serial.printf("[MQTT] Connect failed (rc=%d), retry in %" PRIu32 " ms\n",
                      client_.state(),
                      backoffMs_);
        nextAttemptMs_ = nowMs + backoffMs_;
        if (backoffMs_ < config::MQTT_BACKOFF_MAX_MS) {
            backoffMs_ *= 2U;
            if (backoffMs_ > config::MQTT_BACKOFF_MAX_MS) {
                backoffMs_ = config::MQTT_BACKOFF_MAX_MS;
            }
        }
    }
}

void MqttService::loop(bool wifiConnected, uint64_t nowMs) {
    if (!wifiConnected) {
        wasWifiConnected_ = false;
        wasMqttConnected_ = false;
        return;
    }

    if (!wasWifiConnected_) {
        wasWifiConnected_ = true;
        wasMqttConnected_ = false;
        backoffMs_        = config::MQTT_BACKOFF_MIN_MS;
        nextAttemptMs_    = nowMs;
    }

    if (client_.connected()) {
        wasMqttConnected_ = true;
        client_.loop();
        return;
    }

    if (wasMqttConnected_) {
        wasMqttConnected_ = false;
        backoffMs_        = config::MQTT_BACKOFF_MIN_MS;
        nextAttemptMs_    = nowMs;
    }

    if (nowMs >= nextAttemptMs_) {
        attemptConnect(nowMs);
    }
}

bool MqttService::isConnected() {
    return client_.connected();
}

void MqttService::publishMeter(uint8_t flatNum,
                               uint64_t ticks,
                               uint64_t milliKwh,
                               uint32_t powerW) {
    if (!client_.connected()) {
        return;
    }

    const char* tTicks  = (flatNum == 7U) ? topicFlat7Ticks_ : topicFlat8Ticks_;
    const char* tEnergy = (flatNum == 7U) ? topicFlat7Energy_ : topicFlat8Energy_;
    const char* tPower  = (flatNum == 7U) ? topicFlat7Power_ : topicFlat8Power_;

    char ticksBuf[21];
    char energyBuf[25];
    char powerBuf[16];

    if (electrical::formatUint64(ticks, ticksBuf, sizeof(ticksBuf))) {
        publishTopic(tTicks, ticksBuf, true);
    }
    if (electrical::formatMilliKwh(milliKwh, energyBuf, sizeof(energyBuf))) {
        publishTopic(tEnergy, energyBuf, true);
    }
    const int n = std::snprintf(powerBuf, sizeof(powerBuf), "%" PRIu32, powerW);
    if (n >= 0 && static_cast<size_t>(n) < sizeof(powerBuf)) {
        publishTopic(tPower, powerBuf, true);
    }
}

void MqttService::publishDoor(bool open) {
    publishTopic(topicDoorState_, open ? "OPEN" : "CLOSE", true);
}

void MqttService::publishAvailability(bool online) {
    publishTopic(topicAvailability_, online ? "online" : "offline", true);
}

void MqttService::publishTelemetry(const electrical::DeviceStatus& status, bool includeStatusJson) {
    if (!client_.connected()) {
        return;
    }

    if (status.ip != nullptr) {
        publishTopic(topicSysIp_, status.ip, true);
    }

    char numBuf[24];
    int  n = std::snprintf(numBuf, sizeof(numBuf), "%" PRIu32, status.freeHeap);
    if (n >= 0 && static_cast<size_t>(n) < sizeof(numBuf)) {
        publishTopic(topicSysHeap_, numBuf, true);
    }

    if (electrical::formatUint64(status.uptimeSec, numBuf, sizeof(numBuf))) {
        publishTopic(topicSysUptime_, numBuf, true);
    }

    n = std::snprintf(numBuf, sizeof(numBuf), "%" PRId32, status.rssi);
    if (n >= 0 && static_cast<size_t>(n) < sizeof(numBuf)) {
        publishTopic(topicSysRssi_, numBuf, true);
    }

    if (includeStatusJson) {
        char jsonBuf[384];
        if (electrical::formatStatusJson(status, jsonBuf, sizeof(jsonBuf))) {
            publishTopic(topicSysStatus_, jsonBuf, false);
        } else {
            Serial.println(F("[MQTT] Status JSON truncated, skipped"));
        }
    }
}
