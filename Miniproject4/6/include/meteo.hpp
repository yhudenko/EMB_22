#pragma once

#include "config.hpp"
#include "driver/i2c_master.h"
#include "i2c.hpp"
#include "logger.hpp"

namespace meteo
{
    enum class Format
    {
        Integer,
        TwoDecimals,
    };

    enum class Unit : uint8_t
    {
        Degree,
        Percent,
        Mm
    };

    constexpr const char *unitToString(Unit unit)
    {
        switch (unit)
        {
        case Unit::Degree:
            return "°C";
        case Unit::Percent:
            return "%";
        case Unit::Mm:
            return "mm";
        }
        return "";
    }

    namespace reg
    {
        constexpr uint8_t CHIP_ID = 0xD0;    // 0x60 (R)
        constexpr uint8_t SOFT_RESET = 0xE0; // Запис 0xB6 запускає скидання (W)
        constexpr uint8_t CTRL_HUM = 0xF2;   // Налаштування оверсемплінгу вологості (R/W)
        constexpr uint8_t STATUS = 0xF3;     // біти стану вимірювання та копіювання NVM (R)
        constexpr uint8_t CTRL_MEAS = 0xF4;  // налаштування оверсемплінгу температури, тиску та режиму роботи (R/W)
        constexpr uint8_t CONFIG = 0xF5;     // час очікування, IIR-фільтр (R/W)

        constexpr uint8_t RAW_DATA = 0xF7;
        constexpr uint8_t RAW_PRESS_DATA = 0xF7; // 0xF8, 0xF9 (press_msb, press_lsb, press_xlsb);
        constexpr uint8_t RAW_TEMP_DATA = 0xFA;  // 0xFB, 0xFC (temp_msb, temp_lsb, temp_xlsb);
        constexpr uint8_t RAW_HUM_DATA = 0xFD;   // 0xFE (hum_msb, hum_lsb);

        constexpr uint8_t CAL_DATA_BLOCK1 = 0x88; // - 0xA1 (calb00 - calib25)
        constexpr uint8_t CAL_DATA_BLOCK2 = 0xE1; // - 0xE7 (0xE1 - 0xF0)
    }

    using BME280_S32_t = int32_t;
    using BME280_U32_t = uint32_t;
    using BME280_S64_t = int64_t;


    struct MeteoConfig
    {
        uint8_t tempDecimalPlaces = 0;
        uint8_t humidDecimalPlaces = 0;
        uint8_t pressureDecimalPlaces = 0;
    };

    struct CalibData
    {
        uint16_t dig_T1;
        int16_t dig_T2;
        int16_t dig_T3;
        uint16_t dig_P1;
        int16_t dig_P2;
        int16_t dig_P3;
        int16_t dig_P4;
        int16_t dig_P5;
        int16_t dig_P6;
        int16_t dig_P7;
        int16_t dig_P8;
        int16_t dig_P9;
        uint8_t dig_H1;
        uint16_t dig_H2;
        uint8_t dig_H3;
        uint16_t dig_H4;
        uint16_t dig_H5;
        int8_t dig_H6;
    };

    using EventCallback = void (*)(uint16_t intPart, uint16_t fracPart);

    // Стан доступності модуля.
    enum class Status
    {
        // Модуль не ініціалізовано або ще не було жодної вдалої операції.
        UNKNOWN,
        // Модуль відповідає, дані актуальні.
        CONNECTED,
        // Модуль не відповідає протягом кількох спроб поспіль.
        DISCONNECTED,
    };

    class MeteoHandler
    {
    public:
        void init(i2c::I2CHandler *i2cHandler, const MeteoConfig &config);
        void assignCalibDataBlock1(uint8_t *data);
        void assignCalibDataBlock2(uint8_t *data);
        void updateValues();
        BME280_S32_t BME280_compensate_T_int32(BME280_S32_t adc_T);
        BME280_U32_t BME280_compensate_P_int64(BME280_S32_t adc_P);
        BME280_U32_t bme280_compensate_H_int32(BME280_S32_t adc_H);
        int32_t getTempScaled();
        uint32_t getHumScaled();
        uint32_t getPresScaled();
        Status getStatus() const;

    private:
        static constexpr uint8_t CALIB_DATA_BLOCK1_COUNT = 26;
        static constexpr uint8_t CALIB_DATA_BLOCK2_COUNT = 7;
        // Таймаут I2C-операцій у мілісекундах (як очікує драйвер i2c_master).
        static constexpr int TIMEOUT = 500;
        // Кількість невдалих спроб поспіль, після яких модуль вважається відсутнім.
        static constexpr uint8_t MAX_ERROR_COUNT = 3;
        // Значення CHIP ID, яке повертає BME280 (0x60).
        static constexpr uint8_t CHIP_ID_VALUE = 0x60;
        // Інтервал між спробами ініціалізувати датчик, якщо він не відповідає.
        static constexpr uint16_t INIT_RETRY_INTERVAL_MS = 2000;

        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_;

        CalibData calibData_ = {};
        BME280_S32_t t_fine_;

        int32_t tempScaled_ = 0;
        uint8_t tempDecimalPlaces_ = 0;
        int32_t humidScaled_ = 0;
        uint8_t humidDecimalPlaces_ = 0;
        int32_t pressureScaled_ = 0;
        uint8_t pressureDecimalPlaces_ = 0;

        Status status_ = Status::UNKNOWN;
        uint8_t errorCount_ = 0;

        static void updateTask(void *pvParams);
        void updateLoop();
        // Виконує початкове налаштування датчика. Повертає false, якщо датчик
        // не відповідає або відповідає некоректним CHIP ID.
        bool initializeSensor();
        logger::Logger log_{"METEO", logger::LogLevel::ERRORS};
    };
}