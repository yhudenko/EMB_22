#include <Arduino.h>
#include "app_config.h"
#include "i2c_bus.h"
#include "rtc_clock.h"

namespace {
RTC_DS1307 rtc;

const char *const WEEKDAY_NAMES[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
}

void init_rtc_clock()
{
    // begin() creates the library's I2C object even when the DS1307 does not answer,
    // so read_rtc_time() starts working as soon as the clock is connected later
    if (!rtc.begin(&Wire)) {
        log_e("DS1307 not found (check wiring and 5V power)");
        return;
    }
    if (!rtc.isrunning()) {
        log_w("DS1307 was stopped, setting build time %s %s", __DATE__, __TIME__);
        rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }
}

bool read_rtc_time(DateTime &now)
{
    /*
     * now() does not report I2C errors: without the DS1307 it returns garbage.
     * So first check that the clock answers. isrunning() == false means the CH bit
     * is set: the clock was reset without a battery and stands still - its time is not real.
     */
    if (!is_i2c_device_present(RTC_ADDRESS) || !rtc.isrunning()) return false;

    /*
     * `now()` reads 7 registers from the DS1307 in a single packet and converts the numbers from BCD
     * (two decimal digits in half-bytes: 0x59 = 59) to standard format.
     */
    now = rtc.now();
    return true;
}

/*
 * snprintf never writes more than size bytes—this is a buffer overflow protection mechanism.
 * %02d: a number with at least 2 digits; any missing digits on the left are padded with zeros (7 -> “07”).
 */
void format_date(char *text, size_t size, const DateTime &now)
{
    snprintf(text, size, "%s %02d.%02d.%04d",
             WEEKDAY_NAMES[now.dayOfTheWeek()], now.day(), now.month(), now.year());
}

void format_time(char *text, size_t size, const DateTime &now)
{
    snprintf(text, size, "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
}
