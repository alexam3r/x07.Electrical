#include "WifiService.h"

#include <ESP8266WiFi.h>
#include <cstdio>

#if !__has_include("Secrets.h")
#error "Copy include/Secrets.h.example to include/Secrets.h and fill in your credentials"
#endif
#include "Secrets.h"

void WifiService::begin() {
    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);
    WiFi.hostname(secrets::OTA_HOSTNAME);
    WiFi.begin(secrets::WIFI_SSID, secrets::WIFI_PASSWORD);
}

bool WifiService::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

int32_t WifiService::rssi() const {
    if (!isConnected()) {
        return 0;
    }
    return static_cast<int32_t>(WiFi.RSSI());
}

bool WifiService::formatIp(char* buf, size_t capacity) const {
    if (buf == nullptr || capacity == 0U) {
        return false;
    }
    if (!isConnected()) {
        const int written = std::snprintf(buf, capacity, "0.0.0.0");
        return written >= 0 && static_cast<size_t>(written) < capacity;
    }
    const IPAddress ip = WiFi.localIP();
    const int written = std::snprintf(buf, capacity, "%u.%u.%u.%u",
                                      static_cast<unsigned>(ip[0]),
                                      static_cast<unsigned>(ip[1]),
                                      static_cast<unsigned>(ip[2]),
                                      static_cast<unsigned>(ip[3]));
    return written >= 0 && static_cast<size_t>(written) < capacity;
}
