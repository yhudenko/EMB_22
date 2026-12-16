#include "light.hpp"
#include "config.hpp"

namespace light
{
    void LightHandler::init(i2c::I2CHandler *i2cHandler)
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
        devConfig.device_address = lightConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(i2cHandler_->getMasterBus(), &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            log_.e("Initialization has been failed!");
            return;
        }

        if (initializeSensor())
        {
            status_ = Status::CONNECTED;
            // Читаємо перше вимірювання теж синхронно: інакше до першого
            // проходу задачі на екрані було б нульове значення.
            readValue();
        }

        // Задача створюється завжди, навіть якщо модуль зараз не підключено:
        // вона періодично намагається ініціалізувати датчик, щоб модуль можна
        // було підключити без перезавантаження пристрою.
        if (xTaskCreate(updateValueTask, "Update Light Value", 2048, this, 3, NULL) != pdTRUE)
        {
            log_.e("Failed to create update value task!");
            abort();
        }
    }

    bool LightHandler::sendCommand(uint8_t cmd)
    {
        if (!devHandle_)
        {
            log_.e("The light sensor device has not been initialized!");
            return false;
        }

        //uint8_t commands[1] = {cmd};

        esp_err_t ret;
        ret = i2cHandler_->transmit(devHandle_, &cmd, sizeof(cmd), I2C_TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Sending command has been failed!");
            return false;
        }
        return true;
    }

    bool LightHandler::initializeSensor()
    {
        // Вмикаємо датчик та запускаємо безперервне вимірювання.
        if (!sendCommand(light::cmd::POWER_ON))
        {
            return false;
        }
        if (!sendCommand(light::cmd::CONTINUOUS_HIGH_RES_MODE))
        {
            return false;
        }

        // Чекаємо на перше вимірювання. Затримка потрібна лише після
        // успішного вмикання датчика, тому при невдалих спробах ми
        // повертаємось вище і не чекаємо.
        vTaskDelay(pdMS_TO_TICKS(200));
        return true;
    }

    void LightHandler::updateValueTask(void *pvParams)
    {
        LightHandler *handler = static_cast<LightHandler *>(pvParams);
        if (handler)
        {
            handler->updateValueLoop();
        }
        vTaskDelete(NULL);
    }

    void LightHandler::updateValueLoop()
    {
        log_.i_always("== updateValueLoop ==");
        bool initialized = status_ == Status::CONNECTED;
        log_.i_always("initialized: %s", initialized ? "TRUE" : "FALSE");
        log_.i_always("status_: %d", status_);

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
                log_.i("Light sensor module has been initialized");
            }

            if (!readValue())
            {
                // Модуль відпав - скидаємо прапорець ініціалізації, щоб
                // при його поверненні ми знову перезапустили вимірювання.
                initialized = false;
                vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
                continue;
            }

            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }

    bool LightHandler::readValue()
    {
        uint8_t data[2] = {0};
        esp_err_t ret = i2cHandler_->receive(devHandle_, data, sizeof(data), I2C_TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Failed to send read request!");
            ++errorCount_;
            if (errorCount_ >= MAX_ERROR_COUNT && status_ != Status::DISCONNECTED)
            {
                status_ = Status::DISCONNECTED;
                log_.e("Light sensor module is not responding");
            }
            return false;
        }

        errorCount_ = 0;
        if (status_ != Status::CONNECTED)
        {
            status_ = Status::CONNECTED;
            log_.i("Light sensor module has been connected");
        }

        log_.i("Received data: 0x%02X 0x%02X", data[0], data[1]);
        uint32_t rawValue = (static_cast<uint32_t>(data[0]) << 8) | static_cast<uint32_t>(data[1]);
        value_ = static_cast<uint32_t>(rawValue) / 1.2; // Convert raw value to lux
        log_.i("Light value: %u", value_);

        return true;
    }

    uint32_t LightHandler::getValue() const
    {
        return value_;
    }

    Status LightHandler::getStatus() const
    {
        return status_;
    }
}