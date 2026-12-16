#include "sensor.hpp"
#include <Wire.h>
#include "bus.hpp"
#include "config.hpp"

// Два прапорці: не знайдено → шукаємо адресу, знайдено → запускаємо, запущено → міряємо.
// Будь-який збій скидає прапорці, і наступний виклик починає спочатку.
bool WeatherSensor::poll(Reading &out) {
    change_ = Change::None;

    if (!busPresent(address_)) {
        lose(Change::Lost);
        return false;
    }

    if (!found_ && !findAddress()) return false;
    if (!started_ && !start()) {
        lose(Change::Lost);
        return false;
    }

    // Forced: один вимір усіх трьох величин, потім сон. Числа з одного виміру, датчик менше гріється
    if (!bme_.takeForcedMeasurement()) {
        lose(Change::Lost);
        return false;
    }

    const Reading r{bme_.readTemperature(), bme_.readHumidity(), bme_.readPressure() / 100.0F}; // Па → гПа
    
    // nan або число поза даташитом: датчик скинувся, його налаштування стерлись, запускаємо заново
    if (!plausible(r)) {
        lose(Change::BadData);
        return false;
    }

    out = r;
    return true;
}

bool WeatherSensor::findAddress() {
    for (const uint8_t address : Config::BME_ADDRESSES) {
        uint8_t id = 0;
        if (busReadRegister(address, Config::BME_CHIP_ID_REG, id) && id == Config::BME280_CHIP_ID) {
            address_ = address;
            found_ = true;
            return true;
        }
    }
    return false;
}

bool WeatherSensor::start() {
    if (!bme_.begin(address_, &Wire)) return false;

    // Режим для метеостанції з даташита (§ 3.5.1): forced, по одному відліку, без фільтра
    bme_.setSampling(Adafruit_BME280::MODE_FORCED,
                     Adafruit_BME280::SAMPLING_X1, // температура
                     Adafruit_BME280::SAMPLING_X1, // тиск
                     Adafruit_BME280::SAMPLING_X1, // вологість
                     Adafruit_BME280::FILTER_OFF);
    started_ = true;
    change_ = Change::Started;
    return true;
}

void WeatherSensor::lose(const Change why) {
    if (why == Change::Lost) found_ = false; // BadData: чіп на місці, лише запустити заново
    started_ = false;
    change_ = why;
}

bool WeatherSensor::plausible(const Reading &r) {
    // Порівняння з nan завжди false, тож nan сюди не пройде
    return r.temperatureC >= Config::T_MIN_C && r.temperatureC <= Config::T_MAX_C &&
           r.humidityPct >= Config::H_MIN_PCT && r.humidityPct <= Config::H_MAX_PCT &&
           r.pressureHpa >= Config::P_MIN_HPA && r.pressureHpa <= Config::P_MAX_HPA;
}
