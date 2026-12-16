#include "StatusLedController.h"

namespace electrical {

StatusLedController::StatusLedController(uint32_t pulseFlashMs,
                                         uint32_t offlineOnMs,
                                         uint32_t offlinePeriodMs)
    : pulseFlashMs_(pulseFlashMs),
      offlineOnMs_(offlineOnMs),
      offlinePeriodMs_(offlinePeriodMs > 0U ? offlinePeriodMs : 1000U) {}

void StatusLedController::triggerPulse(uint64_t nowMs) {
    pulseActive_  = true;
    pulseStartMs_ = nowMs;
}

bool StatusLedController::update(bool online, uint64_t nowMs) {
    if (!online && wasOnline_) {
        offlineAnchorMs_ = nowMs;
    }
    wasOnline_ = online;

    if (pulseActive_) {
        if (nowMs >= pulseStartMs_ && (nowMs - pulseStartMs_) < pulseFlashMs_) {
            isOn_ = true;
            return isOn_;
        }
        pulseActive_ = false;
    }

    if (!online) {
        const uint64_t elapsed = (nowMs >= offlineAnchorMs_) ? (nowMs - offlineAnchorMs_) : 0ULL;
        isOn_ = (elapsed % offlinePeriodMs_) < offlineOnMs_;
        return isOn_;
    }

    isOn_ = false;
    return isOn_;
}

}  // namespace electrical
