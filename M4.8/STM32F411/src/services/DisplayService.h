#pragma once

#include "app/SystemState.h"
#include "rtos/Task.h"
#include "ui/Display.h"

// Redraws the screen from the latest system snapshot. Re-inits the display if lost.
class DisplayService : public rtos::Task {
public:
    DisplayService(Display& display, SystemState& state);

protected:
    void run() override;

private:
    Display& _display;
    SystemState& _state;
};
