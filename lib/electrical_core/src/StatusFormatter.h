#pragma once

#include <cstddef>
#include <cstdint>

namespace electrical {

struct DeviceStatus {
    uint64_t    flat7Ticks    = 0ULL;
    uint64_t    flat7MilliKwh = 0ULL;
    uint32_t    flat7PowerW   = 0U;
    uint64_t    flat8Ticks    = 0ULL;
    uint64_t    flat8MilliKwh = 0ULL;
    uint32_t    flat8PowerW   = 0U;
    bool        doorOpen      = false;
    uint64_t    uptimeSec     = 0ULL;
    uint32_t    freeHeap      = 0U;
    int32_t     rssi          = 0;
    const char* ip            = "0.0.0.0";
};

bool formatUint64(uint64_t value, char* buf, size_t capacity);
bool formatMilliKwh(uint64_t milliKwh, char* buf, size_t capacity);
bool formatStatusJson(const DeviceStatus& status, char* buf, size_t capacity);

}  // namespace electrical
