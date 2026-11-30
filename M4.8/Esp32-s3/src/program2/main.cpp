// program2 - BMI160 (модуль GY-BMI160) 6DOF акселерометр + гіроскоп по SPI на ESP32-S3.
// Драйвер написано вручну на рівні регістрів, без бібліотеки, щоб було видно сам SPI-обмін.
//
// Підключення (SPI2/FSPI, ті самі піни, що й у program1):
//   GY-BMI160 VIN -> 3V3        GND -> GND
//   GY-BMI160 CS  -> GPIO10     (CSB; фронт CS перемикає чип з I2C у SPI)
//   GY-BMI160 SDA -> GPIO11     (у режимі SPI це SDI = MOSI)
//   GY-BMI160 SCL -> GPIO12     (у режимі SPI це SCK)
//   GY-BMI160 SAO -> GPIO13     (у режимі SPI це SDO = MISO)
//
// Що робить: перевіряє CHIP_ID, налаштовує акселерометр ±4g і гіроскоп ±500 °/с на 100 Гц,
// калібрує нуль гіроскопа (2 с, датчик не рухати), далі 10 разів на секунду виводить
// прискорення [g], кутову швидкість [°/с], температуру та кути крену/тангажу.

#include <Arduino.h>
#include <SPI.h>

constexpr int PIN_CS   = 10;
constexpr int PIN_MOSI = 11;
constexpr int PIN_SCK  = 12;
constexpr int PIN_MISO = 13;

constexpr uint32_t SPI_FREQ = 8000000;  // BMI160 - максимум 10 МГц
const SPISettings bmiSpi(SPI_FREQ, MSBFIRST, SPI_MODE0);  // BMI160 підтримує режими 0 і 3

// Регістри BMI160 (datasheet, розділ "Register Map")
namespace reg {
constexpr uint8_t CHIP_ID     = 0x00;  // завжди 0xD1
constexpr uint8_t ERR_REG     = 0x02;
constexpr uint8_t PMU_STATUS  = 0x03;  // режим живлення acc [5:4], gyr [3:2]
constexpr uint8_t DATA_GYR_X  = 0x0C;  // 0x0C..0x11 гіроскоп X,Y,Z; 0x12..0x17 акселерометр X,Y,Z
constexpr uint8_t STATUS      = 0x1B;  // bit7 drdy_acc, bit6 drdy_gyr
constexpr uint8_t TEMPERATURE = 0x20;  // 0x20..0x21
constexpr uint8_t ACC_CONF    = 0x40;
constexpr uint8_t ACC_RANGE   = 0x41;
constexpr uint8_t GYR_CONF    = 0x42;
constexpr uint8_t GYR_RANGE   = 0x43;
constexpr uint8_t CMD         = 0x7E;
constexpr uint8_t SPI_DUMMY   = 0x7F;  // фіктивне читання для перемикання в SPI
}  // namespace reg

namespace cmd {
constexpr uint8_t SOFT_RESET = 0xB6;
constexpr uint8_t ACC_NORMAL = 0x11;
constexpr uint8_t GYR_NORMAL = 0x15;
}  // namespace cmd

constexpr uint8_t BMI160_CHIP_ID = 0xD1;
constexpr uint8_t SPI_READ_BIT   = 0x80;  // старший біт адреси: 1 = читання, 0 = запис

constexpr float ACC_LSB_PER_G   = 8192.0f;  // для ±4g
constexpr float GYR_LSB_PER_DPS = 65.6f;    // для ±500 °/с

struct ImuRaw {
  int16_t gx, gy, gz, ax, ay, az;
};

float gyrOffset[3] = {0, 0, 0};

// ---------------------------------------------------------------------------
// Низький рівень SPI
// ---------------------------------------------------------------------------

// Читання len байтів, починаючи з addr. BMI160 сам інкрементує адресу (burst read).
static void bmiRead(uint8_t addr, uint8_t* buf, size_t len) {
  SPI.beginTransaction(bmiSpi);
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(addr | SPI_READ_BIT);  // у відповідь на адресу приходить сміття - ігноруємо
  for (size_t i = 0; i < len; i++) {
    buf[i] = SPI.transfer(0x00);      // шлемо "пусті" байти, щоб отримати дані по MISO
  }
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
}

static uint8_t bmiRead8(uint8_t addr) {
  uint8_t v;
  bmiRead(addr, &v, 1);
  return v;
}

static void bmiWrite8(uint8_t addr, uint8_t val) {
  SPI.beginTransaction(bmiSpi);
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(addr & 0x7F);  // біт 7 = 0 -> запис
  SPI.transfer(val);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
  // Пауза між записами: >= 2 мкс у normal mode, >= 450 мкс у suspend/low-power.
  delayMicroseconds(450);
}

// ---------------------------------------------------------------------------
// BMI160
// ---------------------------------------------------------------------------

static bool bmiInit() {
  // Після подачі живлення BMI160 у режимі I2C. Фронт CS (LOW->HIGH) перемикає його в SPI,
  // тому робимо фіктивне читання регістра 0x7F.
  bmiRead8(reg::SPI_DUMMY);

  bmiWrite8(reg::CMD, cmd::SOFT_RESET);
  delay(10);
  bmiRead8(reg::SPI_DUMMY);  // soft reset повертає інтерфейс в I2C - перемикаємо знову

  uint8_t id = bmiRead8(reg::CHIP_ID);
  Serial.printf("CHIP_ID = 0x%02X (очікується 0x%02X)\n", id, BMI160_CHIP_ID);
  if (id != BMI160_CHIP_ID) return false;

  // Після reset обидва сенсори в suspend. Вмикаємо через регістр команд.
  bmiWrite8(reg::CMD, cmd::ACC_NORMAL);
  delay(5);    // старт акселерометра до 3.8 мс
  bmiWrite8(reg::CMD, cmd::GYR_NORMAL);
  delay(100);  // старт гіроскопа до 80 мс

  bmiWrite8(reg::ACC_CONF, 0x28);   // bwp=normal (0b010), odr=100 Гц (0b1000)
  bmiWrite8(reg::ACC_RANGE, 0x05);  // ±4g
  bmiWrite8(reg::GYR_CONF, 0x28);   // bwp=normal, odr=100 Гц
  bmiWrite8(reg::GYR_RANGE, 0x02);  // ±500 °/с

  uint8_t pmu = bmiRead8(reg::PMU_STATUS);
  uint8_t err = bmiRead8(reg::ERR_REG);
  Serial.printf("PMU_STATUS = 0x%02X (очікується 0x14: acc normal, gyr normal)\n", pmu);
  Serial.printf("ERR_REG    = 0x%02X (очікується 0x00)\n", err);
  return pmu == 0x14 && err == 0;
}

static void bmiWaitDataReady() {
  // drdy_gyr скидається, коли читаємо дані гіроскопа
  while (!(bmiRead8(reg::STATUS) & 0x40)) {
    delayMicroseconds(200);
  }
}

static ImuRaw bmiReadRaw() {
  // Один burst на 12 байтів: гіроскоп + акселерометр з ОДНОГО вимірювання.
  uint8_t b[12];
  bmiRead(reg::DATA_GYR_X, b, sizeof(b));
  auto s16 = [&](int i) { return (int16_t)(b[i] | (b[i + 1] << 8)); };  // little-endian
  return {s16(0), s16(2), s16(4), s16(6), s16(8), s16(10)};
}

static float bmiReadTemperature() {
  uint8_t b[2];
  bmiRead(reg::TEMPERATURE, b, 2);
  int16_t raw = (int16_t)(b[0] | (b[1] << 8));
  return 23.0f + raw / 512.0f;  // 0x0000 = 23 °C, крок 1/512 K
}

static void calibrateGyro() {
  const int N = 200;  // 2 с при 100 Гц
  Serial.println("Калібрування гіроскопа: не рухайте датчик...");
  long sum[3] = {0, 0, 0};
  for (int i = 0; i < N; i++) {
    bmiWaitDataReady();
    ImuRaw r = bmiReadRaw();
    sum[0] += r.gx;
    sum[1] += r.gy;
    sum[2] += r.gz;
  }
  for (int i = 0; i < 3; i++) gyrOffset[i] = (float)sum[i] / N;
  Serial.printf("Зміщення нуля [LSB]: x=%.1f y=%.1f z=%.1f\n", gyrOffset[0], gyrOffset[1], gyrOffset[2]);
}

static void dumpRawOnce() {
  uint8_t b[12];
  bmiRead(reg::DATA_GYR_X, b, sizeof(b));
  Serial.print("Сирий burst з 0x0C (gx gy gz ax ay az, LSB першим):\n  ");
  for (uint8_t v : b) Serial.printf("%02X ", v);
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nprogram2: BMI160 SPI demo");

  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, -1);  // CS керуємо вручну

  while (!bmiInit()) {
    Serial.println("BMI160 не знайдено / помилка ініціалізації. Перевірте з'єднання. Повтор через 2 с");
    delay(2000);
  }

  dumpRawOnce();
  calibrateGyro();
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last < 100) return;
  last = millis();

  ImuRaw r = bmiReadRaw();
  float ax = r.ax / ACC_LSB_PER_G;
  float ay = r.ay / ACC_LSB_PER_G;
  float az = r.az / ACC_LSB_PER_G;
  float gx = (r.gx - gyrOffset[0]) / GYR_LSB_PER_DPS;
  float gy = (r.gy - gyrOffset[1]) / GYR_LSB_PER_DPS;
  float gz = (r.gz - gyrOffset[2]) / GYR_LSB_PER_DPS;

  // Кути з вектора гравітації (коректні лише в спокої/повільному русі)
  float roll  = atan2f(ay, az) * RAD_TO_DEG;
  float pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;

  Serial.printf("acc[g] %+6.3f %+6.3f %+6.3f | gyr[dps] %+7.2f %+7.2f %+7.2f | T=%5.1fC | roll=%+6.1f pitch=%+6.1f\n",
                ax, ay, az, gx, gy, gz, bmiReadTemperature(), roll, pitch);
}
