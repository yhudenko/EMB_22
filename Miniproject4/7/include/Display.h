#pragma once
#include <U8g2lib.h>
#include <Wire.h>
#include "DateTime.h"
#include "DinoGame.h"
#include "EnvData.h"

class ClockDisplay {
  public:
    // Адреса береться з cfg::OLED_ADDR, драйвер не тримає власної копії
    explicit ClockDisplay(TwoWire& wire, uint8_t i2cAddr7bit);

    bool begin();
    void showError(const char* msg);
    void setBusClock(uint32_t hz);

    // Екран годинника; holdProgress 0..1 > 0 показує підказку "Hold to play"
    void render(const DateTime& dt, const EnvData& env, uint32_t nowMs, float holdProgress = 0.0f);

    // Екран гри
    void renderGame(const DinoGame& game);

  private:
    void drawTime(const DateTime& dt, uint32_t nowMs);
    void drawDate(const DateTime& dt);
    void drawEnv(const EnvData& env);
    void drawHoldHint(float progress);

    void drawDino(int16_t x, int16_t y, bool running, uint8_t legFrame, bool dead);
    void drawCactus(int16_t x, uint8_t h);
    void drawCentered(const uint8_t* font, int16_t baseY, const char* text);

    // Повний буфер кадру (1 КБ RAM): гра малює кадр за один прохід
    U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2;
    uint8_t addr;
};
