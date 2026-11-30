#pragma once

#include <stdint.h>

#include "rtos/Mutex.h"
#include "util/DateTime.h"

struct EnvReading {
    bool valid = false;
    int32_t temperature_cC = 0;  // 0.01 °C
    uint32_t pressure_Pa = 0;
    uint32_t humidity_cPct = 0;  // 0.01 %RH
};

struct ClockReading {
    bool present = false;  // RTC answers on the bus
    bool valid = false;    // time registers contain a valid date/time
    DateTime time;
};

struct BatteryReading {
    bool valid = false;
    uint16_t millivolts = 0;
    uint8_t percent = 0;
};

struct SystemSnapshot {
    EnvReading env;
    ClockReading clock;
    BatteryReading battery;
};

// Latest data from all producers; consumers take a consistent copy via snapshot().
class SystemState {
public:
    bool begin() { return _mutex.create(); }

    void setEnv(const EnvReading& v)
    {
        rtos::LockGuard lock(_mutex);
        _data.env = v;
    }

    void setClock(const ClockReading& v)
    {
        rtos::LockGuard lock(_mutex);
        _data.clock = v;
    }

    void setBattery(const BatteryReading& v)
    {
        rtos::LockGuard lock(_mutex);
        _data.battery = v;
    }

    SystemSnapshot snapshot() const
    {
        rtos::LockGuard lock(_mutex);
        return _data;
    }

private:
    mutable rtos::Mutex _mutex;
    SystemSnapshot _data;
};
