#pragma once

#include <stdint.h>

// Measures a 0..Vref voltage on an ADC pin and maps it linearly to 0..100 %.
class BatteryMonitor {
public:
    struct Reading {
        uint16_t millivolts;
        uint8_t percent;
    };

    BatteryMonitor(uint32_t pin, uint16_t vrefMv, uint16_t emptyMv, uint16_t fullMv, uint8_t samples)
        : _pin(pin), _vrefMv(vrefMv), _emptyMv(emptyMv), _fullMv(fullMv), _samples(samples ? samples : 1) {}

    void begin();
    Reading read();

private:
    uint8_t toPercent(uint16_t mv) const;

    uint32_t _pin;
    uint16_t _vrefMv;
    uint16_t _emptyMv;
    uint16_t _fullMv;
    uint8_t _samples;
};
