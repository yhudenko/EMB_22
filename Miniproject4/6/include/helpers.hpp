#pragma once

#include "logger.hpp"

#define BYTE_TO_BINARY_PATTERN "%c%c%c%c%c%c%c%c"
#define BYTE_TO_BINARY(byte)         \
    ((byte) & 0x80 ? '1' : '0'),     \
        ((byte) & 0x40 ? '1' : '0'), \
        ((byte) & 0x20 ? '1' : '0'), \
        ((byte) & 0x10 ? '1' : '0'), \
        ((byte) & 0x08 ? '1' : '0'), \
        ((byte) & 0x04 ? '1' : '0'), \
        ((byte) & 0x02 ? '1' : '0'), \
        ((byte) & 0x01 ? '1' : '0')

namespace helpers
{
    inline logger::Logger log_{"HELPERS", logger::LogLevel::ERRORS};
    constexpr uint8_t NO_BIT = 0xFFu;

    // Ones to the N's bit
    inline uint8_t maskLowOnes(uint8_t n)
    {
        return static_cast<uint8_t>((1u << (n + 1)) - 1u);
    }

    // Zeros to the N's bit
    inline uint8_t maskLowZeros(uint8_t n)
    {
        return static_cast<uint8_t>(~maskLowOnes(n));
    }

    // Ones from the N's bit
    inline uint8_t maskHighOnes(uint8_t n)
    {
        return static_cast<uint8_t>(~((1u << n) - 1u));
    }

    // Zeros from the N's bit
    inline uint8_t maskHighZeros(uint8_t n)
    {
        return static_cast<uint8_t>(~maskHighOnes(n));
    }

    // Ones to the N's bit and from the M's bit
    inline uint8_t maskOnes(uint8_t lowBit, uint8_t highBit)
    {
        uint8_t low = (lowBit < 8u) ? maskLowOnes(lowBit) : 0u;
        uint8_t high = (highBit < 8u) ? maskHighOnes(highBit) : 0u;
        return static_cast<uint8_t>(low | high);
    }

    // Zeros to the N's bit and from the M's bit
    inline uint8_t maskZeros(uint8_t lowBit, uint8_t highBit)
    {
        return static_cast<uint8_t>(~maskOnes(lowBit, highBit));
    }

    inline void printBinary(uint8_t value, const char *name = nullptr)
    {
        if (name != nullptr)
        {
            log_.i("%s = 0b" BYTE_TO_BINARY_PATTERN, name, BYTE_TO_BINARY(value));
        }
        else
        {
            log_.i("val = 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(value));
        }
    }

    inline constexpr uint32_t pow10_u32(uint8_t n)
    {
        constexpr uint32_t table[] = {1u, 10u, 100u, 1000u, 10000u, 100000u};
        return (n < 6) ? table[n] : 0u;
    }

    inline uint8_t bcdToValue(uint8_t bcd)
    {
        return ((bcd >> 4) * 10) + (bcd & 0xF);
    }

    inline uint8_t valueToBcd(uint8_t value)
    {
        return ((value / 10) << 4) | (value % 10);
    }

    inline int32_t roundDiv10(int32_t value)
    {
        return (value >= 0) ? ((value + 5) / 10) : ((value - 5) / 10);
    }
} // helpers