#include "DoorDebouncer.h"

namespace electrical {

DoorDebouncer::DoorDebouncer(uint32_t debounceMs) : debounceMs_(debounceMs) {}

void DoorDebouncer::reset(bool rawHigh, uint64_t nowMs) {
    rawState_     = rawHigh;
    stableState_  = rawHigh;
    lastChangeMs_ = nowMs;
}

bool DoorDebouncer::update(bool rawHigh, uint64_t nowMs) {
    if (rawHigh != rawState_) {
        rawState_     = rawHigh;
        lastChangeMs_ = nowMs;
        return false;
    }

    if (rawState_ != stableState_ && nowMs >= lastChangeMs_ &&
        (nowMs - lastChangeMs_) >= debounceMs_) {
        stableState_ = rawState_;
        return true;
    }

    return false;
}

}  // namespace electrical
