#pragma once

#include <Wire.h>
#include <stddef.h>
#include <stdint.h>

#include "rtos/Mutex.h"

// Thread-safe register-level access to a shared I2C bus.
// Every transaction takes the bus mutex, so drivers can be used from any task.
class I2cBus {
public:
    explicit I2cBus(TwoWire& wire) : _wire(wire) {}

    // Call once before the scheduler starts.
    bool begin(uint32_t sdaPin, uint32_t sclPin, uint32_t clockHz);

    bool probe(uint8_t addr);
    bool writeRegs(uint8_t addr, uint8_t reg, const uint8_t* data, size_t len);
    bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) { return writeRegs(addr, reg, &value, 1); }
    bool readRegs(uint8_t addr, uint8_t reg, uint8_t* data, size_t len);
    bool readReg(uint8_t addr, uint8_t reg, uint8_t& value) { return readRegs(addr, reg, &value, 1); }

    // Exclusive bus ownership for third-party libraries that talk to Wire directly.
    class ExclusiveAccess {
    public:
        explicit ExclusiveAccess(I2cBus& bus) : _bus(bus), _guard(bus._mutex) {}
        // Restore our bus clock (some libraries call Wire.begin() and reset it).
        void restoreClock() { _bus._wire.setClock(_bus._clockHz); }

    private:
        I2cBus& _bus;
        rtos::LockGuard _guard;
    };

private:
    bool ping(uint8_t addr);  // caller holds the mutex
    void recover();           // re-init peripheral; caller holds the mutex

    TwoWire& _wire;
    rtos::Mutex _mutex;
    uint32_t _clockHz = 100000;
};
