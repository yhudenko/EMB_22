#pragma once

struct EnvData {
    bool valid = false;        // є свіже коректне вимірювання
    bool hasHumidity = false;  // BME280 = true, BMP280 = false
    float temperature = 0.0f;  // °C
    float humidity = 0.0f;     // %RH
    float pressure = 0.0f;     // hPa
};