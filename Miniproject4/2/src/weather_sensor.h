#pragma once
/*
 * BME280 sensor: temperature, humidity, pressure.
 */
#include <math.h>

struct WeatherData {
    float temperature_c    = NAN;
    float humidity_percent = NAN;
    float pressure_hpa     = NAN;
};

inline bool has_weather_data(const WeatherData &data)
{
    return !isnan(data.temperature_c) && !isnan(data.humidity_percent) && !isnan(data.pressure_hpa);
}

// Find and configure the sensor. Errors go to the log
void init_weather_sensor();

WeatherData read_weather_sensor();
