#pragma once

#include <stdint.h>
#include "stm32f4xx_hal.h"

// STM32F411CE (512 KB) flash layout:
//   Sector 0..3 : 16 KB each  (0x08000000 - 0x0800FFFF)  <- program code
//   Sector 4    : 64 KB       (0x08010000 - 0x0801FFFF)
//   Sector 5..7 : 128 KB each (0x08020000 - 0x0807FFFF)
// Use the LAST sector for settings so we never erase our own firmware.
#define SETTINGS_FLASH_SECTOR FLASH_SECTOR_7
#define SETTINGS_FLASH_ADDR   0x08060000UL

typedef struct {
    char Parameter1;      // 1 byte
    uint8_t Parameter2;   // 1 byte
    uint16_t Parameter3;  // 2 bytes
    uint32_t Parameter4;  // 4 bytes
} tpSettings;

static_assert(sizeof(tpSettings) % 4 == 0, "tpSettings size must be a multiple of 4 bytes");

#define SETTINGS_WORDS (sizeof(tpSettings) / 4)

static inline void FLASH_ReadSettings(tpSettings *s)
{
    const volatile uint32_t *src = (const volatile uint32_t *)SETTINGS_FLASH_ADDR;
    uint32_t *dst = (uint32_t *)s;
    for (uint32_t i = 0; i < SETTINGS_WORDS; i++) {
        dst[i] = src[i];
    }
}

static inline HAL_StatusTypeDef FLASH_WriteSettings(const tpSettings *s)
{
    HAL_StatusTypeDef status;

    HAL_FLASH_Unlock();

    // Clear stale error flags, otherwise erase/program may fail
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);

    FLASH_EraseInitTypeDef eraseInit = {};
    uint32_t sectorError = 0;
    eraseInit.TypeErase = FLASH_TYPEERASE_SECTORS;
    eraseInit.VoltageRange = FLASH_VOLTAGE_RANGE_3;  // 2.7 - 3.6 V
    eraseInit.Sector = SETTINGS_FLASH_SECTOR;
    eraseInit.NbSectors = 1;

    status = HAL_FLASHEx_Erase(&eraseInit, &sectorError);
    if (status == HAL_OK) {
        const uint32_t *src = (const uint32_t *)s;
        for (uint32_t i = 0; i < SETTINGS_WORDS; i++) {
            status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, SETTINGS_FLASH_ADDR + i * 4, src[i]);
            if (status != HAL_OK) break;
        }
    }

    HAL_FLASH_Lock();
    return status;
}
