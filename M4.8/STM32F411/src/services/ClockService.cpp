#include "services/ClockService.h"

#include "AppConfig.h"

ClockService::ClockService(Ds1307& rtc, SystemState& state)
    : rtos::Task("clock", cfg::kClockStack, cfg::kClockPriority), _rtc(rtc), _state(state) {}

void ClockService::run()
{
    bool present = false;
    TickType_t lastWake = xTaskGetTickCount();
    for (;;) {
        if (!present) present = _rtc.begin();

        ClockReading clock;
        if (present) {
            if (_rtc.read(clock.time)) {
                clock.valid = true;
            } else {
                present = _rtc.begin();  // bus error -> lost; otherwise time just not set
            }
        }
        clock.present = present;
        _state.setClock(clock);

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(cfg::kClockPeriodMs));
    }
}

bool ClockService::setDateTime(const DateTime& dt)
{
    if (!_rtc.write(dt)) return false;

    ClockReading clock;
    clock.present = true;
    clock.valid = true;
    clock.time = dt;
    clock.time.dayOfWeek = datetime::dayOfWeek(dt.year, dt.month, dt.day);
    _state.setClock(clock);
    return true;
}
