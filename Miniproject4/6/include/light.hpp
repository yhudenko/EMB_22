#pragma once

#include "i2c.hpp"
#include "logger.hpp"

namespace light
{
    namespace cmd
    {
        constexpr uint8_t POWER_DOWN = 0x00;
        constexpr uint8_t POWER_ON = 0x01;
        constexpr uint8_t RESET = 0x07;
        constexpr uint8_t CONTINUOUS_HIGH_RES_MODE = 0x10;
        constexpr uint8_t CONTINUOUS_HIGH_RES_MODE_2 = 0x11;
        constexpr uint8_t CONTINUOUS_LOW_RES_MODE = 0x13;
        constexpr uint8_t ONE_TIME_HIGH_RES_MODE = 0x20;
        constexpr uint8_t ONE_TIME_HIGH_RES_MODE_2 = 0x21;
        constexpr uint8_t ONE_TIME_LOW_RES_MODE = 0x23;
    }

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

    class LightHandler
    {
    public:
        void init(i2c::I2CHandler *i2cHandler);
        bool sendCommand(uint8_t cmd);
        static void updateValueTask(void *pvParams);
        void updateValueLoop();
        uint32_t getValue() const;
        Status getStatus() const;

    private:
        // Виконує початкове налаштування датчика. Повертає false, якщо датчик
        // не відповідає.
        bool initializeSensor();
        // Читає поточне значення освітленості. Повертає false, якщо читання
        // не вдалося.
        bool readValue();
        static constexpr int I2C_TIMEOUT = 500;
        // Кількість невдалих спроб поспіль, після яких модуль вважається відсутнім.
        static constexpr uint8_t MAX_ERROR_COUNT = 3;
        // Інтервал між спробами ініціалізувати датчик, якщо він не відповідає.
        static constexpr uint16_t INIT_RETRY_INTERVAL_MS = 2000;

        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_ = nullptr;
        uint32_t value_ = 0;
        Status status_ = Status::UNKNOWN;
        uint8_t errorCount_ = 0;
        logger::Logger log_{"LIGHT", logger::LogLevel::ERRORS};
    };
}