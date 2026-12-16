#include "StatusFormatter.h"

#include <cinttypes>
#include <cstdio>

namespace electrical {

bool formatUint64(uint64_t value, char* buf, size_t capacity) {
    if (buf == nullptr || capacity < 2U) {
        return false;
    }

    char   rev[21];
    size_t len = 0U;
    do {
        rev[len++] = static_cast<char>('0' + (value % 10ULL));
        value /= 10ULL;
    } while (value > 0ULL);

    if (len + 1U > capacity) {
        buf[0] = '\0';
        return false;
    }

    for (size_t i = 0U; i < len; ++i) {
        buf[i] = rev[len - 1U - i];
    }
    buf[len] = '\0';
    return true;
}

bool formatMilliKwh(uint64_t milliKwh, char* buf, size_t capacity) {
    if (buf == nullptr || capacity == 0U) {
        return false;
    }

    char wholeBuf[21];
    if (!formatUint64(milliKwh / 1000ULL, wholeBuf, sizeof(wholeBuf))) {
        return false;
    }

    const unsigned frac = static_cast<unsigned>(milliKwh % 1000ULL);
    const int written = std::snprintf(buf, capacity, "%s.%03u", wholeBuf, frac);
    return written >= 0 && static_cast<size_t>(written) < capacity;
}

bool formatStatusJson(const DeviceStatus& status, char* buf, size_t capacity) {
    if (buf == nullptr || capacity == 0U) {
        return false;
    }

    char f7Ticks[21];
    char f7Energy[25];
    char f8Ticks[21];
    char f8Energy[25];
    char uptimeBuf[21];

    if (!formatUint64(status.flat7Ticks, f7Ticks, sizeof(f7Ticks)) ||
        !formatMilliKwh(status.flat7MilliKwh, f7Energy, sizeof(f7Energy)) ||
        !formatUint64(status.flat8Ticks, f8Ticks, sizeof(f8Ticks)) ||
        !formatMilliKwh(status.flat8MilliKwh, f8Energy, sizeof(f8Energy)) ||
        !formatUint64(status.uptimeSec, uptimeBuf, sizeof(uptimeBuf))) {
        return false;
    }

    const char* doorStr = status.doorOpen ? "OPEN" : "CLOSE";
    const char* ipStr   = (status.ip != nullptr) ? status.ip : "0.0.0.0";

    const int written = std::snprintf(
        buf, capacity,
        "{\"flat7_ticks\":%s,\"flat7_energy\":%s,\"flat7_power\":%" PRIu32
        ",\"flat8_ticks\":%s,\"flat8_energy\":%s,\"flat8_power\":%" PRIu32
        ",\"door\":\"%s\",\"uptime\":%s,\"heap\":%" PRIu32 ",\"rssi\":%" PRId32
        ",\"ip\":\"%s\"}",
        f7Ticks, f7Energy, status.flat7PowerW,
        f8Ticks, f8Energy, status.flat8PowerW,
        doorStr, uptimeBuf, status.freeHeap, status.rssi, ipStr);

    return written >= 0 && static_cast<size_t>(written) < capacity;
}

}  // namespace electrical
