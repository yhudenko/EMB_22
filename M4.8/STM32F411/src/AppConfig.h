#pragma once

#include <Arduino.h>

// Single place for all board wiring and timing parameters.
namespace cfg {

// ---- I2C1: BME280 + SSD1306 + DS1307 on one bus ----
constexpr uint32_t kI2cSdaPin = PB7;
constexpr uint32_t kI2cSclPin = PB6;
constexpr uint32_t kI2cClockHz = 100000;  // DS1307 supports only 100 kHz
constexpr uint8_t kOledAddress = 0x3C;

// ---- USART1 (ST-Link VCP): command line ----
constexpr uint32_t kUartRxPin = PA10;
constexpr uint32_t kUartTxPin = PA9;
constexpr uint32_t kUartBaud = 115200;

// ---- Battery voltage on ADC ----
constexpr uint32_t kBatteryPin = PA1;
constexpr uint16_t kAdcVrefMv = 3300;      // VDDA
constexpr uint16_t kBatteryEmptyMv = 0;    // 0 %
constexpr uint16_t kBatteryFullMv = 3300;  // 100 %
constexpr uint8_t kBatterySamples = 16;    // averaging

// ---- Task periods, ms ----
constexpr uint32_t kSensorPeriodMs = 1000;
constexpr uint32_t kClockPeriodMs = 250;
constexpr uint32_t kDisplayPeriodMs = 250;
constexpr uint32_t kCliPollMs = 10;

// ---- Task stacks (words) and priorities ----
constexpr uint16_t kSensorStack = 384;
constexpr uint16_t kClockStack = 256;
constexpr uint16_t kDisplayStack = 512;
constexpr uint16_t kCliStack = 512;

constexpr uint8_t kSensorPriority = 1;
constexpr uint8_t kDisplayPriority = 1;
constexpr uint8_t kClockPriority = 2;
constexpr uint8_t kCliPriority = 2;

}  // namespace cfg
