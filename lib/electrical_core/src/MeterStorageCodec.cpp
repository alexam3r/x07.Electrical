#include "MeterStorageCodec.h"

namespace electrical {

constexpr size_t   MeterStorageCodec::RECORD_SIZE;
constexpr uint32_t MeterStorageCodec::MAGIC;
constexpr uint16_t MeterStorageCodec::VERSION;

namespace {

void writeLe16(uint8_t* dst, uint16_t value) {
    dst[0] = static_cast<uint8_t>(value & 0xFFU);
    dst[1] = static_cast<uint8_t>((value >> 8) & 0xFFU);
}

void writeLe32(uint8_t* dst, uint32_t value) {
    dst[0] = static_cast<uint8_t>(value & 0xFFU);
    dst[1] = static_cast<uint8_t>((value >> 8) & 0xFFU);
    dst[2] = static_cast<uint8_t>((value >> 16) & 0xFFU);
    dst[3] = static_cast<uint8_t>((value >> 24) & 0xFFU);
}

void writeLe64(uint8_t* dst, uint64_t value) {
    for (size_t i = 0; i < 8U; ++i) {
        dst[i] = static_cast<uint8_t>((value >> (i * 8U)) & 0xFFULL);
    }
}

uint16_t readLe16(const uint8_t* src) {
    return static_cast<uint16_t>(static_cast<uint16_t>(src[0]) |
                                 (static_cast<uint16_t>(src[1]) << 8));
}

uint32_t readLe32(const uint8_t* src) {
    return static_cast<uint32_t>(src[0]) |
           (static_cast<uint32_t>(src[1]) << 8) |
           (static_cast<uint32_t>(src[2]) << 16) |
           (static_cast<uint32_t>(src[3]) << 24);
}

uint64_t readLe64(const uint8_t* src) {
    uint64_t value = 0ULL;
    for (size_t i = 0; i < 8U; ++i) {
        value |= static_cast<uint64_t>(src[i]) << (i * 8U);
    }
    return value;
}

}  // namespace

uint32_t MeterStorageCodec::crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 1U) != 0U) {
                crc = (crc >> 1) ^ 0xEDB88320U;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}

void MeterStorageCodec::encode(const MeterPersistData& data, uint8_t out[RECORD_SIZE]) {
    writeLe32(out + 0U, MAGIC);
    writeLe16(out + 4U, VERSION);
    writeLe16(out + 6U, 0U);
    writeLe64(out + 8U, data.flat7Ticks);
    writeLe64(out + 16U, data.flat8Ticks);
    writeLe32(out + 24U, data.saveSeq);
    const uint32_t checksum = crc32(out, 28U);
    writeLe32(out + 28U, checksum);
}

bool MeterStorageCodec::decode(const uint8_t* in, size_t len, MeterPersistData& out) {
    if (in == nullptr || len != RECORD_SIZE) {
        return false;
    }

    const uint32_t expectedCrc = crc32(in, 28U);
    const uint32_t actualCrc   = readLe32(in + 28U);
    if (actualCrc != expectedCrc) {
        return false;
    }

    const uint32_t magic   = readLe32(in + 0U);
    const uint16_t version = readLe16(in + 4U);
    if (magic != MAGIC || version != VERSION) {
        return false;
    }

    out.flat7Ticks = readLe64(in + 8U);
    out.flat8Ticks = readLe64(in + 16U);
    out.saveSeq    = readLe32(in + 24U);
    return true;
}

}  // namespace electrical
