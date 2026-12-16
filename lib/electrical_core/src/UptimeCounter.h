#pragma once

#include <cstdint>

namespace electrical {

class UptimeCounter {
public:
    void update(uint32_t nowMs);
    uint64_t totalMs() const { return totalMs_; }
    uint64_t seconds() const { return totalMs_ / 1000ULL; }

private:
    bool     initialized_ = false;
    uint32_t lastMs_      = 0U;
    uint64_t totalMs_     = 0ULL;
};

}  // namespace electrical
