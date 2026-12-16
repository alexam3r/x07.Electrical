#pragma once

#include <cstdint>

namespace electrical {

class DoorDebouncer {
public:
    explicit DoorDebouncer(uint32_t debounceMs = 50U);

    void reset(bool rawHigh, uint64_t nowMs);
    bool update(bool rawHigh, uint64_t nowMs);

    bool isOpen() const { return stableState_; }
    const char* stateText() const { return stableState_ ? "OPEN" : "CLOSE"; }

private:
    uint32_t debounceMs_;
    bool     rawState_     = false;
    bool     stableState_  = false;
    uint64_t lastChangeMs_ = 0ULL;
};

}  // namespace electrical
