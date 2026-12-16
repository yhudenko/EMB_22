// Екран SSD1306 (U8g2): підписи один раз, далі лише змінені числа.
// Екрана немає: консоль працює далі, повернули: ініціалізується сам
#pragma once
#include <stdint.h>
#include "config.hpp"
#include "sensor.hpp"

class Screen {
public:
    void showReading(const Reading &r);
    void showMessage(const char *line1, const char *line2);

private:
    enum class Mode : uint8_t { Unknown, Message, Values };

    bool ready();
    void drawLabels();
    void drawValue(uint8_t row, const char *text);

    Mode mode_ = Mode::Unknown;
    const char *shownMessage_ = nullptr;
    char shownValues_[Config::ROW_COUNT][16] = {};
};
