#include "drivers/BatteryMonitor.h"

#include <Arduino.h>

namespace {
constexpr uint8_t kAdcBits = 12;
constexpr uint32_t kAdcMax = (1u << kAdcBits) - 1;
}  // namespace

void BatteryMonitor::begin()
{
    analogReadResolution(kAdcBits);
}

BatteryMonitor::Reading BatteryMonitor::read()
{
    uint32_t sum = 0;
    for (uint8_t i = 0; i < _samples; ++i) sum += static_cast<uint32_t>(analogRead(_pin));

    const uint32_t raw = sum / _samples;
    Reading r;
    r.millivolts = static_cast<uint16_t>(raw * _vrefMv / kAdcMax);
    r.percent = toPercent(r.millivolts);
    return r;
}

uint8_t BatteryMonitor::toPercent(uint16_t mv) const
{
    if (mv <= _emptyMv) return 0;
    if (mv >= _fullMv) return 100;
    return static_cast<uint8_t>(uint32_t(mv - _emptyMv) * 100 / (_fullMv - _emptyMv));
}
