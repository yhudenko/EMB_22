#include "util/DateTime.h"

#include <stdio.h>

namespace datetime {
namespace {

bool isLeapYear(uint16_t y)
{
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

uint8_t daysInMonth(uint16_t year, uint8_t month)
{
    static const uint8_t kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year)) return 29;
    return kDays[month - 1];
}

// Reads exactly `digits` decimal digits.
bool readNumber(const char*& p, uint8_t digits, uint16_t& out)
{
    out = 0;
    for (uint8_t i = 0; i < digits; ++i, ++p) {
        if (*p < '0' || *p > '9') return false;
        out = static_cast<uint16_t>(out * 10 + (*p - '0'));
    }
    return true;
}

bool expect(const char*& p, char c)
{
    if (*p != c) return false;
    ++p;
    return true;
}

}  // namespace

bool isValid(const DateTime& dt)
{
    return dt.year >= 2000 && dt.year <= 2099 &&
           dt.month >= 1 && dt.month <= 12 &&
           dt.day >= 1 && dt.day <= daysInMonth(dt.year, dt.month) &&
           dt.hour < 24 && dt.minute < 60 && dt.second < 60;
}

uint8_t dayOfWeek(uint16_t year, uint8_t month, uint8_t day)
{
    // Sakamoto's algorithm: 0 = Sunday
    static const uint8_t kOffsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 3) year -= 1;
    const auto w = static_cast<uint8_t>(
        (year + year / 4 - year / 100 + year / 400 + kOffsets[month - 1] + day) % 7);
    return w == 0 ? 7 : w;
}

const char* dayName(uint8_t dow)
{
    static const char* const kNames[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    return (dow >= 1 && dow <= 7) ? kNames[dow - 1] : "---";
}

bool parse(const char* date, const char* time, DateTime& out)
{
    if (date == nullptr || time == nullptr) return false;

    uint16_t y, mo, d, h, mi, s;
    const char* p = date;
    if (!readNumber(p, 4, y) || !expect(p, '-') || !readNumber(p, 2, mo) ||
        !expect(p, '-') || !readNumber(p, 2, d) || *p != '\0') {
        return false;
    }
    p = time;
    if (!readNumber(p, 2, h) || !expect(p, ':') || !readNumber(p, 2, mi) ||
        !expect(p, ':') || !readNumber(p, 2, s) || *p != '\0') {
        return false;
    }

    DateTime dt;
    dt.year = y;
    dt.month = static_cast<uint8_t>(mo);
    dt.day = static_cast<uint8_t>(d);
    dt.hour = static_cast<uint8_t>(h);
    dt.minute = static_cast<uint8_t>(mi);
    dt.second = static_cast<uint8_t>(s);
    if (!isValid(dt)) return false;

    dt.dayOfWeek = dayOfWeek(dt.year, dt.month, dt.day);
    out = dt;
    return true;
}

void formatDate(const DateTime& dt, char* buf, size_t size)
{
    snprintf(buf, size, "%04u-%02u-%02u", dt.year, dt.month, dt.day);
}

void formatTime(const DateTime& dt, char* buf, size_t size)
{
    snprintf(buf, size, "%02u:%02u:%02u", dt.hour, dt.minute, dt.second);
}

}  // namespace datetime
