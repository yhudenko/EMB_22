#pragma once
#include <Wire.h>
#include "DateTime.h"

class Ds1307 {
  public:
    // Адреса береться з cfg::DS1307_ADDR: драйвер не тримає власної копії
    explicit Ds1307(TwoWire& wire, uint8_t addr) : wire(wire), addr(addr) {}

    // Перевіряє наявність пристрою і запускає осцилятор, якщо він зупинений (біт CH)
    bool begin();

    bool read(DateTime& out);
    bool write(const DateTime& dt);

    bool isRunning();

  private:
    static uint8_t bcd2dec(uint8_t v)
    {
        return (v >> 4) * 10 + (v & 0x0F);
    }

    static uint8_t dec2bcd(uint8_t v)
    {
        return ((v / 10) << 4) | (v % 10);
    }

    bool readRegs(uint8_t reg, uint8_t* buf, uint8_t len);
    bool writeRegs(uint8_t reg, const uint8_t* buf, uint8_t len);

    TwoWire& wire;
    uint8_t addr;
};