#include "PulseMeter.h"

namespace electrical {

PulseMeter::PulseMeter(uint32_t impulsesPerKwh,
                       uint32_t minPublishMs,
                       uint32_t maxPublishMs,
                       uint32_t zeroPowerTimeoutMs)
    : impulsesPerKwh_(impulsesPerKwh > 0U ? impulsesPerKwh : 3200U),
      minPublishMs_(minPublishMs),
      maxPublishMs_(maxPublishMs),
      zeroPowerTimeoutMs_(zeroPowerTimeoutMs) {}

void PulseMeter::initTicks(uint64_t totalTicks, uint64_t nowMs) {
    totalTicks_        = totalTicks;
    windowStartTickMs_ = nowMs;
    lastTickMs_        = nowMs;
    lastPublishMs_     = nowMs;
    windowTicks_       = 0U;
    powerW_            = 0U;
    hasAnchor_         = false;
    forcePublish_      = false;
}

void PulseMeter::setEnergyMilliKwh(uint64_t milliKwh, uint64_t nowMs) {
    totalTicks_        = milliKwhToTicks(milliKwh, impulsesPerKwh_);
    windowStartTickMs_ = nowMs;
    lastTickMs_        = nowMs;
    windowTicks_       = 0U;
    powerW_            = 0U;
    hasAnchor_         = false;
    forcePublish_      = true;
}

void PulseMeter::onPulses(uint32_t count, uint64_t nowMs) {
    if (count == 0U) {
        return;
    }
    totalTicks_ += count;
    if (!hasAnchor_) {
        hasAnchor_         = true;
        windowStartTickMs_ = nowMs;
        lastTickMs_        = nowMs;
        windowTicks_       = count - 1U;
    } else {
        windowTicks_ += count;
        lastTickMs_ = nowMs;
    }
}

bool PulseMeter::update(uint64_t nowMs) {
    if (forcePublish_) {
        forcePublish_  = false;
        lastPublishMs_ = nowMs;
        return true;
    }

    if (nowMs < lastPublishMs_) {
        return false;
    }

    const uint64_t sincePublish = nowMs - lastPublishMs_;
    if (sincePublish < minPublishMs_) {
        return false;
    }

    const uint64_t wattMsPerPulse = 3600000000ULL / impulsesPerKwh_;

    if (windowTicks_ > 0U) {
        if (lastTickMs_ > windowStartTickMs_) {
            const uint64_t dtMs = lastTickMs_ - windowStartTickMs_;
            powerW_ = static_cast<uint32_t>((windowTicks_ * wattMsPerPulse + dtMs / 2ULL) / dtMs);
            windowStartTickMs_ = lastTickMs_;
            windowTicks_       = 0U;
            lastPublishMs_     = nowMs;
            return true;
        }
    } else if (hasAnchor_ && nowMs > lastTickMs_) {
        const uint64_t elapsed = nowMs - lastTickMs_;
        if (elapsed >= zeroPowerTimeoutMs_) {
            if (powerW_ != 0U) {
                powerW_        = 0U;
                lastPublishMs_ = nowMs;
                return true;
            }
        } else {
            const uint32_t upperW = static_cast<uint32_t>(wattMsPerPulse / elapsed);
            if (powerW_ > upperW) {
                powerW_        = upperW;
                lastPublishMs_ = nowMs;
                return true;
            }
        }
    }

    if (sincePublish >= maxPublishMs_) {
        lastPublishMs_ = nowMs;
        return true;
    }

    return false;
}

uint64_t PulseMeter::ticksToMilliKwh(uint64_t ticks, uint32_t impulsesPerKwh) {
    if (impulsesPerKwh == 0U) {
        return 0ULL;
    }
    return (ticks * 1000ULL + impulsesPerKwh / 2ULL) / impulsesPerKwh;
}

uint64_t PulseMeter::milliKwhToTicks(uint64_t milliKwh, uint32_t impulsesPerKwh) {
    return (milliKwh * impulsesPerKwh + 500ULL) / 1000ULL;
}

}  // namespace electrical
