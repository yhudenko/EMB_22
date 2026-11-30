// program1 - демо TFT 2.8" 240x320 ILI9341 (SPI) на ESP32-S3.
//
// Підключення (SPI2/FSPI, стандартні IO_MUX піни):
//   LCD VCC  -> 3V3          LCD GND -> GND
//   LCD CS   -> GPIO10       LCD SDI(MOSI) -> GPIO11
//   LCD SCK  -> GPIO12       LCD SDO(MISO) -> GPIO13 (лише для читання ID, можна не підключати)
//   LCD DC   -> GPIO9        LCD RESET     -> GPIO14
//   LCD LED  -> GPIO21 (або напряму на 3V3)
//
// Демо по колу: заливка кольорами (з вимірюванням часу), текст, графічні примітиви,
// анімація м'ячика з лічильником FPS.

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

constexpr int PIN_CS   = 10;
constexpr int PIN_MOSI = 11;
constexpr int PIN_SCK  = 12;
constexpr int PIN_MISO = 13;
constexpr int PIN_DC   = 9;
constexpr int PIN_RST  = 14;
constexpr int PIN_BL   = 21;

constexpr uint32_t SPI_FREQ = 40000000;  // 40 МГц; якщо артефакти - зменшити до 20 МГц

Adafruit_ILI9341 tft(&SPI, PIN_DC, PIN_CS, PIN_RST);

static void printDiagnostics() {
  Serial.printf("Display Power Mode: 0x%02X\n", tft.readcommand8(ILI9341_RDMODE));
  Serial.printf("MADCTL Mode:        0x%02X\n", tft.readcommand8(ILI9341_RDMADCTL));
  Serial.printf("Pixel Format:       0x%02X\n", tft.readcommand8(ILI9341_RDPIXFMT));
  Serial.printf("Self Diagnostic:    0x%02X\n", tft.readcommand8(ILI9341_RDSELFDIAG));
}

static void demoFill() {
  const uint16_t colors[] = {ILI9341_RED, ILI9341_GREEN, ILI9341_BLUE, ILI9341_WHITE, ILI9341_BLACK};
  uint32_t t0 = micros();
  for (uint16_t c : colors) tft.fillScreen(c);
  uint32_t dt = micros() - t0;
  Serial.printf("fillScreen x5: %lu us (%.1f ms/кадр)\n", dt, dt / 5000.0f);
}

static void demoText() {
  tft.fillScreen(ILI9341_BLACK);

  // Кольорові смуги вгорі
  const uint16_t bars[] = {ILI9341_RED, ILI9341_ORANGE, ILI9341_YELLOW, ILI9341_GREEN,
                           ILI9341_CYAN, ILI9341_BLUE, ILI9341_MAGENTA, ILI9341_WHITE};
  const int n = sizeof(bars) / sizeof(bars[0]);
  const int w = tft.width() / n;
  for (int i = 0; i < n; i++) tft.fillRect(i * w, 0, w, 30, bars[i]);

  tft.setCursor(10, 45);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(3);
  tft.println("ESP32-S3");

  tft.setCursor(10, 80);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setTextSize(2);
  tft.println("ILI9341 240x320 SPI");

  tft.setCursor(10, 110);
  tft.setTextColor(ILI9341_GREEN);
  tft.setTextSize(1);
  tft.printf("SPI: %lu MHz\n", SPI_FREQ / 1000000);
  tft.setCursor(10, 125);
  tft.printf("CPU: %lu MHz, heap: %lu B\n", getCpuFrequencyMhz(), ESP.getFreeHeap());
  tft.setCursor(10, 140);
  tft.printf("PSRAM: %lu B\n", ESP.getPsramSize());
  tft.setCursor(10, 155);
  tft.printf("Uptime: %lu s\n", millis() / 1000);

  delay(3000);
}

static void demoShapes() {
  tft.fillScreen(ILI9341_BLACK);
  const int W = tft.width(), H = tft.height();
  uint32_t t0 = millis();

  for (int i = 0; i < 150; i++) {
    uint16_t color = tft.color565(random(256), random(256), random(256));
    int x = random(W), y = random(H);
    switch (random(5)) {
      case 0: tft.drawLine(random(W), random(H), x, y, color); break;
      case 1: tft.drawRect(x, y, random(10, 80), random(10, 60), color); break;
      case 2: tft.fillCircle(x, y, random(5, 30), color); break;
      case 3: tft.drawCircle(x, y, random(5, 40), color); break;
      case 4: tft.fillTriangle(x, y, x + random(-40, 40), y + random(10, 50),
                               x + random(-40, 40), y + random(10, 50), color); break;
    }
  }
  Serial.printf("150 shapes: %lu ms\n", millis() - t0);
  delay(1500);
}

static void demoBall(uint32_t durationMs) {
  const uint16_t BG = ILI9341_NAVY;
  const int R = 12;
  const int top = 20;  // зверху - рядок FPS
  tft.fillScreen(BG);
  tft.fillRect(0, 0, tft.width(), top, ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);  // з фоном - перезаписує старий текст

  float x = tft.width() / 2, y = tft.height() / 2;
  float vx = 3.3f, vy = 2.1f;
  int px = x, py = y;
  uint32_t frames = 0, fpsT0 = millis(), start = millis();

  while (millis() - start < durationMs) {
    x += vx;
    y += vy;
    if (x < R || x > tft.width() - R - 1) { vx = -vx; x += vx; }
    if (y < top + R || y > tft.height() - R - 1) { vy = -vy; y += vy; }

    // fillCircle сам робить startWrite/endWrite. Обгортати його ще раз НЕ можна:
    // на ESP32 beginTransaction() бере нерекурсивний mutex -> deadlock.
    tft.fillCircle(px, py, R, BG);  // стерти старий
    tft.fillCircle((int)x, (int)y, R, ILI9341_ORANGE);
    px = x;
    py = y;

    frames++;
    if (millis() - fpsT0 >= 500) {
      float fps = frames * 1000.0f / (millis() - fpsT0);
      tft.setCursor(4, 2);
      tft.printf("FPS: %5.1f", fps);
      frames = 0;
      fpsT0 = millis();
    }
    delay(5);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nprogram1: ILI9341 demo");

  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);  // підсвітка

  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
  tft.begin(SPI_FREQ);
  tft.setRotation(1);  // альбомна орієнтація 320x240

  printDiagnostics();
  randomSeed(esp_random());
}

void loop() {
  demoFill();
  demoText();
  demoShapes();
  demoBall(8000);
}
