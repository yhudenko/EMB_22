#pragma once

#include <STM32FreeRTOS.h>

namespace rtos {

// Base class for an object that owns a FreeRTOS task.
// Derived class implements run(); start() creates the task.
class Task {
public:
    Task(const char* name, uint16_t stackWords, UBaseType_t priority)
        : _name(name), _stackWords(stackWords), _priority(priority) {}
    virtual ~Task() = default;
    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    bool start()
    {
        return xTaskCreate(&Task::entry, _name, _stackWords, this, _priority, &_handle) == pdPASS;
    }

protected:
    virtual void run() = 0;

private:
    static void entry(void* self)
    {
        static_cast<Task*>(self)->run();
        vTaskDelete(nullptr);
    }

    const char* _name;
    uint16_t _stackWords;
    UBaseType_t _priority;
    TaskHandle_t _handle = nullptr;
};

}  // namespace rtos
