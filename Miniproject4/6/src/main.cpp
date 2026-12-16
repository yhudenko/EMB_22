#include "config.hpp"
#include "driver/uart.h"
#include "button.hpp"
#include "led.hpp"
#include "uart.hpp"
#include "esp_log.h"
#include "config.hpp"
#include "i2c.hpp"
#include "screen.hpp"
#include "dashboard.hpp"
#include "meteo.hpp"
#include "light.hpp"
#include "rtc.hpp"
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include <time.h>
#include <sys/time.h>
#include <cstdlib>
#include "console.hpp"
#include "commands.hpp"
#include "logger.hpp"

namespace
{
    inline logger::Logger log_{"MAIN", logger::LogLevel::ERRORS};

    button::ButtonHandler buttonHandler;
    led::LedHandler ledHandle;
    uart::UartHandler uartHandler;
    meteo::MeteoConfig meteoHandlerConfig = {
        .tempDecimalPlaces = 1,
        .humidDecimalPlaces = 1,
        .pressureDecimalPlaces = 0,
    };
    meteo::MeteoHandler meteoHandler;
    light::LightHandler lightHandler;
    i2c::I2CHandler i2cHandler;
    rtc::RTCHandler rtcHandler;
    screen::ScreenHandler screenHandler;

    dashboard::Handles dashboardHandles;
    console::ConsoleHandler consoleHandler;

    // Час останньої команди RGB від STM. Після RGB_IDLE_TIMEOUT_MS без
    // нових команд показуємо секцію meteo замість RGB-сегмента.
    constexpr uint32_t RGB_IDLE_TIMEOUT_MS = 1000;
    uint64_t lastRgbCommandTime = 0;

    void onSTMCommand(uart::RxCommand cmd)
    {
        log_.i("== onSTMCommand ==");

        switch (cmd.type)
        {
        case uart::CommandType::OFF:
            ledHandle.turnOff();
            break;
        case uart::CommandType::ON:
            ledHandle.turnOn();
            break;
        case uart::CommandType::R:
            ledHandle.setColor(led::Color::Red, cmd.value);
            break;
        case uart::CommandType::G:
            ledHandle.setColor(led::Color::Green, cmd.value);
            break;
        case uart::CommandType::B:
            ledHandle.setColor(led::Color::Blue, cmd.value);
            break;
        default:
            break;
        }

        // RGB-сегмент показуємо лише коли LED увімкнений: якщо LED вимкнено,
        // на екрані лишається звичайна секція meteo.
        if (ledHandle.isOn())
        {
            lastRgbCommandTime = esp_timer_get_time() / 1000;
            dashboard::showRgbSection(screenHandler, dashboardHandles,
                                      ledHandle.getRed(), ledHandle.getGreen(), ledHandle.getBlue());
        }
        else if (dashboard::isRgbSectionVisible())
        {
            // LED вимкнули - одразу повертаємо секцію meteo.
            dashboard::showMeteoSection(screenHandler, dashboardHandles);
        }
        screenHandler.sendUpdates();
    }

    void onButtonPress(void *arg, void *data)
    {
        uartHandler.sendCommandToQueue(uart::TxCommand::ButtonPress);
    }

    void OnButtonRelease(void *arg, void *data)
    {
        uartHandler.sendCommandToQueue(uart::TxCommand::ButtonRelease);
    }

    void updateMeteo(void *pvParams)
    {
        // Роздільники для цілої та дробової частини. Вони узгоджені з
        // конфігом модуля, щоб значення завжди розбивались однаково.
        const int32_t tempDivider = static_cast<int32_t>(helpers::pow10_u32(meteoConfig::tempDecimalPlaces));
        const int32_t humidDivider = static_cast<int32_t>(helpers::pow10_u32(meteoConfig::humidDecimalPlaces));

        while (true)
        {
            const bool meteoConnected = meteoHandler.getStatus() == meteo::Status::CONNECTED;

            const int32_t temp = meteoHandler.getTempScaled();
            const uint32_t hum = meteoHandler.getHumScaled();
            const uint32_t pres = meteoHandler.getPresScaled();

            // Секцією meteo керує dashboard: він сам вирішує, що показувати
            // (значення чи повідомлення про відсутність модуля) і тримає
            // останні значення, щоб відновити їх після RGB-сегмента.
            // Перемальовується тільки те, що змінилося.
            dashboard::updateMeteoSection(screenHandler, dashboardHandles,
                                          temp / tempDivider,
                                          static_cast<uint16_t>(std::abs(temp % tempDivider)),
                                          static_cast<int32_t>(hum / humidDivider),
                                          static_cast<uint16_t>(hum % humidDivider),
                                          static_cast<int32_t>(pres), meteoConnected);

            screenHandler.sendUpdates();

            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    void updateDateTime(void *pvParams)
    {
        struct CurrentValue
        {
            uint8_t day = 0;
            uint8_t month = 0;
            uint8_t year = 0;
            uint8_t hours = 0;
            uint8_t minutes = 0;
            uint8_t seconds = 0;
        };
        CurrentValue currentValue;
        bool isFirstRun = true;
        bool rtcAvailable = false;
        while (true)
        {
            // Читаємо час з RTC: цим же оновлюється стан підключення модуля.
            rtcHandler.update();
            const bool rtcConnected = rtcHandler.getStatus() == rtc::Status::CONNECTED;

            // Системний час синхронізується з RTC лише один раз - коли модуль
            // з'явився, а час ще не було встановлено (вручну або з RTC).
            if (rtcConnected && !rtcHandler.isSystemTimeSet())
            {
                rtcHandler.syncSystemTime();
            }

            time_t currentTime;
            time(&currentTime);
            tm timeInfo = {};
            localtime_r(&currentTime, &timeInfo);

            // Дата в форматі, який використовує dashboard.
            const uint8_t day = static_cast<uint8_t>(timeInfo.tm_mday);
            const uint8_t month = static_cast<uint8_t>(timeInfo.tm_mon + 1);
            const uint8_t year = static_cast<uint8_t>(timeInfo.tm_year - 100);

            const bool dateChanged = (day != currentValue.day ||
                                      month != currentValue.month ||
                                      year != currentValue.year);

            if (isFirstRun || rtcConnected != rtcAvailable || (rtcAvailable && dateChanged))
            {
                rtcAvailable = rtcConnected;
                currentValue.day = day;
                currentValue.month = month;
                currentValue.year = year;
                dashboard::updateDateSection(screenHandler, dashboardHandles,
                                             currentValue.day,
                                             currentValue.month,
                                             currentValue.year,
                                             rtcAvailable);
            }

            if (timeInfo.tm_hour != currentValue.hours || isFirstRun)
            {
                currentValue.hours = static_cast<uint8_t>(timeInfo.tm_hour);
                screenHandler.updateValueField(dashboardHandles.hours, currentValue.hours, 0);
            }

            if (timeInfo.tm_min != currentValue.minutes || isFirstRun)
            {
                currentValue.minutes = static_cast<uint8_t>(timeInfo.tm_min);
                screenHandler.updateValueField(dashboardHandles.minutes, currentValue.minutes, 0);
            }

            if (timeInfo.tm_sec != currentValue.seconds || isFirstRun)
            {
                currentValue.seconds = static_cast<uint8_t>(timeInfo.tm_sec);
                screenHandler.updateValueField(dashboardHandles.seconds, currentValue.seconds, 0);
            }
            isFirstRun = false;
            screenHandler.sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    // Слідкує за бездіяльністю RGB-керування: через 1 секунду після останньої
    // команди повертаємо на екрані секцію meteo.
    void updateRgbSectionTimeoutTask(void *pvParams)
    {
        while (true)
        {
            const uint64_t now = esp_timer_get_time() / 1000;
            if (dashboard::isRgbSectionVisible() && (now - lastRgbCommandTime) >= RGB_IDLE_TIMEOUT_MS)
            {
                log_.i("RGB idle timeout, returning to meteo section");
                dashboard::showMeteoSection(screenHandler, dashboardHandles);
                screenHandler.sendUpdates();
            }
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    void updateLightValueOnScreenTask(void *pvParams)
    {
        log_.i("== updateLightValueOnScreenTask ==");
        while (true)
        {
            const bool lightConnected = lightHandler.getStatus() == light::Status::CONNECTED;
            const uint32_t lightValue = lightHandler.getValue();

            // Секцією світла керує dashboard: він сам вирішує, що показувати
            // (значення чи повідомлення про відсутність модуля) і оновлює
            // бар. Перемальовується тільки те, що змінилося.
            dashboard::updateLightSection(screenHandler, dashboardHandles, lightValue, lightConnected);

            screenHandler.sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }
} // namespace

void setup()
{
    ledHandle.init();
    i2cHandler.init();

    buttonHandler.init(buttonConfig::pin, buttonConfig::shortPressTimeMs, buttonConfig::activeLevel);
    buttonHandler.setOnPressCallback(&onButtonPress);
    buttonHandler.setOnReleaseCallback(&OnButtonRelease);

    uartHandler.init(uartConfig::rxPin, uartConfig::txPin);
    vTaskDelay(pdMS_TO_TICKS(3000));
    log_.i_always("== SETUP() ==");
    uartHandler.setCallback(&onSTMCommand);

    screenHandler.init(&i2cHandler);
    dashboardHandles = dashboard::init(screenHandler);
    screenHandler.sendUpdates();

    meteoHandler.init(&i2cHandler, meteoHandlerConfig);

    lightHandler.init(&i2cHandler);
    rtcHandler.init(&i2cHandler);
    commands::init({&meteoHandler, &lightHandler, &rtcHandler, &consoleHandler});

    // i2cHandler.scan();

    

    consoleHandler.init();
    consoleHandler.setCallbackOnCommand(&commands::onUserCommand);
    consoleHandler.setCallbackOnInput(&commands::onUserInput);

    rtcHandler.update();

    if (xTaskCreate(&updateMeteo, "UpdateMeteo", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }

    if (xTaskCreate(&updateDateTime, "UpdateTime", 4096, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateLightValueOnScreenTask, "UpdateLightValue", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateRgbSectionTimeoutTask, "RgbTimeout", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
}

void app()
{
}

extern "C" void app_main()
{
    setup();
}