#include "Ds1307.h"

namespace {
// Регістри DS1307
constexpr uint8_t REG_SECONDS = 0x00;  // біт 7 = CH (clock halt)
constexpr uint8_t REG_MINUTES = 0x01;
constexpr uint8_t REG_HOURS = 0x02;  // біт 6 = формат 12/24 год
constexpr uint8_t REG_WEEKDAY = 0x03;
constexpr uint8_t REG_DAY = 0x04;
constexpr uint8_t REG_MONTH = 0x05;
constexpr uint8_t REG_YEAR = 0x06;
constexpr uint8_t REG_COUNT = 7;  // регістри 0x00..0x06

// Маски й прапорці
constexpr uint8_t FLAG_CH = 0x80;  // 1 = осцилятор зупинений
constexpr uint8_t MASK_SECONDS = 0x7F;
constexpr uint8_t MASK_MINUTES = 0x7F;
constexpr uint8_t FLAG_12H = 0x40;  // 1 = 12-годинний формат
constexpr uint8_t MASK_HOURS12 = 0x1F;
constexpr uint8_t MASK_HOURS24 = 0x3F;
constexpr uint8_t MASK_DAY = 0x3F;
constexpr uint8_t MASK_MONTH = 0x1F;

constexpr uint16_t YEAR_BASE = DateTime::MIN_YEAR;  // регістр року DS1307 зберігає 0..99
static_assert(DateTime::MAX_YEAR - DateTime::MIN_YEAR == 99, "DS1307 вміщає лише дворозрядний рік");
}  // namespace

bool Ds1307::readRegs(uint8_t reg, uint8_t* buf, uint8_t len)
{
    wire.beginTransmission(addr);
    wire.write(reg);
    if (wire.endTransmission(false) != 0) {
        return false;
    }
    if (wire.requestFrom(addr, len) != len) {
        return false;
    }
    for (uint8_t i = 0; i < len; i++) {
        buf[i] = wire.read();
    }
    return true;
}

bool Ds1307::writeRegs(uint8_t reg, const uint8_t* buf, uint8_t len)
{
    wire.beginTransmission(addr);
    wire.write(reg);
    for (uint8_t i = 0; i < len; i++) {
        wire.write(buf[i]);
    }
    return wire.endTransmission() == 0;
}

bool Ds1307::isRunning()
{
    uint8_t sec;
    if (!readRegs(REG_SECONDS, &sec, 1)) {
        return false;
    }
    return !(sec & FLAG_CH);
}

bool Ds1307::begin()
{
    uint8_t sec;
    if (!readRegs(REG_SECONDS, &sec, 1)) {
        return false;  // пристрою немає на шині
    }
    if (sec & FLAG_CH) {  // осцилятор зупинений
        sec &= (uint8_t)~FLAG_CH;
        writeRegs(REG_SECONDS, &sec, 1);
    }
    return true;
}

bool Ds1307::read(DateTime& out)
{
    uint8_t r[REG_COUNT];
    if (!readRegs(REG_SECONDS, r, REG_COUNT)) {
        return false;
    }

    out.second = bcd2dec(r[REG_SECONDS] & MASK_SECONDS);
    out.minute = bcd2dec(r[REG_MINUTES] & MASK_MINUTES);
    out.hour = (r[REG_HOURS] & FLAG_12H) ? bcd2dec(r[REG_HOURS] & MASK_HOURS12) : bcd2dec(r[REG_HOURS] & MASK_HOURS24);
    out.day = bcd2dec(r[REG_DAY] & MASK_DAY);
    out.month = bcd2dec(r[REG_MONTH] & MASK_MONTH);
    out.year = YEAR_BASE + bcd2dec(r[REG_YEAR]);
    out.weekday = DateTime::calcWeekday(out.year, out.month, out.day);
    return true;
}

bool Ds1307::write(const DateTime& dt)
{
    uint8_t r[REG_COUNT];
    r[REG_SECONDS] = dec2bcd(dt.second) & MASK_SECONDS;  // CH = 0, осцилятор іде
    r[REG_MINUTES] = dec2bcd(dt.minute);
    r[REG_HOURS] = dec2bcd(dt.hour);  // 24-годинний формат
    r[REG_WEEKDAY] = dt.weekday;
    r[REG_DAY] = dec2bcd(dt.day);
    r[REG_MONTH] = dec2bcd(dt.month);
    r[REG_YEAR] = dec2bcd(dt.year - YEAR_BASE);
    return writeRegs(REG_SECONDS, r, REG_COUNT);
}
