#pragma once

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include <array>
#include "driver/spi_master.h"

constexpr uint8_t MAX_VALUE_CHARS = 11;
typedef std::array<char, MAX_VALUE_CHARS> string_value_t;

namespace buttonConfig
{
    constexpr gpio_num_t pin = GPIO_NUM_7;
    constexpr uint32_t shortPressTimeMs = 50;
    constexpr int activeLevel = 0;
}

namespace uartConfig
{
    constexpr gpio_num_t rxPin = GPIO_NUM_16;
    constexpr gpio_num_t txPin = GPIO_NUM_17;
}

namespace i2cConfig
{
    constexpr i2c_port_t hostPort = I2C_NUM_0;
    constexpr gpio_num_t sdaPin = GPIO_NUM_6;
    constexpr gpio_num_t sclPin = GPIO_NUM_5;
    constexpr gpio_num_t rstPin = GPIO_NUM_NC;
    constexpr uint32_t clockSpeedHz = 100 * 1000;
}

namespace ledConfig
{
    constexpr uint8_t maxColorValue = 255;
}

namespace lcdConfig
{
    constexpr uint8_t i2cAddress = 0x3C;
    constexpr uint8_t hRes = 128;
    constexpr uint8_t vRes = 64;
    constexpr uint8_t cmdBits = 8;
    constexpr uint8_t paramBits = 8;
    constexpr uint8_t maxBarHeight = 50;
    constexpr uint8_t initialBarHeight = 25;
}

namespace meteoConfig
{
    constexpr uint8_t i2cAddress = 0x76;
    constexpr uint16_t refreshIntervalMs = 1000;
    constexpr uint8_t tempDecimalPlaces = 1;
    constexpr uint8_t humidDecimalPlaces = 1;
    constexpr uint8_t pressureDecimalPlaces = 0;
    constexpr float gPaToMmHg = 0.750062f;
}

namespace lightConfig
{
    constexpr uint8_t i2cAddress = 0x23;
    constexpr uint16_t refreshIntervalMs = 200;
    constexpr uint8_t lightDecimalPlaces = 0;
}

namespace spiConfig
{
    constexpr gpio_num_t mosiPin = GPIO_NUM_12;
    constexpr gpio_num_t misoPin = GPIO_NUM_13;
    constexpr gpio_num_t clkPin = GPIO_NUM_11;
    constexpr gpio_num_t csnPin = GPIO_NUM_10;
    constexpr gpio_num_t cePin = GPIO_NUM_3;
    constexpr spi_host_device_t host = SPI3_HOST;

    const uint32_t spiSpeedHz = 10 * 1000 * 1000; // 10MHz;

    constexpr uint8_t rfChannel = 76;
    constexpr uint8_t payloadSize = 32;
    constexpr uint8_t crcSize = 2;
    constexpr uint8_t stmNodeName[5] = {'N', 'o', 'd', 'e', '1'};
    constexpr uint8_t espNodeName[5] = {'N', 'o', 'd', 'e', '1'};
    constexpr uint8_t address[5] = {0x11, 0x22, 0x33, 0x44, 0xE1};
    constexpr uint8_t dataRate = 0x00; // 1Mbps
    constexpr uint8_t txPower = 0x03;  // -12dBm
}