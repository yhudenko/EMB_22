#pragma once

#include "freertos/FreeRTOS.h"
#include "logger.hpp"
#include "esp_timer.h"

namespace mutex
{
    class MutexGuard
    {
    public:
        explicit MutexGuard(SemaphoreHandle_t mutex, TickType_t ticksToWait = portMAX_DELAY)
            : mutex_(mutex), locked_(false)
        {
            if (mutex_ != nullptr)
            {
                uint64_t startTime = esp_timer_get_time();
                log_.i("Before xSemaphoreTake....");
                locked_ = (xSemaphoreTake(mutex_, ticksToWait) == pdTRUE);
                uint64_t endTime = esp_timer_get_time();
                log_.i("After xSemaphoreTake...");
                log_.i("Total xSemaphoreTake time: %llu ms", (endTime - startTime) / 1000);
            }
        }

        ~MutexGuard()
        {
            if (locked_ && mutex_ != nullptr)
            {
                xSemaphoreGive(mutex_);
            }
        }

        MutexGuard(const MutexGuard &) = delete;
        MutexGuard &operator=(const MutexGuard &) = delete;

        bool isLocked() const { return locked_; }

    private:
        SemaphoreHandle_t mutex_;
        bool locked_;
        logger::Logger log_{"MUTEX", logger::LogLevel::ERRORS};
    };
}