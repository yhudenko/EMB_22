#pragma once

#include <cstdio>
#include "logger.hpp"

namespace console
{
    enum class Command
    {
        HELP,
        GET_TEMPERATURE,
        GET_PRESSURE,
        GET_HUMIDITY,
        GET_LIGHTNESS,
        GET_DATETIME,
        GET_ALL,
        SET_DATETIME,
        Count,
        UNKNOWN,
    };
    constexpr uint8_t COMMAND_COUNT = static_cast<std::size_t>(Command::Count);
    using CommandCallback = void (*)(Command);
    using InputCallback = void (*)(const char *line);

    struct CommandEntry
    {
        const char *name;
        Command command;
    };

    constexpr CommandEntry COMMAND_TABLE[] = {
        {"help", Command::HELP},
        {"get_temperature", Command::GET_TEMPERATURE},
        {"get_pressure", Command::GET_PRESSURE},
        {"get_humidity", Command::GET_HUMIDITY},
        {"get_lightness", Command::GET_LIGHTNESS},
        {"get_datetime", Command::GET_DATETIME},
        {"get_all", Command::GET_ALL},
        {"set_datetime", Command::SET_DATETIME},
    };

    enum class InputMode
    {
        COMMAND,
        INPUT,
    };

    class ConsoleHandler
    {
    public:
        void init();
        static void readUserInputTask(void *pvParams);
        void readUserInputLoop();
        void setInputMode(InputMode mode);
        void setCallbackOnCommand(CommandCallback cb);
        void setCallbackOnInput(InputCallback cb);

    private:
        static constexpr uint8_t LINE_BUFFER_SIZE = 128;

        void handleConsoleLine(char *line);
        Command parseCommand(const char *line);
        InputMode inputMode_ = InputMode::COMMAND;
        CommandCallback callbackOnCommand_ = nullptr;
        InputCallback callbackOnInput_ = nullptr;
        logger::Logger log_{"CONSOLE", logger::LogLevel::ERRORS};
    };
} // console