#include <Arduino.h>
#include <Wire.h>
#include "app_config.h"
#include "rtc_clock.h"
#include "weather_sensor.h"
#include "screen.h"

namespace {

bool has_timer_elapsed(uint32_t &last_ms, uint32_t period_ms)
{
    if (millis() - last_ms < period_ms) return false;
    last_ms += period_ms;
    return true;
}

void log_values(bool time_valid, const DateTime &now, const WeatherData &data)
{
    char date[24] = "RTC ERROR", time[12] = "--:--:--";
    if (time_valid) {
        format_date(date, sizeof date, now);   // тот же формат, что на экране
        format_time(time, sizeof time, now);
    }
    if (has_weather_data(data)) {
        log_i("%s %s | T: %.1f C  RH: %.0f %%  P: %.0f hPa",
              date, time, data.temperature_c, data.humidity_percent, data.pressure_hpa);
    } else {
        log_i("%s %s | T: --.- C  RH: -- %%  P: ---- hPa", date, time);
    }
}

}  // namespace

void setup()
{
    Serial.begin(115200);

    Wire.begin(I2C_PIN_SDA, I2C_PIN_SCL, I2C_FREQUENCY_HZ);

    // Errors do not stop the program: whatever is found works; the rest
    // is displayed as dashes or an error message. A device missing at startup
    // is picked up by its module as soon as it is connected
    init_screen();
    init_rtc_clock();
    init_weather_sensor();
}

void loop()
{
    static uint32_t last_update_ms = millis();

    // Once per second: read the clock and sensor, display the values, and log them.
    // This timer sets the rhythm, not the clock: each module simply outputs data
    // and handles its own failures, so the others are not dependent on it
    if (has_timer_elapsed(last_update_ms, UPDATE_PERIOD_MS)) {
        DateTime now;
        const bool time_valid = read_rtc_time(now);
        const WeatherData weather = read_weather_sensor();
        update_screen(time_valid, now, weather);
        log_values(time_valid, now, weather);
    }
}
