#pragma once
/*
 * General I2C bus: checking whether a device responds.
 *
 * We send only the address, without any data. A device present on the bus
 * responds with an ACK (pulls SDA to 0), and endTransmission() returns 0.
 * Modules call this function every time they access their device:
 * this way, they detect if it has been disconnected or connected on the fly,
 * and a failure in one module does not interfere with the others.
 */
#include <Wire.h>

inline bool is_i2c_device_present(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
}
