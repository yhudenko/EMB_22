#pragma once
#include <Arduino.h>
#include "DateTime.h"

// Простий командний інтерфейс поверх Stream (Serial, USB CDC, будь-який інший).
// Про RTC і датчик нічого не знає: використовує колбеки.
class Console {
  public:
    struct Handlers {
        void (*printStatus)(Print& out);          // GET
        bool (*setDateTime)(const DateTime& dt);  // SET (true = записано)
    };

    Console(Stream& io, const Handlers& handlers) : io(io), handler(handlers) {}

    void begin();
    void poll();

    bool streaming() const
    {
        return stream;
    }

  private:
    void handleLine(char* line);
    void cmdGet();
    void cmdSet(const char* args);
    void cmdStream(const char* args);
    void cmdHelp();

    Stream& io;
    Handlers handler;
    char buf[64];
    uint8_t len = 0;
    bool overflow = false;
    bool stream = false;
};