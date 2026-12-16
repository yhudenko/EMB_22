#pragma once
/*
 * Screen OLED SSD1306 128x64.
 */
#include <RTClib.h>
#include "weather_sensor.h"

// Configure the display. Errors go to the log
void init_screen();

// Draw the entire frame. time_valid = false -> displays an error message instead of the clock
void update_screen(bool time_valid, const DateTime &now, const WeatherData &weather);
