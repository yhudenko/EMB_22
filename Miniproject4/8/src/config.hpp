// Усі піни, адреси й числа в одному місці. Розводка: map.svg
#pragma once
#include <stdint.h>

namespace Config {
    // Шина I2C: екран і датчик на одних дротах
    constexpr uint8_t SDA_PIN = 10;
    constexpr uint8_t SCL_PIN = 3;
    constexpr uint32_t I2C_HZ = 100000;     // DS1307, який буде на цій шині далі, уміє лише 100 кГц
    constexpr uint16_t I2C_TIMEOUT_MS = 20; // один раз для всіх викликів Wire

    // Датчик BME280: 0x76 = SDO на землі, 0x77 = SDO на живленні
    constexpr uint8_t BME_ADDRESSES[] = {0x76, 0x77};
    constexpr uint8_t BME_CHIP_ID_REG = 0xD0;
    constexpr uint8_t BME280_CHIP_ID = 0x60;

    // Робочий діапазон з даташита BME280: усе поза ним вважаю збоєм читання
    constexpr float T_MIN_C = -40.0F, T_MAX_C = 85.0F;
    constexpr float H_MIN_PCT = 0.0F, H_MAX_PCT = 100.0F;
    constexpr float P_MIN_HPA = 300.0F, P_MAX_HPA = 1100.0F;

    // Екран SSD1306 128 × 64: клітинки 8 × 8 px, 16 по ширині, 8 по висоті
    constexpr uint8_t OLED_ADDRESS = 0x3C;
    constexpr uint8_t ROW_COUNT = 3;
    constexpr uint8_t ROW_TILE_Y[ROW_COUNT] = {0, 3, 6}; // рядок = 2 клітинки у висоту
    constexpr uint8_t ROW_TILE_HEIGHT = 2;
    constexpr uint8_t VALUE_TILE_X = 6; // числа з x = 48 px, найдовший підпис «Волог.» = 48 px
    constexpr uint8_t SCREEN_TILES_WIDE = 16;
    constexpr uint8_t SCREEN_WIDTH_PX = 128;
    constexpr uint8_t TILE_PX = 8;

    constexpr uint32_t PERIOD_MS = 1000;
}
