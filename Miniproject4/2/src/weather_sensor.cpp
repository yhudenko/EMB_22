#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include "app_config.h"
#include "i2c_bus.h"
#include "weather_sensor.h"

namespace {
    Adafruit_BME280 bme;
    bool            found = false;   // the sensor is configured and gives real values

// The address depends on how the module is soldered. 0 - no sensor on the bus
uint8_t find_sensor_address()
{
    if (is_i2c_device_present(BME280_ADDRESS_SDO_LOW))  return BME280_ADDRESS_SDO_LOW;
    if (is_i2c_device_present(BME280_ADDRESS_SDO_HIGH)) return BME280_ADDRESS_SDO_HIGH;
    return 0;
}

// begin() checks the chip ID and reads the calibration, setSampling() writes the settings
bool start_sensor(uint8_t address)
{
    if (address == 0 || !bme.begin(address, &Wire)) return false;

    bme.setSampling(Adafruit_BME280::MODE_NORMAL,      // The sensor measures continuously on its own. We simply retrieve the result; there is no need to wait for the measurement.
                    Adafruit_BME280::SAMPLING_X1,      // temperature. one measurement per result. X2..X16 - averaging less noise, but slower and higher power consumption.
                    Adafruit_BME280::SAMPLING_X1,      // pressure
                    Adafruit_BME280::SAMPLING_X1,      // humidity
                    Adafruit_BME280::FILTER_OFF,       // no smoothing. The filter smooths out sudden pressure spikes
                    Adafruit_BME280::STANDBY_MS_500);  // Pause between measurements. A new result appears every ~0.5 s, so when reading once per second, the data is always up to date.
    return true;
}
}

void init_weather_sensor()
{
    found = start_sensor(find_sensor_address());
    if (!found) {
        log_e("BME280 not found at 0x76 / 0x77 (BMP280 is not supported: no humidity)");
    }
}

WeatherData read_weather_sensor()
{
    WeatherData data;

    /*
     * The sensor can be disconnected and connected again while the program runs.
     * Without it the bus reads 0xFF and the library returns garbage instead of NAN,
     * so check that it answers before every read.
     */
    const uint8_t address = find_sensor_address();
    if (address == 0) {
        found = false;
        return data;
    }
    // Connected again: after a power loss the BME280 forgot its settings, configure it again
    if (!found) found = start_sensor(address);
    if (!found) return data;

    data.temperature_c    = bme.readTemperature();
    data.humidity_percent = bme.readHumidity();
    data.pressure_hpa     = bme.readPressure() / 100.0f;  // The library returns Pascals

    // NAN: the sensor answers but does not measure (e.g. reset into sleep mode) - configure it next time
    if (!has_weather_data(data)) found = false;
    return data;
}
