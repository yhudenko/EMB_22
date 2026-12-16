#pragma once

// #include "driver/i2c_master.h"
#include <time.h>
#include "i2c.hpp"
#include "logger.hpp"

namespace rtc
{
    uint8_t valueToBcd(uint8_t value);

    // Стан доступності модуля RTC.
    enum class Status
    {
        // Модуль не ініціалізовано або ще не було жодної вдалої операції.
        UNKNOWN,
        // Модуль відповідає, дані актуальні.
        CONNECTED,
        // Модуль не відповідає протягом кількох спроб поспіль.
        DISCONNECTED,
    };

    struct DateTime
    {
        uint8_t hours;
        uint8_t minutes;
        uint8_t seconds;
        uint8_t day;
        uint8_t month;
        uint8_t year;
    };

    class RTCHandler //: public baseI2CDev
    {
    public:
        void init(i2c::I2CHandler *i2cHandler);
        void resetAndRun();
        void update();
        void setTime(uint8_t *data); // DateTime
        Status getStatus() const;
        // Чи системний час уже був встановлений (синхронізацією або вручну).
        bool isSystemTimeSet() const;
        // Переносить час, прочитаний з модуля, у системний час.
        void syncSystemTime();

    private:
        // Таймаут I2C-операцій у мілісекундах (як очікує драйвер i2c_master).
        static constexpr int TIMEOUT = 500;
        // Кількість невдалих спроб поспіль, після яких модуль вважається відсутнім.
        static constexpr uint8_t MAX_ERROR_COUNT = 3;

        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_;
        uint8_t secondsAddr_ = 0x00;
        DateTime time_;
        time_t systemTime_;
        Status status_ = Status::UNKNOWN;
        uint8_t errorCount_ = 0;
        bool systemTimeSet_ = false;
        logger::Logger log_{"RTC", logger::LogLevel::SILENT};
    };
}