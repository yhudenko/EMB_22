#pragma once
#include <Arduino.h>

class Button {
  public:
    Button(uint32_t pin, uint32_t longMs, uint32_t debounceMs) : pin(pin), longMs(longMs), debounceMs(debounceMs) {}

    void begin()
    {
        pinMode(pin, INPUT_PULLUP);
    }

    void update(uint32_t nowMs);

    bool pressed() const
    {
        return evPressed;
    }  // щойно натиснута

    bool shortPress() const
    {
        return evShort;
    }  // відпущена до довгого утримання

    bool longPress() const
    {
        return evLong;
    }  // утримується довше longMs (один раз)

    bool isDown() const
    {
        return down;
    }

    // Скільки мс кнопку утримують (0, якщо не натиснута або довге вже спрацювало)
    uint32_t heldMs() const
    {
        return (down && !longFired) ? (now - downSince) : 0;
    }

  private:
    uint32_t pin;
    uint32_t longMs;
    uint32_t debounceMs;
    uint32_t now = 0;
    uint32_t rawChangedAt = 0;
    uint32_t downSince = 0;
    bool rawLast = false;
    bool down = false;
    bool longFired = false;
    bool evPressed = false;
    bool evShort = false;
    bool evLong = false;
};