#pragma once

#include <stddef.h>
#include <stdint.h>

struct DateTime {
    uint16_t year = 2000;   // 2000..2099
    uint8_t month = 1;      // 1..12
    uint8_t day = 1;        // 1..31
    uint8_t hour = 0;       // 0..23
    uint8_t minute = 0;     // 0..59
    uint8_t second = 0;     // 0..59
    uint8_t dayOfWeek = 6;  // 1 = Monday ... 7 = Sunday
};

namespace datetime {

bool isValid(const DateTime& dt);  // checks date/time fields (not dayOfWeek)
uint8_t dayOfWeek(uint16_t year, uint8_t month, uint8_t day);  // 1 = Mon .. 7 = Sun
const char* dayName(uint8_t dayOfWeek);                         // "Mon".."Sun"

// date = "YYYY-MM-DD", time = "HH:MM:SS"; fills dayOfWeek.
bool parse(const char* date, const char* time, DateTime& out);

void formatDate(const DateTime& dt, char* buf, size_t size);  // "YYYY-MM-DD"
void formatTime(const DateTime& dt, char* buf, size_t size);  // "HH:MM:SS"

}  // namespace datetime
