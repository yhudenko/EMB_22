#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>

// Піни I2C для ESP32-S3
#define I2C_SDA 8
#define I2C_SCL 9

// Налаштування дисплея SSD1306 (128x64)
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

// Адреса BME280 (зазвичай 0x76 або 0x77)
#define BME280_ADDRESS 0x76

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
Adafruit_BME280 bme;

// Таймер опитування та оновлення екрана
unsigned long previousSensorMillis = 0;
const unsigned long sensorInterval = 1000; // Оновлення 1 раз/сек

// Змінні для збереження показників BME280
float temperature = 0.0;
float humidity = 0.0;
float pressure = 0.0;

// Прототипи функцій
void initHardware();
void readBME280();
void updateDisplay();
void drawFrame();

void setup() {
  Serial.begin(115200);
  initHardware();
  
  // Перше зчитування та вивід при старті
  readBME280();
  updateDisplay();
}

void loop() {
  unsigned long currentMillis = millis();

  // Опитування датчика та оновлення екрана раз на 1000 мс
  if (currentMillis - previousSensorMillis >= sensorInterval) {
    previousSensorMillis = currentMillis;
    readBME280();
    updateDisplay();
  }
}

// Ініціалізація дисплея та BME280
void initHardware() {
  Wire.begin(I2C_SDA, I2C_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("Помилка ініціалізації SSD1306!"));
    while (true) { delay(100); }
  }

  if (!bme.begin(BME280_ADDRESS, &Wire)) {
    Serial.println(F("Помилка ініціалізації BME280!"));
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(22, 28);
    display.println(F("BME280 Error!"));
    display.display();
    while (true) { delay(100); }
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.display();
}

// Зчитування даних з BME280
void readBME280() {
  temperature = bme.readTemperature();
  humidity = bme.readHumidity();
  pressure = bme.readPressure() / 100.0F; // Переведення в гПа (hPa)
}

// Малювання рамки та розділювальних ліній
void drawFrame() {
  // Зовнішня рамка із закругленими кутами
  display.drawRoundRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 4, SSD1306_WHITE);
  
  // Горизонтальні розділювальні лінії на 3 рівні секції
  display.drawFastHLine(0, 21, SCREEN_WIDTH, SSD1306_WHITE);
  display.drawFastHLine(0, 43, SCREEN_WIDTH, SSD1306_WHITE);
  
  // Вертикальна лінія, що відокремлює мітки (T, H, P) від значень
  display.drawFastVLine(28, 0, SCREEN_HEIGHT, SSD1306_WHITE);
}

// Вивід показників на екран
void updateDisplay() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Малюємо сітку інтерфейсу
  drawFrame();

  // --- Секція 1: Температура ---
  display.setTextSize(2);
  display.setCursor(9, 4);
  display.print(F("T"));

  display.setCursor(36, 4);
  display.print(temperature, 1);
  // Малюємо значок градуса (коло) та літеру C
  int16_t degX = display.getCursorX() + 3;
  display.drawCircle(degX, 6, 2, SSD1306_WHITE);
  display.setCursor(degX + 5, 4);
  display.print(F("C"));

  // --- Секція 2: Вологість ---
  display.setCursor(9, 25);
  display.print(F("H"));

  display.setCursor(36, 25);
  display.print(humidity, 1);
  display.print(F(" %"));

  // --- Секція 3: Тиск ---
  display.setCursor(9, 46);
  display.print(F("P"));

  display.setCursor(36, 46);
  display.print(pressure, 0);
  display.setTextSize(1);
  display.setCursor(display.getCursorX() + 4, 52);
  display.print(F("hPa"));

  display.display();
}
