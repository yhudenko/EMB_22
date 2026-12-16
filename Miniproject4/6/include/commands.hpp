#pragma once

#include "console.hpp"
#include "meteo.hpp"
#include "light.hpp"
#include "rtc.hpp"

namespace commands
{
    struct Dependencies
    {
        meteo::MeteoHandler *meteo;
        light::LightHandler *light;
        rtc::RTCHandler *rtc;
        console::ConsoleHandler *console;
    };

    void init(const Dependencies &deps);
    void onUserCommand(console::Command cmd);
    void onUserInput(const char *line);
}