#include "ui/Display.h"

#include <GyverOLED.h>
#include <stdio.h>

#include "AppConfig.h"

namespace {

GyverOLED<SSD1306_128x64, OLED_BUFFER> oled(cfg::kOledAddress);

constexpr int kCharWidth = 6;  // 5 px glyph + 1 px spacing at scale 1

// Battery icon: body 15x8 px + 2x4 px terminal, followed by "100%".
constexpr int kBatX = 84;
constexpr int kBatY = 0;
constexpr int kBatW = 15;
constexpr int kBatH = 8;
constexpr int kBatInnerW = kBatW - 4;  // 1 px border + 1 px gap on each side
constexpr int kBatTextX = 128 - 4 * kCharWidth;

constexpr int kSeparatorY = 9;
constexpr int kDateY = 12;
constexpr int kTempY = 24;
constexpr int kHumY = 44;
constexpr int kPresY = 54;

// Rounds a value with 2 implied decimals to 1 decimal: 2346 -> 235 (23.5).
int32_t roundCentiToDeci(int32_t v)
{
    return (v >= 0 ? v + 5 : v - 5) / 10;
}

}  // namespace

bool Display::begin()
{
    if (!_bus.probe(cfg::kOledAddress)) return false;

    I2cBus::ExclusiveAccess access(_bus);
    oled.init();             // calls Wire.begin() internally
    access.restoreClock();
    oled.textMode(BUF_ADD);  // text must not erase graphics drawn nearby
    oled.clear();
    oled.update();
    return true;
}

bool Display::render(const SystemSnapshot& s)
{
    if (!_bus.probe(cfg::kOledAddress)) return false;

    oled.clear();  // buffer only, no bus traffic
    oled.setScale(1);
    drawClock(s.clock);
    drawBattery(s.battery);
    oled.fastLineH(kSeparatorY, 0, 127);
    drawEnvironment(s.env);

    I2cBus::ExclusiveAccess access(_bus);
    oled.update();
    return true;
}

void Display::drawClock(const ClockReading& clock)
{
    char buf[20];
    oled.setCursorXY(0, 0);
    if (clock.present && clock.valid) {
        datetime::formatTime(clock.time, buf, sizeof(buf));
        oled.print(buf);

        char date[12];
        datetime::formatDate(clock.time, date, sizeof(date));
        snprintf(buf, sizeof(buf), "%s %s", datetime::dayName(clock.time.dayOfWeek), date);
        oled.setCursorXY(0, kDateY);
        oled.print(buf);
    } else {
        oled.print("--:--:--");
        oled.setCursorXY(0, kDateY);
        oled.print(clock.present ? "RTC: time not set" : "RTC not found");
    }
}

void Display::drawBattery(const BatteryReading& battery)
{
    // Body outline and terminal
    oled.rect(kBatX, kBatY, kBatX + kBatW - 1, kBatY + kBatH - 1, OLED_STROKE);
    oled.rect(kBatX + kBatW, kBatY + 2, kBatX + kBatW + 1, kBatY + kBatH - 3, OLED_FILL);

    char buf[6];
    if (battery.valid) {
        const int fillW = battery.percent * kBatInnerW / 100;
        if (fillW > 0) {
            oled.rect(kBatX + 2, kBatY + 2, kBatX + 2 + fillW - 1, kBatY + kBatH - 3, OLED_FILL);
        }
        snprintf(buf, sizeof(buf), "%3u%%", static_cast<unsigned>(battery.percent));
    } else {
        snprintf(buf, sizeof(buf), " --%%");
    }
    oled.setCursorXY(kBatTextX, kBatY);
    oled.print(buf);
}

void Display::drawEnvironment(const EnvReading& env)
{
    if (!env.valid) {
        oled.setCursorXY(0, kTempY + 4);
        oled.print("BME280 not found");
        return;
    }

    char buf[24];

    const int32_t t = roundCentiToDeci(env.temperature_cC);
    const long tAbs = t < 0 ? -t : t;
    snprintf(buf, sizeof(buf), "%s%ld.%ld C", t < 0 ? "-" : "", tAbs / 10, tAbs % 10);
    oled.setScale(2);
    oled.setCursorXY(0, kTempY);
    oled.print(buf);
    oled.setScale(1);

    const unsigned long h = (env.humidity_cPct + 5) / 10;
    snprintf(buf, sizeof(buf), "Hum: %lu.%lu %%", h / 10, h % 10);
    oled.setCursorXY(0, kHumY);
    oled.print(buf);

    const unsigned long p = (env.pressure_Pa + 5) / 10;  // 0.1 hPa
    snprintf(buf, sizeof(buf), "Prs: %lu.%lu hPa", p / 10, p % 10);
    oled.setCursorXY(0, kPresY);
    oled.print(buf);
}
