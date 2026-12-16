#include "Animations.h"
#include "DateTime.h"

namespace anim {
namespace {
constexpr int16_t BAR_BORDER = 1;  // товщина рамки навколо заливки
}  // namespace

void secondsBar(U8G2& d, uint8_t second, int16_t y, int16_t h)
{
    const int16_t w = d.getDisplayWidth();
    d.drawFrame(0, y, w, h);
    const int16_t fill = (int32_t)(w - 2 * BAR_BORDER) * (second + 1) / DateTime::SECONDS_PER_MINUTE;
    if (fill > 0) {
        d.drawBox(BAR_BORDER, y, fill, h);
    }
}

void progressBar(U8G2& d, int16_t y, int16_t h, float progress)
{
    if (progress < 0.0f) {
        progress = 0.0f;
    }
    if (progress > 1.0f) {
        progress = 1.0f;
    }

    const int16_t w = d.getDisplayWidth();
    d.drawFrame(0, y, w, h);
    const int16_t fill = (int16_t)((float)(w - 2 * BAR_BORDER) * progress);
    if (fill > 0) {
        d.drawBox(BAR_BORDER, y + BAR_BORDER, fill, h - 2 * BAR_BORDER);
    }
}

}  // namespace anim
