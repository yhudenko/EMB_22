#pragma once

#include <Stream.h>
#include <stddef.h>

#include "app/SystemState.h"
#include "hal/I2cBus.h"
#include "rtos/Task.h"
#include "services/ClockService.h"

// Line-based command interface over a serial stream.
//   help
//   get [time|env|bat]
//   set time YYYY-MM-DD HH:MM:SS
//   i2c                       - bus line levels + device scan
class CliService : public rtos::Task {
public:
    CliService(Stream& io, I2cBus& bus, SystemState& state, ClockService& clock);

protected:
    void run() override;

private:
    void processChar(char c);
    void handleLine(char* line);

    void cmdHelp();
    void cmdGet(const char* what);
    void cmdSet(const char* name, const char* arg1, const char* arg2);
    void cmdI2c();

    void printTime(const ClockReading& clock);
    void printEnv(const EnvReading& env);
    void printBattery(const BatteryReading& battery);

    Stream& _io;
    I2cBus& _bus;
    SystemState& _state;
    ClockService& _clock;
    char _line[64] = {};
    size_t _len = 0;
};
