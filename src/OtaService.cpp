#include "OtaService.h"

#include <Arduino.h>
#include <ArduinoOTA.h>

#if !__has_include("Secrets.h")
#error "Copy include/Secrets.h.example to include/Secrets.h and fill in your credentials"
#endif
#include "Secrets.h"

void OtaService::begin(StartCallback onStart, ErrorCallback onError) {
    onStart_ = onStart;
    onError_ = onError;

    ArduinoOTA.setHostname(secrets::OTA_HOSTNAME);
    ArduinoOTA.setPassword(secrets::OTA_PASSWORD);

    ArduinoOTA.onStart([this]() {
        const bool isFs = (ArduinoOTA.getCommand() == U_FS);
        Serial.printf("[OTA] Start (%s)\n", isFs ? "filesystem" : "sketch");
        if (onStart_ != nullptr) {
            onStart_(isFs);
        }
    });

    ArduinoOTA.onEnd([]() {
        Serial.println(F("[OTA] End"));
    });

    ArduinoOTA.onError([this](ota_error_t error) {
        Serial.printf("[OTA] Error[%u]\n", static_cast<unsigned>(error));
        if (onError_ != nullptr) {
            onError_();
        }
    });
}

void OtaService::loop(bool wifiConnected) {
    if (!wifiConnected) {
        return;
    }

    if (!started_) {
        ArduinoOTA.begin();
        started_ = true;
        Serial.printf("[OTA] Ready as %s\n", secrets::OTA_HOSTNAME);
    }

    ArduinoOTA.handle();
}
