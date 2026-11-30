#pragma once

#include <stdint.h>

#include "hal/I2cBus.h"

// Bosch BME280 (temperature / pressure / humidity) over I2C.
// Uses integer compensation formulas from the datasheet.
// begin() blocks with vTaskDelay(), so call it from a task.
class Bme280 {
public:
    static constexpr uint8_t kAddressPrimary = 0x76;    // SDO -> GND
    static constexpr uint8_t kAddressSecondary = 0x77;  // SDO -> VDDIO

    enum class Oversampling : uint8_t { Skip = 0, X1, X2, X4, X8, X16 };
    enum class Filter : uint8_t { Off = 0, X2, X4, X8, X16 };
    enum class Standby : uint8_t { Ms0_5 = 0, Ms62_5, Ms125, Ms250, Ms500, Ms1000, Ms10, Ms20 };

    struct Settings {
        Oversampling temperature;
        Oversampling pressure;
        Oversampling humidity;
        Filter filter;
        Standby standby;
    };

    // Recommended "indoor" profile: normal mode, low noise.
    static Settings defaultSettings()
    {
        return {Oversampling::X2, Oversampling::X16, Oversampling::X1, Filter::X16, Standby::Ms500};
    }

    struct Measurement {
        int32_t temperature_cC;  // 0.01 °C
        uint32_t pressure_Pa;    // Pa
        uint32_t humidity_cPct;  // 0.01 %RH
    };

    explicit Bme280(I2cBus& bus) : _bus(bus) {}

    // Detects the chip at 0x76 / 0x77, resets and configures it (normal mode).
    bool begin(const Settings& settings);
    bool read(Measurement& out);
    uint8_t address() const { return _address; }

private:
    struct Calibration {
        uint16_t T1;
        int16_t T2, T3;
        uint16_t P1;
        int16_t P2, P3, P4, P5, P6, P7, P8, P9;
        uint8_t H1;
        int16_t H2;
        uint8_t H3;
        int16_t H4, H5;
        int8_t H6;
    };

    bool configure(const Settings& settings);
    bool readCalibration();
    int32_t compensateTemperature(int32_t adc, int32_t& tFine) const;
    uint32_t compensatePressure(int32_t adc, int32_t tFine) const;  // Q24.8 Pa
    uint32_t compensateHumidity(int32_t adc, int32_t tFine) const;  // Q22.10 %RH

    I2cBus& _bus;
    uint8_t _address = 0;
    Calibration _cal = {};
};
