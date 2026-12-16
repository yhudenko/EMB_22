#pragma once
#include <stdint.h>

constexpr uint8_t  I2C_PIN_SDA             = 8;
constexpr uint8_t  I2C_PIN_SCL             = 9;
constexpr uint32_t I2C_FREQUENCY_HZ        = 100000;

constexpr uint8_t  OLED_ADDRESS            = 0x3C;
constexpr uint8_t  BME280_ADDRESS_SDO_LOW  = 0x76;
constexpr uint8_t  BME280_ADDRESS_SDO_HIGH = 0x77;
constexpr uint8_t  RTC_ADDRESS             = 0x68;

constexpr uint32_t UPDATE_PERIOD_MS        = 1000;   // the task: at least once per second

constexpr int      SCREEN_WIDTH            = 128;
constexpr int      SCREEN_HEIGHT           = 64;
