#pragma once

#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <cstdint>

#include "CommandRouter.h"
#include "StatusFormatter.h"

class MqttService {
public:
    using ConnectedCallback = void (*)();
    using CommandCallback   = void (*)(const electrical::CommandResult& cmd);

    MqttService();

    void begin(ConnectedCallback onConnected, CommandCallback onCommand);
    void loop(bool wifiConnected, uint64_t nowMs);
    bool isConnected();

    void publishMeter(uint8_t flatNum, uint64_t ticks, uint64_t milliKwh, uint32_t powerW);
    void publishDoor(bool open);
    void publishAvailability(bool online);
    void publishTelemetry(const electrical::DeviceStatus& status, bool includeStatusJson);

private:
    void buildTopics();
    void attemptConnect(uint64_t nowMs);
    void handleMessage(char* topic, uint8_t* payload, unsigned int length);
    const char* commandTopicForAction(electrical::CommandAction action) const;
    void clearRetainedTopic(const char* topic);
    void publishTopic(const char* topic, const char* payload, bool retained);

    static void staticCallback(char* topic, uint8_t* payload, unsigned int length);

    static MqttService* instance_;

    WiFiClient                wifiClient_;
    PubSubClient              client_;
    electrical::CommandRouter router_;

    ConnectedCallback onConnected_ = nullptr;
    CommandCallback   onCommand_   = nullptr;

    bool     wasWifiConnected_ = false;
    bool     wasMqttConnected_ = false;
    uint64_t nextAttemptMs_    = 0ULL;
    uint32_t backoffMs_        = 2000U;

    char clientId_[32];
    char topicAvailability_[64];
    char topicDoorState_[64];
    char topicFlat7Ticks_[64];
    char topicFlat7Energy_[64];
    char topicFlat7Power_[64];
    char topicFlat7EnergySet_[64];
    char topicFlat8Ticks_[64];
    char topicFlat8Energy_[64];
    char topicFlat8Power_[64];
    char topicFlat8EnergySet_[64];
    char topicSysIp_[64];
    char topicSysHeap_[64];
    char topicSysUptime_[64];
    char topicSysRssi_[64];
    char topicSysStatus_[64];
    char topicSysRestartSet_[64];
};
