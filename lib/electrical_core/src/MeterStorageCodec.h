#pragma once

#include <cstddef>
#include <cstdint>

namespace electrical {

struct MeterPersistData {
    uint64_t flat7Ticks = 0ULL;
    uint64_t flat8Ticks = 0ULL;
    uint32_t saveSeq    = 0U;
};

class MeterStorageCodec {
public:
    static constexpr size_t   RECORD_SIZE = 32U;
    static constexpr uint32_t MAGIC       = 0x454C4331U;  // "ELC1"
    static constexpr uint16_t VERSION     = 1U;

    static void encode(const MeterPersistData& data, uint8_t out[RECORD_SIZE]);
    static bool decode(const uint8_t* in, size_t len, MeterPersistData& out);
    static uint32_t crc32(const uint8_t* data, size_t len);
};

}  // namespace electrical
