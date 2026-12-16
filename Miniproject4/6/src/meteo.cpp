#include "meteo.hpp"
#include "config.hpp"
#include "freertos/FreeRTOS.h"
#include "helpers.hpp"
#include <cstdlib>
#include "helpers.hpp"

namespace meteo
{
    void MeteoHandler::init(i2c::I2CHandler *i2cHandler, const MeteoConfig &config)
    {
        log_.i("== init() ==");
        i2cHandler_ = i2cHandler;
        if (!i2cHandler_)
        {
            log_.e("i2cHandler has not been passed!");
            return;
        }
        i2c_device_config_t devConfig = {};
        devConfig.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        devConfig.device_address = meteoConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(i2cHandler_->getMasterBus(), &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            log_.e("Initialization has failed!");
            return;
        }

        tempDecimalPlaces_ = config.tempDecimalPlaces;
        humidDecimalPlaces_ = config.humidDecimalPlaces;
        pressureDecimalPlaces_ = config.pressureDecimalPlaces;

        // Ініціалізуємо датчик синхронно, до створення задачі оновлення.
        // Тож статус модуля стає відомим одразу, а не лише коли задача
        // встигне відпрацювати - інакше перша перевірка статусу в main
        // побачить UNKNOWN і покаже на екрані помилку замість даних.
        if (initializeSensor())
        {
            status_ = Status::CONNECTED;
            // Читаємо перше вимірювання теж синхронно: інакше до першого
            // проходу задачі на екрані були б нульові значення.
            updateValues();
        }

        // Задача створюється завжди, навіть якщо модуль зараз не підключено:
        // вона періодично намагається ініціалізувати датчик, щоб модуль можна
        // було підключити без перезавантаження пристрою.
        if (xTaskCreate(updateTask, "Log Meteo", 2048, this, 3, NULL) != pdPASS)
        {
            log_.e("Failed to create update task!");
            abort();
        }
    }

    bool MeteoHandler::initializeSensor()
    {
        vTaskDelay(pdMS_TO_TICKS(10));

        uint8_t sendData[2] = {reg::CHIP_ID};
        uint8_t receiveData[1];
        esp_err_t ret;
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred: %s", esp_err_to_name(ret));
            return false;
        }
        log_.i("ChipID: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));

        // BME280 повертає 0x60 у відповідь на читання CHIP_ID.
        // Якщо значення інше - на шині сидить інший пристрій або датчик
        // відповідає некоректно.
        if (receiveData[0] != CHIP_ID_VALUE)
        {
            log_.e("Unexpected chip ID: 0x%02X", receiveData[0]);
            return false;
        }

        sendData[0] = reg::STATUS;
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("STATUS: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));
        bool isCalReady = (receiveData[0] & 1u) == 0;
        log_.i("Is Calibration copied: %s", isCalReady ? "TRUE" : "FALSE");
        sendData[0] = reg::CAL_DATA_BLOCK1;
        uint8_t calibDataBlock1[26];
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, calibDataBlock1, 26, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        sendData[0] = reg::CAL_DATA_BLOCK2;
        uint8_t calibDataBlock2[7];
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, calibDataBlock2, 7, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        sendData[0] = reg::CONFIG;
        sendData[1] = 0x80;
        ret = i2cHandler_->transmit(devHandle_, sendData, 2, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("CONFIG Saved");
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("CONFIG: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));
        sendData[0] = reg::CTRL_HUM;
        sendData[1] = 0x01;
        ret = i2cHandler_->transmit(devHandle_, sendData, 2, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("CTRL_HUM Saved");
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("CTRL_HUM: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));

        sendData[0] = reg::CTRL_MEAS;
        sendData[1] = 0x27;
        ret = i2cHandler_->transmit(devHandle_, sendData, 2, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("CTRL_MEAS Saved");
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return false;
        }
        log_.i("CTRL_MEAS: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));
        assignCalibDataBlock1(calibDataBlock1);
        assignCalibDataBlock2(calibDataBlock2);

        return true;
    }

    void MeteoHandler::assignCalibDataBlock1(uint8_t *data)
    {
        if (!data)
        {
            log_.e("No calibration data!");
            return;
        }
        calibData_.dig_T1 = static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8 | data[0]);
        calibData_.dig_T2 = static_cast<int16_t>(static_cast<uint16_t>(data[3]) << 8 | data[2]);
        calibData_.dig_T3 = static_cast<int16_t>(static_cast<uint16_t>(data[5]) << 8 | data[4]);
        calibData_.dig_P1 = static_cast<uint16_t>(static_cast<uint16_t>(data[7]) << 8 | data[6]);
        calibData_.dig_P2 = static_cast<int16_t>(static_cast<uint16_t>(data[9]) << 8 | data[8]);
        calibData_.dig_P3 = static_cast<int16_t>(static_cast<uint16_t>(data[11]) << 8 | data[10]);
        calibData_.dig_P4 = static_cast<int16_t>(static_cast<uint16_t>(data[13]) << 8 | data[12]);
        calibData_.dig_P5 = static_cast<int16_t>(static_cast<uint16_t>(data[15]) << 8 | data[14]);
        calibData_.dig_P6 = static_cast<int16_t>(static_cast<uint16_t>(data[17]) << 8 | data[16]);
        calibData_.dig_P7 = static_cast<int16_t>(static_cast<uint16_t>(data[19]) << 8 | data[18]);
        calibData_.dig_P8 = static_cast<int16_t>(static_cast<uint16_t>(data[21]) << 8 | data[20]);
        calibData_.dig_P9 = static_cast<int16_t>(static_cast<uint16_t>(data[23]) << 8 | data[22]);
        calibData_.dig_H1 = static_cast<uint8_t>(data[25]);
    }

    void MeteoHandler::assignCalibDataBlock2(uint8_t *data)
    {
        calibData_.dig_H2 = static_cast<int16_t>(static_cast<uint16_t>(data[1]) << 8 | data[0]);
        calibData_.dig_H3 = static_cast<uint8_t>(data[2]);

        const uint16_t rawH412 = static_cast<uint16_t>(
            (static_cast<uint16_t>(data[3]) << 4) | (static_cast<uint16_t>(data[4]) & 0x0Fu));
        const uint16_t extendedH4 = ((rawH412 & 0x0800u) != 0u)
                                        ? static_cast<uint16_t>(rawH412 | 0xF000u)
                                        : rawH412;
        calibData_.dig_H4 = static_cast<int16_t>(extendedH4);

        const uint16_t rawH512 = static_cast<uint16_t>(
            (static_cast<uint16_t>(data[5]) << 4) | (static_cast<uint16_t>(data[4]) >> 4));
        const uint16_t extendedH5 = ((rawH512 & 0x0800u) != 0u)
                                        ? static_cast<uint16_t>(rawH512 | 0xF000u)
                                        : rawH512;
        calibData_.dig_H5 = static_cast<int16_t>(extendedH5);
        calibData_.dig_H6 = static_cast<int8_t>(data[6]);
    }

    void MeteoHandler::updateValues()
    {
        uint8_t sendData[1] = {reg::RAW_DATA};
        uint8_t receiveData[8];
        esp_err_t ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 8, TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            ++errorCount_;
            if (errorCount_ >= MAX_ERROR_COUNT && status_ != Status::DISCONNECTED)
            {
                status_ = Status::DISCONNECTED;
                log_.e("Meteo module is not responding");
            }
            return;
        }

        errorCount_ = 0;
        if (status_ != Status::CONNECTED)
        {
            status_ = Status::CONNECTED;
            log_.i("Meteo module has been connected");
        }

        for (uint8_t i = 0; i < 8; ++i)
        {
            log_.i("receiveData[%d]: b8=0x%02" PRIX8, i, receiveData[i]);
        }
        int32_t adc_P = static_cast<int32_t>(
            (static_cast<uint32_t>(receiveData[0]) << 12) |
            (static_cast<uint32_t>(receiveData[1]) << 4) |
            static_cast<uint32_t>(receiveData[2] >> 4));

        int32_t adc_T = static_cast<int32_t>(
            (static_cast<uint32_t>(receiveData[3]) << 12) |
            (static_cast<uint32_t>(receiveData[4]) << 4) |
            static_cast<uint32_t>(receiveData[5] >> 4));

        int32_t adc_H = static_cast<int32_t>(
            (static_cast<uint32_t>(receiveData[6]) << 8) |
            static_cast<uint32_t>(receiveData[7]));

        int32_t temp = BME280_compensate_T_int32(adc_T);
        uint32_t pres = BME280_compensate_P_int64(adc_P);
        uint32_t hum = bme280_compensate_H_int32(adc_H);

        tempScaled_ = helpers::roundDiv10(temp);
        humidScaled_ = (hum * 10) / (1024);
        constexpr uint32_t presK = 256 * 100 / meteoConfig::gPaToMmHg;
        pressureScaled_ = pres / presK;
        log_.i("adc_P: i32=%" PRId32, adc_P);
        log_.i("adc_T: i32=%" PRId32, adc_T);
        log_.i("adc_H: i32=%" PRId32, adc_H);

        log_.i("t_fine_: i32=%" PRId32, t_fine_);

        log_.i("temp: i32=%" PRId32, temp);
        log_.i("pres: u32=%" PRId32, pres);
        log_.i("hum: u32=%" PRId32, hum);

        log_.i("dig_T1: u32=%" PRId32, calibData_.dig_T1);
        log_.i("dig_T2: i32=%" PRId32, calibData_.dig_T2);
        log_.i("dig_T3: i32=%" PRId32, calibData_.dig_T3);
    }

    BME280_S32_t MeteoHandler::BME280_compensate_T_int32(BME280_S32_t adc_T)
    {
        BME280_S32_t var1, var2, T;
        var1 = ((((adc_T >> 3) - (static_cast<BME280_S32_t>(calibData_.dig_T1) << 1))) * (static_cast<BME280_S32_t>(calibData_.dig_T2))) >> 11;
        var2 = (((((adc_T >> 4) - (static_cast<BME280_S32_t>(calibData_.dig_T1))) * ((adc_T >> 4) - (static_cast<BME280_S32_t>(calibData_.dig_T1)))) >> 12) * (static_cast<BME280_S32_t>(calibData_.dig_T3))) >> 14;
        t_fine_ = var1 + var2;
        T = (t_fine_ * 5 + 128) >> 8;
        return T;
    }

    BME280_U32_t MeteoHandler::BME280_compensate_P_int64(BME280_S32_t adc_P)
    {
        BME280_S64_t var1, var2, p;
        var1 = (static_cast<BME280_S64_t>(t_fine_)) - 128000;
        var2 = var1 * var1 * static_cast<BME280_S64_t>(calibData_.dig_P6);
        var2 = var2 + ((var1 * static_cast<BME280_S64_t>(calibData_.dig_P5)) << 17);
        var2 = var2 + ((static_cast<BME280_S64_t>(calibData_.dig_P4)) << 35);
        var1 = ((var1 * var1 * static_cast<BME280_S64_t>(calibData_.dig_P3)) >> 8) + ((var1 * static_cast<BME280_S64_t>(calibData_.dig_P2)) << 12);
        var1 = ((((static_cast<BME280_S64_t>(1)) << 47) + var1)) * (static_cast<BME280_S64_t>(calibData_.dig_P1)) >> 33;
        if (var1 == 0)
        {
            return 0;
        }
        p = 1048576 - adc_P;
        p = (((p << 31) - var2) * 3125) / var1;
        var1 = ((static_cast<BME280_S64_t>(calibData_.dig_P9)) * (p >> 13) * (p >> 13)) >> 25;
        var2 = ((static_cast<BME280_S64_t>(calibData_.dig_P8)) * p) >> 19;
        p = ((p + var1 + var2) >> 8) + ((static_cast<BME280_S64_t>(calibData_.dig_P7)) << 4);
        return static_cast<BME280_U32_t>(p);
    }

    BME280_U32_t MeteoHandler::bme280_compensate_H_int32(BME280_S32_t adc_H)
    {
        BME280_S32_t v_x1_u32r;
        v_x1_u32r = (t_fine_ - (static_cast<BME280_S32_t>(76800)));
        v_x1_u32r = (((((adc_H << 14) - ((static_cast<BME280_S32_t>(calibData_.dig_H4)) << 20) - ((static_cast<BME280_S32_t>(calibData_.dig_H5)) * v_x1_u32r)) +
                       (static_cast<BME280_S32_t>(16384))) >>
                      15) *
                     (((((((v_x1_u32r * (static_cast<BME280_S32_t>(calibData_.dig_H6))) >> 10) *
                          (((v_x1_u32r * (static_cast<BME280_S32_t>(calibData_.dig_H3))) >> 11) + (static_cast<BME280_S32_t>(32768)))) >>
                         10) +
                        (static_cast<BME280_S32_t>(2097152))) *
                           (static_cast<BME280_S32_t>(calibData_.dig_H2)) +
                       8192) >>
                      14));
        v_x1_u32r = (v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * (static_cast<BME280_S32_t>(calibData_.dig_H1))) >> 4));
        v_x1_u32r = (v_x1_u32r < 0 ? 0 : v_x1_u32r);
        v_x1_u32r = (v_x1_u32r > 419430400 ? 419430400 : v_x1_u32r);
        return (BME280_U32_t)(v_x1_u32r >> 12);
    }

    int32_t MeteoHandler::getTempScaled()
    {
        return tempScaled_;
    }

    uint32_t MeteoHandler::getHumScaled()
    {
        return humidScaled_;
    }

    uint32_t MeteoHandler::getPresScaled()
    {
        return pressureScaled_;
    }

    Status MeteoHandler::getStatus() const
    {
        return status_;
    }

    void MeteoHandler::updateTask(void *pvParams)
    {
        auto *self = static_cast<MeteoHandler *>(pvParams);
        if (self)
        {
            self->updateLoop();
        }
        vTaskDelete(NULL);
    }

    void MeteoHandler::updateLoop()
    {
        // Датчик міг бути вже ініціалізований в init() - тоді не робимо цього
        // повторно.
        bool initialized = (status_ == Status::CONNECTED);

        while (true)
        {
            if (!initialized)
            {
                // Датчик ще не налаштовано: намагаємось зробити це, поки
                // модуль не з'явиться на шині.
                initialized = initializeSensor();
                if (!initialized)
                {
                    status_ = Status::DISCONNECTED;
                    vTaskDelay(pdMS_TO_TICKS(INIT_RETRY_INTERVAL_MS));
                    continue;
                }
                log_.i("Meteo module has been initialized");
            }

            const bool wasConnected = (status_ == Status::CONNECTED);
            updateValues();

            if (wasConnected && status_ == Status::DISCONNECTED)
            {
                // Модуль відпав - скидаємо прапорець ініціалізації, щоб при
                // його поверненні ми знову перезапустили вимірювання.
                initialized = false;
            }

            vTaskDelay(pdMS_TO_TICKS(meteoConfig::refreshIntervalMs));
        }
    }
} // namespace meteo