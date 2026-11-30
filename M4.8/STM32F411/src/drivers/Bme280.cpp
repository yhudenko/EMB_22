#include "drivers/Bme280.h"

#include <STM32FreeRTOS.h>

namespace {

constexpr uint8_t kChipId = 0x60;

constexpr uint8_t kRegCalibTP = 0x88;  // 26 bytes: T1..P9, (0xA0), H1
constexpr uint8_t kRegChipId = 0xD0;
constexpr uint8_t kRegReset = 0xE0;
constexpr uint8_t kRegCalibH = 0xE1;   // 7 bytes: H2..H6
constexpr uint8_t kRegCtrlHum = 0xF2;
constexpr uint8_t kRegStatus = 0xF3;
constexpr uint8_t kRegCtrlMeas = 0xF4;
constexpr uint8_t kRegConfig = 0xF5;
constexpr uint8_t kRegData = 0xF7;     // 8 bytes: press[3], temp[3], hum[2]

constexpr uint8_t kResetCommand = 0xB6;
constexpr uint8_t kStatusImUpdate = 0x01;
constexpr uint8_t kModeNormal = 0x03;

constexpr int32_t kAdcSkipped20 = 0x80000;  // temperature/pressure disabled or not ready
constexpr int32_t kAdcSkipped16 = 0x8000;   // humidity disabled

uint16_t u16le(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
int16_t s16le(const uint8_t* p) { return static_cast<int16_t>(u16le(p)); }

template <typename E>
uint8_t bits(E e) { return static_cast<uint8_t>(e); }

}  // namespace

bool Bme280::begin(const Settings& settings)
{
    _address = 0;
    const uint8_t candidates[] = {kAddressPrimary, kAddressSecondary};
    for (uint8_t addr : candidates) {
        uint8_t id = 0;
        if (_bus.readReg(addr, kRegChipId, id) && id == kChipId) {
            _address = addr;
            if (configure(settings)) return true;
            _address = 0;
            return false;
        }
    }
    return false;
}

bool Bme280::configure(const Settings& s)
{
    if (!_bus.writeReg(_address, kRegReset, kResetCommand)) return false;
    vTaskDelay(pdMS_TO_TICKS(3));

    // Wait until NVM calibration data is copied to image registers.
    for (uint8_t i = 0;; ++i) {
        uint8_t status = 0;
        if (!_bus.readReg(_address, kRegStatus, status)) return false;
        if ((status & kStatusImUpdate) == 0) break;
        if (i >= 10) return false;
        vTaskDelay(pdMS_TO_TICKS(1));
    }

    if (!readCalibration()) return false;

    // ctrl_hum takes effect only after a write to ctrl_meas.
    const uint8_t ctrlHum = bits(s.humidity);
    const uint8_t config = static_cast<uint8_t>((bits(s.standby) << 5) | (bits(s.filter) << 2));
    const uint8_t ctrlMeas =
        static_cast<uint8_t>((bits(s.temperature) << 5) | (bits(s.pressure) << 2) | kModeNormal);

    if (!_bus.writeReg(_address, kRegCtrlHum, ctrlHum) ||
        !_bus.writeReg(_address, kRegConfig, config) ||
        !_bus.writeReg(_address, kRegCtrlMeas, ctrlMeas)) {
        return false;
    }

    // Let the first conversion finish (max ~50 ms with x16 oversampling).
    vTaskDelay(pdMS_TO_TICKS(100));
    return true;
}

bool Bme280::readCalibration()
{
    uint8_t a[26];
    uint8_t b[7];
    if (!_bus.readRegs(_address, kRegCalibTP, a, sizeof(a)) ||
        !_bus.readRegs(_address, kRegCalibH, b, sizeof(b))) {
        return false;
    }

    _cal.T1 = u16le(&a[0]);
    _cal.T2 = s16le(&a[2]);
    _cal.T3 = s16le(&a[4]);
    _cal.P1 = u16le(&a[6]);
    _cal.P2 = s16le(&a[8]);
    _cal.P3 = s16le(&a[10]);
    _cal.P4 = s16le(&a[12]);
    _cal.P5 = s16le(&a[14]);
    _cal.P6 = s16le(&a[16]);
    _cal.P7 = s16le(&a[18]);
    _cal.P8 = s16le(&a[20]);
    _cal.P9 = s16le(&a[22]);
    _cal.H1 = a[25];

    _cal.H2 = s16le(&b[0]);
    _cal.H3 = b[2];
    _cal.H4 = static_cast<int16_t>(static_cast<int8_t>(b[3]) * 16 + (b[4] & 0x0F));
    _cal.H5 = static_cast<int16_t>(static_cast<int8_t>(b[5]) * 16 + (b[4] >> 4));
    _cal.H6 = static_cast<int8_t>(b[6]);
    return true;
}

bool Bme280::read(Measurement& out)
{
    if (_address == 0) return false;

    uint8_t d[8];
    if (!_bus.readRegs(_address, kRegData, d, sizeof(d))) return false;

    const int32_t adcP = static_cast<int32_t>((uint32_t(d[0]) << 12) | (uint32_t(d[1]) << 4) | (d[2] >> 4));
    const int32_t adcT = static_cast<int32_t>((uint32_t(d[3]) << 12) | (uint32_t(d[4]) << 4) | (d[5] >> 4));
    const int32_t adcH = static_cast<int32_t>((uint32_t(d[6]) << 8) | d[7]);
    if (adcT == kAdcSkipped20 || adcP == kAdcSkipped20) return false;

    int32_t tFine = 0;
    out.temperature_cC = compensateTemperature(adcT, tFine);
    out.pressure_Pa = compensatePressure(adcP, tFine) >> 8;
    out.humidity_cPct = (adcH == kAdcSkipped16) ? 0 : (compensateHumidity(adcH, tFine) * 100U) >> 10;
    return true;
}

// ---- Datasheet compensation (BME280 rev 1.6, section 4.2.3) ----

int32_t Bme280::compensateTemperature(int32_t adc, int32_t& tFine) const
{
    const int32_t t1 = _cal.T1;
    const int32_t var1 = (((adc >> 3) - (t1 << 1)) * _cal.T2) >> 11;
    const int32_t var2 = (((((adc >> 4) - t1) * ((adc >> 4) - t1)) >> 12) * _cal.T3) >> 14;
    tFine = var1 + var2;
    return (tFine * 5 + 128) >> 8;
}

uint32_t Bme280::compensatePressure(int32_t adc, int32_t tFine) const
{
    int64_t var1 = static_cast<int64_t>(tFine) - 128000;
    int64_t var2 = var1 * var1 * _cal.P6;
    var2 += var1 * _cal.P5 * (int64_t(1) << 17);
    var2 += int64_t(_cal.P4) * (int64_t(1) << 35);
    var1 = ((var1 * var1 * _cal.P3) >> 8) + var1 * _cal.P2 * (int64_t(1) << 12);
    var1 = ((int64_t(1) << 47) + var1) * _cal.P1 >> 33;
    if (var1 == 0) return 0;  // avoid division by zero

    int64_t p = 1048576 - adc;
    p = ((p << 31) - var2) * 3125 / var1;
    var1 = (int64_t(_cal.P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (int64_t(_cal.P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + int64_t(_cal.P7) * 16;
    return static_cast<uint32_t>(p);
}

uint32_t Bme280::compensateHumidity(int32_t adc, int32_t tFine) const
{
    int32_t v = tFine - 76800;
    const int32_t a = ((adc * 16384) - (int32_t(_cal.H4) * 1048576) - (int32_t(_cal.H5) * v) + 16384) >> 15;
    const int32_t c = ((((v * int32_t(_cal.H6)) >> 10) * (((v * int32_t(_cal.H3)) >> 11) + 32768)) >> 10) + 2097152;
    const int32_t b = (c * int32_t(_cal.H2) + 8192) >> 14;
    v = a * b;
    v -= ((((v >> 15) * (v >> 15)) >> 7) * int32_t(_cal.H1)) >> 4;
    if (v < 0) v = 0;
    if (v > 419430400) v = 419430400;
    return static_cast<uint32_t>(v >> 12);
}
