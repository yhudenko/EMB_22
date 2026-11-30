#pragma once

#include "app/SystemState.h"
#include "drivers/Ds1307.h"
#include "rtos/Task.h"

// Polls the RTC if it is present on the bus; keeps probing if it is not.
class ClockService : public rtos::Task {
public:
    ClockService(Ds1307& rtc, SystemState& state);

    // Thread-safe: may be called from any task (e.g. CLI).
    bool setDateTime(const DateTime& dt);

protected:
    void run() override;

private:
    Ds1307& _rtc;
    SystemState& _state;
};
