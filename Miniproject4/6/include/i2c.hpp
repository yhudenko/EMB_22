#pragma once

#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "logger.hpp"

namespace i2c
{
    class I2CHandler
    {
    public:
        void init();
        i2c_master_bus_handle_t getMasterBus() const;
        void scan();
        esp_err_t transmit(i2c_master_dev_handle_t devHandle, const uint8_t *data, size_t size, int timeout = -1);
        esp_err_t transmitReceive(i2c_master_dev_handle_t devHandle, const uint8_t *sendData, size_t sendSize, uint8_t *receiveData, size_t receiveSize, int timeout = -1);
        esp_err_t receive(i2c_master_dev_handle_t devHandle, uint8_t *data, size_t size, int timeout = -1);

    private:
        i2c_master_bus_handle_t masterBus_;

        // Драйвер i2c_master вже серіалізує транзакції на шині своїм власним
        // семафором bus_lock_mux (див. s_i2c_synchronous_transaction в i2c_master.c),
        // тому цей мьютекс дублює вбудований захист.
        // Залишено для навчальних цілей: він дає явний контроль над таймаутом
        // очікування та зручні логи перевірок у єдиному місці.
        SemaphoreHandle_t mutex_ = nullptr;
        logger::Logger log_{"I2C", logger::LogLevel::SILENT};
    };
} // namespace i2c