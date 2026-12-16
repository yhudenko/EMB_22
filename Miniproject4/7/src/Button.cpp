#include "Button.h"

void Button::update(uint32_t nowMs)
{
    now = nowMs;  // зберігаємо для heldMs()
    evPressed = evShort = evLong = false;

    const bool raw = (digitalRead(pin) == LOW);
    if (raw != rawLast) {
        rawLast = raw;
        rawChangedAt = nowMs;
    }

    if (raw != down && (nowMs - rawChangedAt) >= debounceMs) {
        down = raw;
        if (down) {
            evPressed = true;
            downSince = nowMs;
            longFired = false;
        }
        else if (!longFired) {
            evShort = true;
        }
    }

    if (down && !longFired && (nowMs - downSince) >= longMs) {
        longFired = true;
        evLong = true;
    }
}