#pragma once

#include "screen.hpp"
#include "logger.hpp"

namespace dashboard
{
    // Хендли полів і барів панелі. Використовуються для оновлення показників.
    struct Handles
    {
        screen::ValueHandle temp;
        screen::ValueHandle humid;
        screen::ValueHandle pres;
        screen::ValueHandle light;
        screen::ValueHandle lightBar;
        screen::ValueHandle day;
        screen::ValueHandle month;
        screen::ValueHandle year;
        screen::ValueHandle hours;
        screen::ValueHandle minutes;
        screen::ValueHandle seconds;
        screen::ValueHandle noRtc;

        // Текстові поля секції meteo.
        screen::ValueHandle noMeteo;
        screen::ValueHandle meteoWord;
        screen::ValueHandle meteoData;

        // Одиниця вимірювання освітленості. Одиниця тиску ("mm") статична
        // і малюється разом з іншою статичною графікою, окремого поля не має.
        screen::ValueHandle lightUnit;

        // Текстові поля секції світла.
        screen::ValueHandle noLight;
        screen::ValueHandle lightData;

        // RGB-сегмент: підпис зі значенням та бар для кожного кольору.
        screen::ValueHandle redLabel;
        screen::ValueHandle greenLabel;
        screen::ValueHandle blueLabel;
        screen::ValueHandle redBar;
        screen::ValueHandle greenBar;
        screen::ValueHandle blueBar;
    };

    // Малює статичну графіку панелі та створює поля для всіх показників.
    // Повертає хендли створених полів і барів.
    Handles init(screen::ScreenHandler &handler);

    // Оновлює секцію дати. Якщо rtcAvailable == false, замість дати
    // показується повідомлення про відсутність модуля RTC.
    void updateDateSection(screen::ScreenHandler &handler, Handles &handles,
                           uint8_t day, uint8_t month, uint8_t year, bool rtcAvailable);

    // Оновлює секцію meteo. Якщо meteoAvailable == false, замість значень
    // показується повідомлення про відсутність модуля.
    void updateMeteoSection(screen::ScreenHandler &handler, Handles &handles,
                            int32_t tempIntPart, uint16_t tempFracPart,
                            int32_t humidIntPart, uint16_t humidFracPart,
                            int32_t presIntPart, bool meteoAvailable);

    // Оновлює секцію світла. Якщо lightAvailable == false, замість значення
    // та одиниці вимірювання показується повідомлення про відсутність модуля.
    void updateLightSection(screen::ScreenHandler &handler, Handles &handles,
                            uint32_t lightValue, bool lightAvailable);

    // Показує RGB-сегмент замість секції meteo.
    void showRgbSection(screen::ScreenHandler &handler, Handles &handles,
                        uint8_t red, uint8_t green, uint8_t blue);

    // Повертає секцію meteo на місце (RGB-сегмент ховається).
    void showMeteoSection(screen::ScreenHandler &handler, Handles &handles);

    // Чи зараз показується RGB-сегмент.
    bool isRgbSectionVisible();
} // namespace dashboard
