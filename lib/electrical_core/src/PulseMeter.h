#pragma once

#include <cstdint>

namespace electrical {

class PulseMeter {
public:
    explicit PulseMeter(uint32_t impulsesPerKwh = 3200U,
                        uint32_t minPublishMs = 10000U,
                        uint32_t maxPublishMs = 60000U,
                        uint32_t zeroPowerTimeoutMs = 120000U);

    void initTicks(uint64_t totalTicks, uint64_t nowMs);
    void setEnergyMilliKwh(uint64_t milliKwh, uint64_t nowMs);
    void onPulses(uint32_t count, uint64_t nowMs);
    bool update(uint64_t nowMs);

    uint64_t totalTicks() const { return totalTicks_; }
    uint64_t energyMilliKwh() const { return ticksToMilliKwh(totalTicks_, impulsesPerKwh_); }
    uint32_t powerWatts() const { return powerW_; }

    static uint64_t ticksToMilliKwh(uint64_t ticks, uint32_t impulsesPerKwh = 3200U);
    static uint64_t milliKwhToTicks(uint64_t milliKwh, uint32_t impulsesPerKwh = 3200U);

private:
    uint32_t impulsesPerKwh_;
    uint32_t minPublishMs_;
    uint32_t maxPublishMs_;
    uint32_t zeroPowerTimeoutMs_;

    uint64_t totalTicks_        = 0ULL;
    uint64_t windowStartTickMs_ = 0ULL;
    uint64_t lastTickMs_        = 0ULL;
    uint64_t lastPublishMs_     = 0ULL;
    uint32_t windowTicks_       = 0U;
    uint32_t powerW_            = 0U;
    bool     hasAnchor_         = false;
    bool     forcePublish_      = false;
};

}  // namespace electrical
