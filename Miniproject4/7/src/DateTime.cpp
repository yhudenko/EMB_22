#include "DateTime.h"

const char* DateTime::weekdayName() const
{
    static const char* const names[] = {"???", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    return names[(weekday >= 1 && weekday <= DAYS_PER_WEEK) ? weekday : 0];
}

// Алгоритм Sakamoto. Повертає 1=Mon;7=Sun
uint8_t DateTime::calcWeekday(uint16_t y, uint8_t m, uint8_t d)
{
    static const uint8_t t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) {
        y -= 1;
    }
    uint8_t w = (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % DAYS_PER_WEEK;  // 0=Sun
    return (w == 0) ? 7 : w;
}

bool DateTime::isLeap(uint16_t y)
{
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

uint8_t DateTime::daysInMonth(uint16_t y, uint8_t m)
{
    static const uint8_t d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > MONTHS_PER_YEAR) {
        return 0;
    }
    return (m == 2 && isLeap(y)) ? 29 : d[m - 1];
}

bool DateTime::isValid() const
{
    return year >= MIN_YEAR && year <= MAX_YEAR && month >= 1 && month <= MONTHS_PER_YEAR && day >= 1 && day <= daysInMonth(year, month) && hour < HOURS_PER_DAY && minute < MINUTES_PER_HOUR && second < SECONDS_PER_MINUTE;
}