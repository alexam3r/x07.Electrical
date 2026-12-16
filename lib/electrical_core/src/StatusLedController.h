#pragma once

#include <cstdint>

namespace electrical {

class StatusLedController {
public:
    explicit StatusLedController(uint32_t pulseFlashMs = 30U,
                                 uint32_t offlineOnMs = 100U,
                                 uint32_t offlinePeriodMs = 1000U);

    void triggerPulse(uint64_t nowMs);
    bool update(bool online, uint64_t nowMs);
    bool isOn() const { return isOn_; }

private:
    uint32_t pulseFlashMs_;
    uint32_t offlineOnMs_;
    uint32_t offlinePeriodMs_;

    bool     pulseActive_    = false;
    uint64_t pulseStartMs_   = 0ULL;
    bool     wasOnline_      = true;
    uint64_t offlineAnchorMs_ = 0ULL;
    bool     isOn_           = false;
};

}  // namespace electrical
