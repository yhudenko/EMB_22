// ═══════════════════════════════════════════════════════════════════════════
// Міні-проєкт 4 · мінімальний рівень: метеостанція
// Плата: YD-ESP32-S3 (ESP32-S3-WROOM-1-N16R8) · PlatformIO · Arduino framework
//
// Раз на секунду: температура, вологість, тиск з BME280 → рядок у консоль і екран SSD1306.
// Файли: config.hpp — піни, адреси, числа · bus — дрібні операції I2C ·
//        sensor — датчик BME280 · screen — екран
// ═══════════════════════════════════════════════════════════════════════════
#include <Arduino.h>
#include <Wire.h>
#include "config.hpp"
#include "screen.hpp"
#include "sensor.hpp"

namespace {
    WeatherSensor sensor;
    Screen screen;

    Reading latest{};
    bool haveReading = false;

    // Дані й консоль. Про зміну стану датчика пишу один раз, рядок збираю цілком і шлю одним println
    void updateInfo() {
        haveReading = sensor.poll(latest);

        switch (sensor.lastChange()) {
            case WeatherSensor::Change::Started:
                Serial.printf("датчик: BME280 на 0x%02X запущено\n", sensor.address());
                break;
            case WeatherSensor::Change::Lost:
                Serial.println("датчик: зник з шини, шукаю на 0x76 і 0x77");
                break;
            case WeatherSensor::Change::BadData:
                Serial.println("датчик: дані поза межами (nan), запускаю заново");
                break;
            case WeatherSensor::Change::None:
                break;
        }

        char line[64];
        if (haveReading) {
            snprintf(line, sizeof(line), "T = %.1f °C   H = %.1f %%   P = %.1f гПа",
                     latest.temperatureC, latest.humidityPct, latest.pressureHpa);
            //Serial.printf("датчик: BME280 на 0x%02X запущено\n", sensor.address());
        } else {
            snprintf(line, sizeof(line), "T · H · P: датчика немає");
        }
        Serial.println(line);
    }

    // Екран лише показує вже прочитане
    void updateScreen() {
        if (haveReading) screen.showReading(latest);
        else screen.showMessage("Датчик BME280", "шукаю...");
    }
}

void setup() {
    Serial.begin(115200);
    const uint32_t start = millis();
    while (!Serial && millis() - start < 3000) {} // рідний USB: чекаю монітор до 3 с

    Wire.begin(Config::SDA_PIN, Config::SCL_PIN);
    Wire.setClock(Config::I2C_HZ);
    Wire.setTimeOut(Config::I2C_TIMEOUT_MS);

    Serial.println("Метеостанція МП-4 · збірка " __DATE__ " " __TIME__); // дата й час компіляції
}

void loop() {
    static uint32_t last = 0;
    if (millis() - last < Config::PERIOD_MS) return;
    last = millis();

    updateInfo();
    updateScreen();
}
