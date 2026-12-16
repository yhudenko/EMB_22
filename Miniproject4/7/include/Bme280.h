#pragma once
#include <Wire.h>
#include "EnvData.h"

class Bme280 {
  public:
    // Адреса береться з cfg::BME280_ADDR: драйвер не тримає власної копії
    explicit Bme280(TwoWire& wire, uint8_t addr) : wire(wire), addr(addr) {}

    // Перевіряє chip ID (0x60 = BME280, 0x58 = BMP280), читає калібрування,
    // вмикає normal mode (x1 oversampling, цикл 1 с)
    bool begin();
    bool read(EnvData& out);

  private:
    bool readRegs(uint8_t reg, uint8_t* buf, uint8_t len);
    bool writeReg(uint8_t reg, uint8_t value);
    bool loadCalibration();

    int32_t compensateTemp(int32_t adc);
    uint32_t compensatePress(int32_t adc);  // Pa
    uint32_t compensateHum(int32_t adc);    // %RH * 1024

    TwoWire& wire;
    uint8_t addr;
    bool hasHumidity = false;

    // калібрувальні коефіцієнти з даташиту
    uint16_t T1;
    int16_t T2, T3;
    uint16_t P1;
    int16_t P2, P3, P4, P5, P6, P7, P8, P9;
    uint8_t H1, H3;
    int16_t H2, H4, H5;
    int8_t H6;

    int32_t tFine = 0;
};