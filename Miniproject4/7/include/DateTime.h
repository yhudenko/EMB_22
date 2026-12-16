#pragma once
#include <stdint.h>

struct DateTime {
    // Межі, які фізично підтримує DS1307 (регістр року зберігає 0..99)
    static constexpr uint16_t MIN_YEAR = 2000;
    static constexpr uint16_t MAX_YEAR = 2099;

    static constexpr uint8_t MONTHS_PER_YEAR = 12;
    static constexpr uint8_t DAYS_PER_WEEK = 7;
    static constexpr uint8_t MAX_DAYS_IN_MONTH = 31;
    static constexpr uint8_t HOURS_PER_DAY = 24;
    static constexpr uint8_t MINUTES_PER_HOUR = 60;
    static constexpr uint8_t SECONDS_PER_MINUTE = 60;

    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;

    const char* weekdayName() const;
    bool isValid() const;

    static uint8_t calcWeekday(uint16_t y, uint8_t m, uint8_t d);
    static bool isLeap(uint16_t y);
    static uint8_t daysInMonth(uint16_t y, uint8_t m);
};
