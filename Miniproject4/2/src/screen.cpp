/*
 * How Adafruit_SSD1306 works:
 *   All drawing functions (print, drawRect, fillRect...) only modify the FRAME
 *   In the ESP32's MEMORY, there is a 1 KB array, with one bit per pixel. Nothing changes on the screen
 *   until you call `display.display()`: it sends the entire frame over I2C.
 *   Therefore, the order is always: `clearDisplay()` -> draw everything -> `display()`.
 *   The screen does not flicker: it immediately receives the finished image.
 *
 *   Adafruit_SSD1306—driver (commands for the SSD1306 chip, sending the frame).
 *   Adafruit GFX—graphics (letters, lines, rectangles). The same division into
 *   “driver” and “graphics” as in the custom display.c from les_4_4.
 *
 * Screen layout (y - pixels from the top):
 *    0  Sat 14.02.2026          date, centered
 *    9  ----------------        line
 *   12  15:33 :59               HH:MM x3 bold, :SS x2
 *   37  [=========      ]       seconds progress bar
 *   46  T: 23.4°C  RH: 45%
 *   56  P: 1013 hPa
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include "app_config.h"
#include "i2c_bus.h"
#include "rtc_clock.h"
#include "screen.h"

namespace {

constexpr int     CHAR_WIDTH    = 6;
constexpr int     CHAR_HEIGHT   = 7;
constexpr uint8_t DEGREE_SYMBOL = 0xF8;

// -1: The module does not have a separate RESET pin. The library will allocate a frame (1 KB) in the `begin()` function.
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

int measure_text_width(const char *text, int size)
{
    return (static_cast<int>(strlen(text)) * CHAR_WIDTH - 1) * size;
}

void draw_text(int x, int y, const char *text, int size, bool bold)
{
    display.setTextSize(size);
    display.setCursor(x, y);
    display.print(text);
    if (bold) {
        display.setCursor(x + 1, y);
        display.print(text);
    }
}

void draw_date(const DateTime &now)
{
    char text[24];
    format_date(text, sizeof text, now);
    draw_text((SCREEN_WIDTH - measure_text_width(text, 1)) / 2, 0, text, 1, false);
}

void draw_time(const DateTime &now)
{
    char hours_minutes[8], seconds[8];
    snprintf(hours_minutes, sizeof hours_minutes, "%02d:%02d", now.hour(), now.minute());
    snprintf(seconds, sizeof seconds, ":%02d", now.second());

    constexpr int big = 3, small = 2, gap = 4, top = 12;
    const int big_width = measure_text_width(hours_minutes, big);
    const int x = (SCREEN_WIDTH - big_width - gap - measure_text_width(seconds, small)) / 2;   // all centered

    draw_text(x, top, hours_minutes, big, true);
    draw_text(x + big_width + gap, top + (big - small) * CHAR_HEIGHT, seconds, small, false);
}

void draw_seconds_bar(int seconds)
{
    constexpr int y = 37, height = 5, inner_width = SCREEN_WIDTH - 4;
    display.drawRect(0, y, SCREEN_WIDTH, height, SSD1306_WHITE);
    display.fillRect(2, y + 2, inner_width * seconds / 59, height - 4, SSD1306_WHITE);
}

void draw_weather(const WeatherData &data)
{
    char text[24];
    const bool valid = has_weather_data(data);
    display.setTextSize(1);

    display.setCursor(0, 46);
    if (valid) snprintf(text, sizeof text, "T: %.1f", data.temperature_c);
    else       snprintf(text, sizeof text, "T: --.-");
    display.print(text);
    display.write(DEGREE_SYMBOL);
    if (valid) snprintf(text, sizeof text, "C  RH: %.0f%%", data.humidity_percent);
    else       snprintf(text, sizeof text, "C  RH: --%%");
    display.print(text);

    display.setCursor(0, 56);
    if (valid) snprintf(text, sizeof text, "P: %.0f hPa", data.pressure_hpa);
    else       snprintf(text, sizeof text, "P: ---- hPa");
    display.print(text);
}

void draw_rtc_error()
{
    draw_text(0, 12, "DS1307 ERROR", 1, true);
    draw_text(0, 24, "check wiring / 5V", 1, false);
}

bool found = false;   // the display is configured
bool started = false;   // the display is started

bool is_display_present() {
    /*
     * begin() does NOT check that the display answers, so the presence check is ours.
     * begin() allocates a frame in memory and sends configuration commands to the display:
     * size 128x64, enable the built-in voltage converter
     * (SSD1306_SWITCHCAPVCC—without it, the screen is black), contrast, power on.
     * These are the same ~25 commands as in the custom driver from les_4_4.
     * The last false: do not call Wire.begin() again, the bus is already started in setup()
     */
    if (!is_i2c_device_present(OLED_ADDRESS)) 
    {
        found = false;
        log_e("SSD1306 not found at 0x%02X", OLED_ADDRESS);
        return;
    } else {
        found = true;
    }
    return found;
}

void start_display()
{
    if(!is_display_present()) {
        return;
    }

    if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, true, false)) {
        started = false;
        return;   // no memory for the frame
    }
    started = true;

    display.cp437(true);
    display.setTextColor(SSD1306_WHITE);
    display.clearDisplay();
    display.display();
}


}  // namespace

void init_screen()
{
    start_display();
}

void update_screen(bool time_valid, const DateTime &now, const WeatherData &weather)
{
    if(!started && !found) {
        start_display();
    }

    if (!is_display_present()) {
        started = false;
    }

    display.clearDisplay();         // 1. Clear frame in memory
    if (time_valid) {               // 2. Draw all
        draw_date(now);
        display.drawFastHLine(0, 9, SCREEN_WIDTH, SSD1306_WHITE);
        draw_time(now);
        draw_seconds_bar(now.second());
    } else {
        draw_rtc_error();
    }
    draw_weather(weather);
    display.display();              // 3. send complete frame to display
}
