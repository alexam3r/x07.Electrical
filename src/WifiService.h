#pragma once

#include <cstddef>
#include <cstdint>

class WifiService {
public:
    void begin();
    bool isConnected() const;
    int32_t rssi() const;
    bool formatIp(char* buf, size_t capacity) const;
};
