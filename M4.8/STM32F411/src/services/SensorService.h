#pragma once

#include "app/SystemState.h"
#include "drivers/BatteryMonitor.h"
#include "drivers/Bme280.h"
#include "rtos/Task.h"

// Periodically reads BME280 and battery voltage. Re-detects BME280 if it is lost.
class SensorService : public rtos::Task {
public:
    SensorService(Bme280& bme, BatteryMonitor& battery, SystemState& state);

protected:
    void run() override;

private:
    void updateEnvironment();
    void updateBattery();

    Bme280& _bme;
    BatteryMonitor& _battery;
    SystemState& _state;
    bool _bmeReady = false;
};
