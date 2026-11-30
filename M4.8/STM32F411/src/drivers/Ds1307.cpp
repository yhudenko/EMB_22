#include "drivers/Ds1307.h"

namespace {

constexpr uint8_t kRegSeconds = 0x00;  // 7 time registers: sec, min, hour, dow, day, month, year
constexpr uint8_t kClockHaltBit = 0x80;
constexpr uint8_t kHour12Bit = 0x40;
constexpr uint8_t kPmBit = 0x20;

uint8_t bcdToBin(uint8_t v) { return static_cast<uint8_t>((v >> 4) * 10 + (v & 0x0F)); }
uint8_t binToBcd(uint8_t v) { return static_cast<uint8_t>(((v / 10) << 4) | (v % 10)); }

}  // namespace

bool Ds1307::begin()
{
    uint8_t sec = 0;
    if (!_bus.readReg(kAddress, kRegSeconds, sec)) return false;
    if (sec & kClockHaltBit) {
        return _bus.writeReg(kAddress, kRegSeconds, sec & static_cast<uint8_t>(~kClockHaltBit));
    }
    return true;
}

bool Ds1307::read(DateTime& out)
{
    uint8_t r[7];
    if (!_bus.readRegs(kAddress, kRegSeconds, r, sizeof(r))) return false;

    DateTime dt;
    dt.second = bcdToBin(r[0] & 0x7F);
    dt.minute = bcdToBin(r[1] & 0x7F);
    if (r[2] & kHour12Bit) {
        const uint8_t h = bcdToBin(r[2] & 0x1F) % 12;
        dt.hour = (r[2] & kPmBit) ? h + 12 : h;
    } else {
        dt.hour = bcdToBin(r[2] & 0x3F);
    }
    dt.day = bcdToBin(r[4] & 0x3F);
    dt.month = bcdToBin(r[5] & 0x1F);
    dt.year = static_cast<uint16_t>(2000 + bcdToBin(r[6]));
    if (!datetime::isValid(dt)) return false;

    dt.dayOfWeek = datetime::dayOfWeek(dt.year, dt.month, dt.day);
    out = dt;
    return true;
}

bool Ds1307::write(const DateTime& dt)
{
    if (!datetime::isValid(dt)) return false;

    const uint8_t r[7] = {
        binToBcd(dt.second),  // CH = 0 -> oscillator running
        binToBcd(dt.minute),
        binToBcd(dt.hour),    // bit6 = 0 -> 24-hour mode
        datetime::dayOfWeek(dt.year, dt.month, dt.day),
        binToBcd(dt.day),
        binToBcd(dt.month),
        binToBcd(static_cast<uint8_t>(dt.year - 2000)),
    };
    return _bus.writeRegs(kAddress, kRegSeconds, r, sizeof(r));
}
