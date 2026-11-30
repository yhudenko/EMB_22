#include "services/SensorService.h"

#include "AppConfig.h"

SensorService::SensorService(Bme280& bme, BatteryMonitor& battery, SystemState& state)
    : rtos::Task("sensors", cfg::kSensorStack, cfg::kSensorPriority),
      _bme(bme), _battery(battery), _state(state) {}

void SensorService::run()
{
    TickType_t lastWake = xTaskGetTickCount();
    for (;;) {
        updateEnvironment();
        updateBattery();
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(cfg::kSensorPeriodMs));
    }
}

void SensorService::updateEnvironment()
{
    if (!_bmeReady) _bmeReady = _bme.begin(Bme280::defaultSettings());

    EnvReading env;
    Bme280::Measurement m;
    if (_bmeReady && _bme.read(m)) {
        env.valid = true;
        env.temperature_cC = m.temperature_cC;
        env.pressure_Pa = m.pressure_Pa;
        env.humidity_cPct = m.humidity_cPct;
    } else {
        _bmeReady = false;  // try to re-detect on the next cycle
    }
    _state.setEnv(env);
}

void SensorService::updateBattery()
{
    const BatteryMonitor::Reading r = _battery.read();
    BatteryReading battery;
    battery.valid = true;
    battery.millivolts = r.millivolts;
    battery.percent = r.percent;
    _state.setBattery(battery);
}
