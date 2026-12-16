#include "StorageService.h"

#include <Arduino.h>
#include <LittleFS.h>

namespace {
constexpr const char* PRIMARY_PATH = "/meters.bin";
constexpr const char* TEMP_PATH    = "/meters.tmp";
}  // namespace

bool StorageService::begin() {
    mounted_ = LittleFS.begin();
    if (!mounted_) {
        Serial.println(F("[Storage] LittleFS mount failed"));
    }
    return mounted_;
}

void StorageService::end() {
    if (mounted_) {
        LittleFS.end();
        mounted_ = false;
    }
}

bool StorageService::loadFromPath(const char* path, electrical::MeterPersistData& out) {
    if (!LittleFS.exists(path)) {
        return false;
    }

    File f = LittleFS.open(path, "r");
    if (!f) {
        return false;
    }

    uint8_t buf[electrical::MeterStorageCodec::RECORD_SIZE];
    const size_t n = f.read(buf, sizeof(buf));
    f.close();

    if (n != sizeof(buf)) {
        return false;
    }
    return electrical::MeterStorageCodec::decode(buf, sizeof(buf), out);
}

bool StorageService::load(electrical::MeterPersistData& out) {
    if (!mounted_) {
        return false;
    }

    if (loadFromPath(PRIMARY_PATH, out)) {
        return true;
    }

    if (loadFromPath(TEMP_PATH, out)) {
        Serial.println(F("[Storage] Recovered counters from /meters.tmp"));
        return true;
    }

    Serial.println(F("[Storage] No valid counter file found, starting at 0"));
    out = electrical::MeterPersistData{};
    return false;
}

bool StorageService::save(const electrical::MeterPersistData& data) {
    if (!mounted_) {
        return false;
    }

    uint8_t buf[electrical::MeterStorageCodec::RECORD_SIZE];
    electrical::MeterStorageCodec::encode(data, buf);

    File f = LittleFS.open(TEMP_PATH, "w");
    if (!f) {
        Serial.println(F("[Storage] Failed to open /meters.tmp for write"));
        return false;
    }

    const size_t written = f.write(buf, sizeof(buf));
    f.flush();
    f.close();

    if (written != sizeof(buf)) {
        Serial.println(F("[Storage] Incomplete write to /meters.tmp"));
        return false;
    }

    if (!LittleFS.rename(TEMP_PATH, PRIMARY_PATH)) {
        Serial.println(F("[Storage] Atomic rename /meters.tmp -> /meters.bin failed"));
        return false;
    }

    return true;
}
