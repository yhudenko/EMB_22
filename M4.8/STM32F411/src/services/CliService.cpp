#include "services/CliService.h"

#include <stdio.h>
#include <string.h>

#include "AppConfig.h"

CliService::CliService(Stream& io, I2cBus& bus, SystemState& state, ClockService& clock)
    : rtos::Task("cli", cfg::kCliStack, cfg::kCliPriority), _io(io), _bus(bus), _state(state), _clock(clock) {}

void CliService::run()
{
    _io.println();
    _io.println("Weather station ready. Type 'help'.");
    for (;;) {
        while (_io.available() > 0) processChar(static_cast<char>(_io.read()));
        vTaskDelay(pdMS_TO_TICKS(cfg::kCliPollMs));
    }
}

void CliService::processChar(char c)
{
    if (c == '\r' || c == '\n') {
        // Enter: terminate string and run the command (ignore empty lines)
        if (_len > 0) {
            _io.println();
            _line[_len] = '\0';
            _len = 0;
            handleLine(_line);
        }
    } else if ((c == '\b' || c == 0x7F) && _len > 0) {
        // Backspace: drop last char and erase it on the terminal
        --_len;
        _io.print("\b \b");
    } else if (_len < sizeof(_line) - 1 && c >= ' ') {
        // Printable char: store and echo
        _line[_len++] = c;
        _io.write(c);
    }
}

void CliService::handleLine(char* line)
{
    char* cmd = strtok(line, " \t");
    if (cmd == nullptr) return;
    char* arg1 = strtok(nullptr, " \t");
    char* arg2 = strtok(nullptr, " \t");
    char* arg3 = strtok(nullptr, " \t");

    if (strcmp(cmd, "help") == 0) {
        cmdHelp();
    } else if (strcmp(cmd, "get") == 0) {
        cmdGet(arg1);
    } else if (strcmp(cmd, "set") == 0) {
        cmdSet(arg1, arg2, arg3);
    } else if (strcmp(cmd, "i2c") == 0) {
        cmdI2c();
    } else {
        _io.println("ERR: unknown command (try help)");
    }
}

void CliService::cmdHelp()
{
    _io.println("Commands:");
    _io.println("  help");
    _io.println("  get [time|env|bat]");
    _io.println("  set time YYYY-MM-DD HH:MM:SS");
    _io.println("  i2c   (line levels + device scan)");
}

void CliService::cmdI2c()
{
    // Idle bus must read 1/1 (pull-ups). 0 = missing pull-up, short or stuck device.
    char buf[40];
    snprintf(buf, sizeof(buf), "lines: SDA(PB7)=%d SCL(PB6)=%d",
             digitalRead(cfg::kI2cSdaPin), digitalRead(cfg::kI2cSclPin));
    _io.println(buf);

    _io.print("devices:");
    uint8_t found = 0;
    for (uint8_t addr = 0x08; addr < 0x78; ++addr) {
        if (_bus.probe(addr)) {
            snprintf(buf, sizeof(buf), " 0x%02X", addr);
            _io.print(buf);
            ++found;
        }
    }
    _io.println(found ? "" : " none");
    _io.println("expected: 0x3C OLED, 0x76/0x77 BME280, 0x68 DS1307 (+0x50 EEPROM)");
}

void CliService::cmdGet(const char* what)
{
    const SystemSnapshot s = _state.snapshot();
    if (what == nullptr) {
        printTime(s.clock);
        printEnv(s.env);
        printBattery(s.battery);
    } else if (strcmp(what, "time") == 0) {
        printTime(s.clock);
    } else if (strcmp(what, "env") == 0) {
        printEnv(s.env);
    } else if (strcmp(what, "bat") == 0) {
        printBattery(s.battery);
    } else {
        _io.println("ERR: unknown field (time|env|bat)");
    }
}

void CliService::cmdSet(const char* name, const char* arg1, const char* arg2)
{
    if (name == nullptr || strcmp(name, "time") != 0) {
        _io.println("ERR: usage: set time YYYY-MM-DD HH:MM:SS");
        return;
    }

    DateTime dt;
    if (!datetime::parse(arg1, arg2, dt)) {
        _io.println("ERR: bad date/time, expected YYYY-MM-DD HH:MM:SS (2000..2099)");
        return;
    }
    if (!_state.snapshot().clock.present) {
        _io.println("ERR: RTC not found");
        return;
    }
    if (!_clock.setDateTime(dt)) {
        _io.println("ERR: RTC write failed");
        return;
    }

    _io.print("OK ");
    ClockReading clock;
    clock.present = clock.valid = true;
    clock.time = dt;
    printTime(clock);
}

void CliService::printTime(const ClockReading& clock)
{
    if (!clock.present) {
        _io.println("time = RTC not found");
        return;
    }
    if (!clock.valid) {
        _io.println("time = not set");
        return;
    }
    char date[12];
    char time[10];
    char buf[40];
    datetime::formatDate(clock.time, date, sizeof(date));
    datetime::formatTime(clock.time, time, sizeof(time));
    snprintf(buf, sizeof(buf), "time = %s %s %s", date, time, datetime::dayName(clock.time.dayOfWeek));
    _io.println(buf);
}

void CliService::printEnv(const EnvReading& env)
{
    if (!env.valid) {
        _io.println("env  = BME280 not found");
        return;
    }
    char buf[48];
    const long t = env.temperature_cC;
    const long tAbs = t < 0 ? -t : t;
    snprintf(buf, sizeof(buf), "temp = %s%ld.%02ld C", t < 0 ? "-" : "", tAbs / 100, tAbs % 100);
    _io.println(buf);

    snprintf(buf, sizeof(buf), "hum  = %lu.%02lu %%",
             static_cast<unsigned long>(env.humidity_cPct / 100),
             static_cast<unsigned long>(env.humidity_cPct % 100));
    _io.println(buf);

    snprintf(buf, sizeof(buf), "pres = %lu.%02lu hPa",
             static_cast<unsigned long>(env.pressure_Pa / 100),
             static_cast<unsigned long>(env.pressure_Pa % 100));
    _io.println(buf);
}

void CliService::printBattery(const BatteryReading& battery)
{
    if (!battery.valid) {
        _io.println("bat  = n/a");
        return;
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "bat  = %u %% (%u mV)",
             static_cast<unsigned>(battery.percent), static_cast<unsigned>(battery.millivolts));
    _io.println(buf);
}
