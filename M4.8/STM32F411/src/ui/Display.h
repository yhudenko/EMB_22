#pragma once

#include "app/SystemState.h"
#include "hal/I2cBus.h"

// SSD1306 128x64 screen layout (GyverOLED, frame buffer in RAM):
//   [12:34:56          [####] 87%]
//   ------------------------------
//   [Mon 2026-11-30              ]
//   [   23.4 C   (scale 2)       ]
//   [Hum:  45.3 %                ]
//   [Prs: 1013.2 hPa             ]
class Display {
public:
    explicit Display(I2cBus& bus) : _bus(bus) {}

    bool begin();
    // Returns false if the display stopped answering (caller re-inits).
    bool render(const SystemSnapshot& s);

private:
    void drawClock(const ClockReading& clock);
    void drawBattery(const BatteryReading& battery);
    void drawEnvironment(const EnvReading& env);

    I2cBus& _bus;
};
