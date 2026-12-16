#pragma once
#include <U8g2lib.h>

namespace anim {
// Смужка секунд: рамка на всю ширину, заливка пропорційна second (0..59)
void secondsBar(U8G2& d, uint8_t second, int16_t y, int16_t h);

// Рамка на всю ширину з заливкою зсередини; progress обрізається до 0..1
void progressBar(U8G2& d, int16_t y, int16_t h, float progress);

inline bool colonVisible(uint32_t ms)
{
    constexpr uint32_t BLINK_PERIOD_MS = 1000;  // повний цикл миготіння
    return (ms % BLINK_PERIOD_MS) < BLINK_PERIOD_MS / 2;
}
}  // namespace anim
