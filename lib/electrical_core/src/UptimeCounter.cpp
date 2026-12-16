#include "UptimeCounter.h"

namespace electrical {

void UptimeCounter::update(uint32_t nowMs) {
    if (!initialized_) {
        initialized_ = true;
        lastMs_ = nowMs;
        return;
    }
    const uint32_t delta = static_cast<uint32_t>(nowMs - lastMs_);
    totalMs_ += delta;
    lastMs_ = nowMs;
}

}  // namespace electrical
