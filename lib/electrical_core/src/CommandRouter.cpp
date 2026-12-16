#include "CommandRouter.h"

#include <cstring>

namespace electrical {

namespace {
constexpr uint64_t MAX_WHOLE_KWH = 999999999ULL;
constexpr uint64_t MAX_MILLI_KWH = 999999999999ULL;
}  // namespace

CommandRouter::CommandRouter(const char* baseTopic)
    : baseTopic_(baseTopic != nullptr ? baseTopic : ""),
      baseLen_(std::strlen(baseTopic_)) {}

bool CommandRouter::parseMilliKwh(const uint8_t* payload, size_t length, uint64_t& outMilliKwh) {
    if (payload == nullptr || length == 0U) {
        return false;
    }

    size_t   pos      = 0U;
    uint64_t whole    = 0ULL;
    size_t   intCount = 0U;

    while (pos < length && payload[pos] >= '0' && payload[pos] <= '9') {
        const uint64_t digit = static_cast<uint64_t>(payload[pos] - '0');
        if (whole > (MAX_WHOLE_KWH - digit) / 10ULL) {
            return false;
        }
        whole = whole * 10ULL + digit;
        ++intCount;
        ++pos;
    }

    if (intCount == 0U) {
        return false;
    }

    uint64_t frac      = 0ULL;
    size_t   fracCount = 0U;
    bool     roundUp   = false;

    if (pos < length) {
        if (payload[pos] != '.') {
            return false;
        }
        ++pos;

        size_t totalFracDigits = 0U;
        while (pos < length) {
            if (payload[pos] < '0' || payload[pos] > '9') {
                return false;
            }
            const uint64_t digit = static_cast<uint64_t>(payload[pos] - '0');
            if (fracCount < 3U) {
                frac = frac * 10ULL + digit;
                ++fracCount;
            } else if (totalFracDigits == 3U && digit >= 5ULL) {
                roundUp = true;
            }
            ++totalFracDigits;
            ++pos;
        }

        if (totalFracDigits == 0U) {
            return false;
        }

        while (fracCount < 3U) {
            frac *= 10ULL;
            ++fracCount;
        }
    }

    uint64_t result = whole * 1000ULL + frac;
    if (roundUp) {
        if (result >= MAX_MILLI_KWH) {
            return false;
        }
        ++result;
    }

    if (result > MAX_MILLI_KWH) {
        return false;
    }

    outMilliKwh = result;
    return true;
}

CommandResult CommandRouter::route(const char* topic,
                                   const uint8_t* payload,
                                   size_t length) const {
    if (topic == nullptr || baseLen_ == 0U) {
        return CommandResult{};
    }

    if (std::strncmp(topic, baseTopic_, baseLen_) != 0 || topic[baseLen_] != '/') {
        return CommandResult{};
    }

    const char* suffix = topic + baseLen_ + 1U;

    if (std::strcmp(suffix, "sys/restart/set") == 0) {
        if (length == 0U) {
            return CommandResult{CommandAction::None, 0ULL};
        }
        if (payload == nullptr) {
            return CommandResult{CommandAction::Invalid, 0ULL};
        }
        return CommandResult{CommandAction::Restart, 0ULL};
    }

    const bool isFlat7 = (std::strcmp(suffix, "flat7/energy/set") == 0);
    const bool isFlat8 = (!isFlat7 && std::strcmp(suffix, "flat8/energy/set") == 0);
    if (isFlat7 || isFlat8) {
        if (length == 0U) {
            return CommandResult{CommandAction::None, 0ULL};
        }
        uint64_t milliKwh = 0ULL;
        if (!parseMilliKwh(payload, length, milliKwh)) {
            return CommandResult{CommandAction::Invalid, 0ULL};
        }
        return CommandResult{isFlat7 ? CommandAction::SetFlat7Energy
                                     : CommandAction::SetFlat8Energy,
                             milliKwh};
    }

    return CommandResult{};
}

}  // namespace electrical
