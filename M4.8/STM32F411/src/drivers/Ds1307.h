#pragma once

#include <stdint.h>

#include "hal/I2cBus.h"
#include "util/DateTime.h"

// DS1307 real-time clock (also register-compatible with DS3231 for time).
// Always works in 24-hour mode, years 2000..2099.
class Ds1307 {
public:
    static constexpr uint8_t kAddress = 0x68;

    explicit Ds1307(I2cBus& bus) : _bus(bus) {}

    // Returns false if the chip does not answer. Starts the oscillator if halted.
    bool begin();
    // Returns false on bus error or if registers contain an invalid date/time.
    bool read(DateTime& out);
    bool write(const DateTime& dt);

private:
    I2cBus& _bus;
};
