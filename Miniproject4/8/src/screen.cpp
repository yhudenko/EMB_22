#include "screen.hpp"
#include <Arduino.h>
#include <U8g2lib.h>
#include "bus.hpp"

namespace {
    U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

    constexpr const char *LABELS[Config::ROW_COUNT] = {"Темп.", "Волог.", "Тиск"};
    constexpr uint8_t VALUE_X_PX = Config::VALUE_TILE_X * Config::TILE_PX;
    constexpr uint8_t VALUE_TILES_WIDE = Config::SCREEN_TILES_WIDE - Config::VALUE_TILE_X;
    constexpr uint8_t VALUE_WIDTH_PX = Config::SCREEN_WIDTH_PX - VALUE_X_PX;
    constexpr uint8_t ROW_HEIGHT_PX = Config::ROW_TILE_HEIGHT * Config::TILE_PX;

    uint8_t rowTopPx(const uint8_t row) { return Config::ROW_TILE_Y[row] * Config::TILE_PX; }
}

// Перед кожним оновленням: чи екран на шині. Після вимкнення живлення SSD1306 забуває
// налаштування, тому коли він з'являється знову, begin() заново.
bool Screen::ready() {
    if (!busPresent(Config::OLED_ADDRESS)) {
        oled.setI2CAddress(Config::OLED_ADDRESS << 1); // U8g2 хоче адресу, зсунуту на 1
        oled.setBusClock(Config::I2C_HZ);
        if (!oled.begin()) {
            return false;    
        }
        oled.enableUTF8Print();
        oled.setFont(u8g2_font_unifont_t_cyrillic);
        oled.setFontRefHeightAll(); // висота з усіх символів: рядок точно вміщається у 2 клітинки
        oled.setFontPosTop();       // y = верх тексту
        mode_ = Mode::Unknown;
    }
    return true;
}

void Screen::showMessage(const char *line1, const char *line2) {
    if (!ready()) return;
    if (mode_ == Mode::Message && shownMessage_ == line1) return; // те саме вже на екрані

    oled.clearBuffer();
    oled.drawUTF8(0, rowTopPx(0), line1);
    oled.drawUTF8(0, rowTopPx(1), line2);
    oled.sendBuffer();

    mode_ = Mode::Message;
    shownMessage_ = line1;
}

void Screen::drawLabels() {
    oled.clearBuffer();
    for (uint8_t row = 0; row < Config::ROW_COUNT; row++) {
        oled.drawUTF8(0, rowTopPx(row), LABELS[row]);
        shownValues_[row][0] = '\0';
    }
    oled.sendBuffer();
    mode_ = Mode::Values;
}

// Стерти смугу числа, намалювати нове і переслати лише цю смугу:
// 10 × 2 клітинки = 160 байт замість 1024 за весь кадр
void Screen::drawValue(const uint8_t row, const char *text) {
    const uint8_t top = rowTopPx(row);
    oled.setDrawColor(0);
    oled.drawBox(VALUE_X_PX, top, Config::SCREEN_WIDTH_PX - VALUE_X_PX, ROW_HEIGHT_PX);
    oled.setDrawColor(1);

    // Праворуч; ширший за смугу текст ставлю з її лівого краю, щоб x не вийшов за екран
    const uint16_t width = oled.getUTF8Width(text);
    const uint8_t x = width > VALUE_WIDTH_PX ? VALUE_X_PX : Config::SCREEN_WIDTH_PX - width;
    oled.drawUTF8(x, top, text);
    if (row == 0) {
        // знака градуса в кириличному шрифті немає: малий кружок перед «C»
        oled.drawCircle(Config::SCREEN_WIDTH_PX - oled.getUTF8Width("C") - 4, top + 3, 2);
    }

    oled.updateDisplayArea(Config::VALUE_TILE_X, Config::ROW_TILE_Y[row], VALUE_TILES_WIDE,
                           Config::ROW_TILE_HEIGHT);
}

void Screen::showReading(const Reading &r) {
    if (!ready()) return;
    if (mode_ != Mode::Values) drawLabels();

    char text[Config::ROW_COUNT][16];
    snprintf(text[0], sizeof(text[0]), "%.1f C", r.temperatureC);
    snprintf(text[1], sizeof(text[1]), "%.1f %%", r.humidityPct);
    snprintf(text[2], sizeof(text[2]), "%.1f гПа", r.pressureHpa);

    for (uint8_t row = 0; row < Config::ROW_COUNT; row++) {
        if (strcmp(text[row], shownValues_[row]) == 0) continue; // число не змінилось
        drawValue(row, text[row]);
        strcpy(shownValues_[row], text[row]);
    }
}
