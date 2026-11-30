#pragma once

#include <STM32FreeRTOS.h>

namespace rtos {

// Thin wrapper over a FreeRTOS mutex (priority inheritance).
class Mutex {
public:
    Mutex() = default;
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    bool create()
    {
        if (_handle == nullptr) _handle = xSemaphoreCreateMutex();
        return _handle != nullptr;
    }

    void lock() { xSemaphoreTake(_handle, portMAX_DELAY); }
    void unlock() { xSemaphoreGive(_handle); }

private:
    SemaphoreHandle_t _handle = nullptr;
};

// RAII lock: mutex is released when the guard goes out of scope.
class LockGuard {
public:
    explicit LockGuard(Mutex& m) : _m(m) { _m.lock(); }
    ~LockGuard() { _m.unlock(); }
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    Mutex& _m;
};

}  // namespace rtos
