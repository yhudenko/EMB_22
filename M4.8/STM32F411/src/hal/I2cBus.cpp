#include "hal/I2cBus.h"

// Обхід помилки в ядрі STM32duino (libraries/SrcWrapper/.../twi.c).
//
// Проблема:
//   Wire передає дані (endTransmission з даними, requestFrom) у режимі
//   переривань (HAL_I2C_..._IT). Якщо пристрій не відповідає (NACK), HAL
//   викликає HAL_I2C_ErrorCallback(). У ядрі там написано:
//       if (obj->isMaster) HAL_I2C_EnableListen_IT(hi2c);
//   хоча за коментарем це мало б бути лише для slave-режиму. В результаті
//   наш master переходить у режим "слухати як slave", стан HAL перестає бути
//   READY, і КОЖНА наступна транзакція на шині повертає BUSY.
//   Тобто один відсутній пристрій (напр. DS1307 на 0x68) "вбиває" всю шину:
//   ні OLED, ні BME280 більше не відповідають.
//
// Рішення:
//   1) ping(): перед кожною транзакцією перевіряємо адресу polling-методом.
//      Якщо пристрою немає - виходимо одразу, не запускаючи передачу в режимі
//      переривань, тож помилковий callback не спрацьовує.
//   2) recover(): якщо периферія все ж застрягла (ping повернув не 0 і не
//      "NACK адреси", або сама передача завершилась помилкою, напр. пристрій
//      відключили посеред обміну) - переініціалізуємо I2C:
//      Wire.end() скидає стан HAL, Wire.begin() + setClock() налаштовують знову.
//   Ціна: один зайвий байт адреси на транзакцію - для 100 кГц це ~0.1 мс.

namespace {
constexpr uint8_t kWireNackAddr = 2;  // endTransmission(): address NACK on a healthy bus
}  // namespace

bool I2cBus::begin(uint32_t sdaPin, uint32_t sclPin, uint32_t clockHz)
{
    _clockHz = clockHz;
    _wire.setSDA(sdaPin);
    _wire.setSCL(sclPin);
    _wire.begin();
    _wire.setClock(clockHz);
    return _mutex.create();
}

void I2cBus::recover()
{
    _wire.end();
    _wire.begin();
    _wire.setClock(_clockHz);
}

bool I2cBus::ping(uint8_t addr)
{
    _wire.beginTransmission(addr);  // zero-length write = polling IsDeviceReady
    uint8_t result = _wire.endTransmission();
    if (result != 0 && result != kWireNackAddr) {  // peripheral busy/stuck
        recover();
        _wire.beginTransmission(addr);
        result = _wire.endTransmission();
    }
    return result == 0;
}

bool I2cBus::probe(uint8_t addr)
{
    rtos::LockGuard lock(_mutex);
    return ping(addr);
}

bool I2cBus::writeRegs(uint8_t addr, uint8_t reg, const uint8_t* data, size_t len)
{
    rtos::LockGuard lock(_mutex);
    if (!ping(addr)) return false;

    _wire.beginTransmission(addr);
    _wire.write(reg);
    if (len > 0) _wire.write(data, len);
    if (_wire.endTransmission() != 0) {
        recover();
        return false;
    }
    return true;
}

bool I2cBus::readRegs(uint8_t addr, uint8_t reg, uint8_t* data, size_t len)
{
    rtos::LockGuard lock(_mutex);
    if (!ping(addr)) return false;

    _wire.beginTransmission(addr);
    _wire.write(reg);
    if (_wire.endTransmission() != 0 ||
        _wire.requestFrom(addr, static_cast<uint8_t>(len)) != len) {
        recover();
        return false;
    }
    for (size_t i = 0; i < len; ++i) data[i] = static_cast<uint8_t>(_wire.read());
    return true;
}
