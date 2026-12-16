#pragma once
/*
 * DS1307 real-time clock (address 0x68) + date and time formatting.
 */
#include <stddef.h>
#include <RTClib.h>      // DateTime type: year, month, day, hours, minutes, seconds

// Start the clock with the build time if it is stopped. Errors go to the log
void init_rtc_clock();

// Current time into now. false - the clock does not answer or is stopped (now is unchanged)
bool read_rtc_time(DateTime &now);

// "Sat 14.02.2026" and "15:33:59". size is the buffer size; nothing more will be written
void format_date(char *text, size_t size, const DateTime &now);
void format_time(char *text, size_t size, const DateTime &now);
