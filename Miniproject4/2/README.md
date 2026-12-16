# I²C clock with weather (Arduino, ESP32-S3)

A clock on a DS1307 real-time clock with temperature, humidity and pressure from a BME280,
shown on an SSD1306 OLED and duplicated to the log. Homework 4.4, Arduino version.

```
 Mon 07.12.2026
 ─────────────────────
  16:45 :07
 [██████████         ]
 T: 12.6°C  RH: 58%
 P: 1028 hPa
```

## Features

- Date, time (`HH:MM` large and bold, `:SS` smaller) and a seconds progress bar.
- Temperature (°C), relative humidity (%RH) and pressure (hPa) from the BME280.
- The screen and the log update once per second, without `delay()`.
- Every frame is also written to the log:
  ```
  [ 20310][I][main.cpp:26] log_values(): Mon 07.12.2026 16:38:50 | T: 12.6 C  RH: 58 %  P: 1028 hPa
  ```
- The modules are independent. If a device is missing or disconnected, the others keep working:
  no DS1307 → `DS1307 ERROR` instead of the clock; no BME280 → dashes instead of values;
  no display → the log still runs. A device that is connected later is picked up and configured
  again automatically.

## Hardware

| Part | Board | I²C address |
|---|---|---|
| ESP32-S3 | 4D Systems gen4-ESP32 16 MB (ESP32S3-R8N16) | — |
| RTC | DS1307 module (Tiny RTC) | `0x68` |
| Sensor | BME280 module | `0x76` or `0x77` |
| Display | SSD1306 OLED 128×64 | `0x3C` |

All three devices share one I²C bus at 100 kHz (the DS1307 does not support more).

### Wiring

| Signal | ESP32-S3 | DS1307 | BME280 | SSD1306 |
|---|---|---|---|---|
| SDA | GPIO8 | SDA | SDA | SDA |
| SCL | GPIO9 | SCL | SCL | SCL |
| Power | — | **5V** | 3V3 | 3V3 |
| GND | GND | GND | GND | GND |

**DS1307 notes:**
- The DS1307 needs **5 V**. At 3.3 V it treats the supply as a power failure and turns off its I²C interface.
- The module's pull-up resistors to 5 V (R2, R3) must be removed, and the bus pulled up with
  4.7 kΩ to **3.3 V**: ESP32 pins are not 5 V tolerant.
- For a CR2032 (non-rechargeable) battery remove D1 and R4 and short R6, otherwise the module
  tries to charge the battery.

**BME280:** the address depends on the SDO pin (GND → `0x76`, 3V3 → `0x77`); the program tries both.
A BMP280 (chip ID `0x58`) is not supported: it has no humidity sensor.

## Build and upload

[PlatformIO](https://platformio.org/) is required. Libraries are downloaded automatically
(see `lib_deps` in `platformio.ini`): RTClib, Adafruit BME280, Adafruit SSD1306, Adafruit GFX.

```bash
pio run -t upload -t monitor
```

The monitor runs at 115200 baud. Close any open monitor before uploading, otherwise the upload
fails with "port is busy".

## Setting the time

When the program starts and finds the DS1307 stopped, it writes the **build time** of the firmware
into it. After that the clock runs on its own battery and keeps the time across resets.

To set the time again:

1. Remove the battery and power from the DS1307 module for a few seconds — the clock stops.
2. Put the battery back, then rebuild and upload right away:
   ```bash
   pio run -t clean && pio run -t upload
   ```
   `clean` is needed because `__DATE__`/`__TIME__` is the compile time of `rtc_clock.cpp`:
   if the file is not recompiled, the old time is used.

The clock is a few seconds behind (the upload time). The DS1307 has no drift correction:
its accuracy depends on the crystal on the module.

## Project structure

| File | Purpose |
|---|---|
| `src/main.cpp` | `setup()` / `loop()`: one timer, once per second reads the clock and the sensor, updates the screen and the log |
| `src/app_config.h` | Pins, I²C addresses, update period, screen size |
| `src/i2c_bus.h` | `is_i2c_device_present()` — checks that a device answers on the bus |
| `src/rtc_clock.h/.cpp` | DS1307: start, read the time, date/time formatting |
| `src/weather_sensor.h/.cpp` | BME280: search, configuration, reading; `WeatherData` (NAN = no data) |
| `src/screen.h/.cpp` | SSD1306: screen layout and drawing |

## Design notes

- **No `delay()`.** `has_timer_elapsed()` compares `millis()` with the last trigger time;
  `loop()` never stops.
- **One rhythm for the screen and the log.** They are driven by their own 1 s timer, not by the
  clock, so a missing clock does not freeze the weather.
- **Every access checks the device.** Libraries do not report I²C errors (a missing BME280 reads as
  garbage, `display.begin()` does not check the display at all), so each module calls
  `is_i2c_device_present()` before talking to its device.
- **NAN means "no data".** `WeatherData` has no separate `valid` flag; `has_weather_data()` checks the
  values themselves.
