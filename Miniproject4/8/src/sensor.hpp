// Датчик BME280 (бібліотека Adafruit). Немає датчика: решта працює, повернувся: запускається сам
#pragma once
#include <stdint.h>
#include <Adafruit_BME280.h>

struct Reading {
    float temperatureC;
    float humidityPct;
    float pressureHpa;
};

class WeatherSensor {
public:
    enum class Change : uint8_t { None, Started, Lost, BadData };

    /// Раз на період: шукає, запускає або міряє. true = у out свіжі дані.
    bool poll(Reading &out);

    Change lastChange() const { return change_; }
    uint8_t address() const { return address_; }

private:
    bool findAddress();
    bool start();
    void lose(Change why);
    static bool plausible(const Reading &r);

    Adafruit_BME280 bme_;
    bool found_ = false;
    bool started_ = false;
    uint8_t address_ = 0;
    Change change_ = Change::None;
};
