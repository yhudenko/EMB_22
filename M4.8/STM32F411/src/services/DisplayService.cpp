#include "services/DisplayService.h"

#include "AppConfig.h"

DisplayService::DisplayService(Display& display, SystemState& state)
    : rtos::Task("display", cfg::kDisplayStack, cfg::kDisplayPriority), _display(display), _state(state) {}

void DisplayService::run()
{
    bool ready = false;
    TickType_t lastWake = xTaskGetTickCount();
    for (;;) {
        if (!ready) ready = _display.begin();
        if (ready) ready = _display.render(_state.snapshot());
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(cfg::kDisplayPeriodMs));
    }
}
