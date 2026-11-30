// Weather station on STM32F411 (Black Pill) + FreeRTOS.
//
// Architecture (bottom -> top):
//   hal/       I2cBus         - mutex-protected shared I2C bus
//   drivers/   Bme280, Ds1307, BatteryMonitor
//   app/       SystemState    - latest data, shared between tasks
//   ui/        Display        - SSD1306 rendering via GyverOLED
//   services/  FreeRTOS tasks: sensors, clock, display, cli
//
// This file only wires the objects together and starts the scheduler.

#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <Wire.h>

#include "AppConfig.h"
#include "app/SystemState.h"
#include "drivers/BatteryMonitor.h"
#include "drivers/Bme280.h"
#include "drivers/Ds1307.h"
#include "hal/I2cBus.h"
#include "services/CliService.h"
#include "services/ClockService.h"
#include "services/DisplayService.h"
#include "services/SensorService.h"
#include "ui/Display.h"

namespace {

Uart cliSerial(cfg::kUartRxPin, cfg::kUartTxPin);
I2cBus i2c(Wire);

Bme280 bme(i2c);
Ds1307 rtc(i2c);
BatteryMonitor battery(cfg::kBatteryPin, cfg::kAdcVrefMv, cfg::kBatteryEmptyMv,
                       cfg::kBatteryFullMv, cfg::kBatterySamples);
Display display(i2c);

SystemState state;

SensorService sensorService(bme, battery, state);
ClockService clockService(rtc, state);
DisplayService displayService(display, state);
CliService cliService(cliSerial, i2c, state, clockService);

}  // namespace

void setup()
{
    cliSerial.begin(cfg::kUartBaud);
    battery.begin();

    const bool ok = i2c.begin(cfg::kI2cSdaPin, cfg::kI2cSclPin, cfg::kI2cClockHz) &&
                    state.begin() &&
                    sensorService.start() &&
                    clockService.start() &&
                    displayService.start() &&
                    cliService.start();
    if (!ok) {
        cliSerial.println("FATAL: RTOS init failed (out of memory?)");
        for (;;) {}
    }

    vTaskStartScheduler();  // never returns
}

void loop() {}
