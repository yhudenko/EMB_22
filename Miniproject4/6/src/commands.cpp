#include "commands.hpp"
#include "helpers.hpp"

namespace
{
    commands::Dependencies deps{};

    void printIfRtcModuleMissing()
    {
        if (deps.rtc != nullptr && deps.rtc->getStatus() != rtc::Status::CONNECTED)
        {
            ESP_LOGW("CMD", "RTC not detected. Using system time (may be out of sync):");
        }
    }

    void printIfMeteoModuleMissing()
    {
        if (deps.meteo->getStatus() != meteo::Status::CONNECTED)
        {
            ESP_LOGE("CMD", "Meteo module is not connected. You cannot get any meteo data!");
        }
    }

    void printIfLightModuleMissing()
    {
        if (deps.light->getStatus() != light::Status::CONNECTED)
        {
            ESP_LOGE("CMD", "Lightness module is not connected. You cannot get any meteo data!");
        }
    }

    void printDateTime()
    {
        time_t currentTime;
        time(&currentTime);
        tm timeInfo = {};
        localtime_r(&currentTime, &timeInfo);
        const uint8_t day = static_cast<uint8_t>(timeInfo.tm_mday);
        const uint8_t month = static_cast<uint8_t>(timeInfo.tm_mon + 1);
        const uint16_t year = static_cast<uint16_t>(timeInfo.tm_year + 2000 - 100);
        const uint8_t hours = static_cast<uint8_t>(timeInfo.tm_hour);
        const uint8_t minutes = static_cast<uint8_t>(timeInfo.tm_min);
        const uint8_t seconds = static_cast<uint8_t>(timeInfo.tm_sec);
        ESP_LOGI("CMD", "DateTime: %d-%02u-%02u %02u:%02u:%02u", year, month, day, hours, minutes, seconds);
    }

    void printTemperature()
    {
        if (deps.meteo->getStatus() != meteo::Status::CONNECTED)
        {
            return;
        }
        int32_t tempScaled = deps.meteo->getTempScaled();
        char sign = tempScaled >= 0 ? '+' : '-';
        uint32_t divider = helpers::pow10_u32(meteoConfig::tempDecimalPlaces);
        int16_t intPart = tempScaled / divider;
        uint16_t fracPart = tempScaled % divider;
        if (meteoConfig::tempDecimalPlaces > 0)
        {
            ESP_LOGI("CMD", "Current temperature is %c%d.%0*u °C", sign, intPart, meteoConfig::tempDecimalPlaces, fracPart);
        }
        else
        {
            ESP_LOGI("CMD", "Current temperature is %c%d °C", sign, intPart);
        }
    }

    void printHumidity()
    {
        if (deps.meteo->getStatus() != meteo::Status::CONNECTED)
        {
            return;
        }

        int32_t humidScaled = deps.meteo->getHumScaled();
        uint32_t divider = helpers::pow10_u32(meteoConfig::humidDecimalPlaces);
        int16_t intPart = humidScaled / divider;
        uint16_t fracPart = humidScaled % divider;
        if (meteoConfig::humidDecimalPlaces > 0)
        {
            ESP_LOGI("CMD", "Current humidity is %d.%0*u %", intPart, meteoConfig::humidDecimalPlaces, fracPart);
        }
        else
        {
            ESP_LOGI("CMD", "Current humidity is %d %", intPart);
        }
    }

    void printPressure()
    {
        if (deps.meteo->getStatus() != meteo::Status::CONNECTED)
        {
            return;
        }

        int32_t presScaled = deps.meteo->getPresScaled();
        uint32_t divider = helpers::pow10_u32(meteoConfig::pressureDecimalPlaces);
        int16_t intPart = presScaled / divider;
        uint16_t fracPart = presScaled % divider;
        if (meteoConfig::pressureDecimalPlaces > 0)
        {
            ESP_LOGI("CMD", "Current pressure is %d.%0*u mmHg", intPart, meteoConfig::pressureDecimalPlaces, fracPart);
        }
        else
        {
            ESP_LOGI("CMD", "Current pressure is %d mmHg", intPart);
        }
    }

    void printLightness()
    {
        if (deps.light->getStatus() != light::Status::CONNECTED)
        {
            return;
        }

        int32_t value = deps.light->getValue();
        ESP_LOGI("CMD", "Current lightness is %d lux", value);
    }
}

namespace commands
{
    void init(const Dependencies &d)
    {
        deps = d;
    }

    void onUserCommand(console::Command cmd)
    {
        switch (cmd)
        {
        case console::Command::HELP:
        {
            ESP_LOGI("CMD", "You can use the following commands:");
            ESP_LOGI("CMD", "  help\t\t(this message)");
            ESP_LOGI("CMD", "  get_datetime\t(get system date and time)");
            ESP_LOGI("CMD", "  set_datetime\t(set date and time to RTC module)");
            ESP_LOGI("CMD", "  get_temperature\t(get current temperature)");
            ESP_LOGI("CMD", "  get_humidity\t(get current humidity)");
            ESP_LOGI("CMD", "  get_pressure\t(get current pressure)");
            ESP_LOGI("CMD", "  get_lightness\t(get current lightness)");
            ESP_LOGI("CMD", "  get_all\t\t(get all the information)");
        }
        break;
        case console::Command::SET_DATETIME:
        {
            if (deps.rtc->getStatus() != rtc::Status::CONNECTED)
            {
                ESP_LOGE("CMD", "RTC module is not connected. You cannot set date/time!");
                break;
            }
            ESP_LOGI("CMD", "Enter new date and time in the following format: YYYY-MM-DD HH:mm:ss");
            deps.console->setInputMode(console::InputMode::INPUT);
        }
        break;
        case console::Command::GET_DATETIME:
        {
            printIfRtcModuleMissing();
            printDateTime();
        }
        break;
        case console::Command::GET_TEMPERATURE:
        {
            printIfMeteoModuleMissing();
            printTemperature();
        }
        break;
        case console::Command::GET_HUMIDITY:
        {
            printIfMeteoModuleMissing();
            printHumidity();
        }
        break;
        case console::Command::GET_PRESSURE:
        {
            printIfMeteoModuleMissing();
            printPressure();
        }
        break;
        case console::Command::GET_LIGHTNESS:
        {
            printIfLightModuleMissing();
            printLightness();
        }
        break;
        case console::Command::GET_ALL:
        {
            printIfRtcModuleMissing();
            printIfMeteoModuleMissing();
            printIfLightModuleMissing();
            printDateTime();
            printTemperature();
            printHumidity();
            printPressure();
            printLightness();
        }
        break;
        default:
            break;
        }
    }

    void onUserInput(const char *line)
    {
        int y, mo, d, h, mi, s;
        if (sscanf(line, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &s) == 6 &&
            mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h < 24 && mi < 60 && s < 60 && y >= 2000 && y <= 2099)
        {
            deps.rtc->resetAndRun();
            uint8_t timeData[8] = {
                0x00,
                helpers::valueToBcd(s),
                helpers::valueToBcd(mi),
                helpers::valueToBcd(h),
                helpers::valueToBcd(1),
                helpers::valueToBcd(d),
                helpers::valueToBcd(mo),
                helpers::valueToBcd(y - 2000),
            };
            deps.rtc->setTime(timeData);
            deps.rtc->update();
            deps.rtc->syncSystemTime();
        }
        else
        {
            ESP_LOGE("CMD", "Invalid format for the date/time: YYYY-MM-DD HH:mm:ss");
        }
    }
}