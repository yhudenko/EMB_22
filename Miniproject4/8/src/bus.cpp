#include "bus.hpp"
#include <Wire.h>

bool busPresent(const uint8_t address) {
    // Порожня передача: START, адреса, STOP. 0 = чіп відповів ACK
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
}

bool busReadRegister(const uint8_t address, const uint8_t reg, uint8_t &value) {
    // requestFrom() на відсутній адресі друкує помилку, тому спершу тиха перевірка
    if (!busPresent(address)) return false;

    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false; // без STOP, далі повторний START
    if (Wire.requestFrom(address, static_cast<uint8_t>(1)) != 1) return false;
    value = Wire.read();
    return true;
}
