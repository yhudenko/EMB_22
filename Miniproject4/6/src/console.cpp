#include "console.hpp"
#include "freertos/FreeRTOS.h"
#include <cstdio>
#include <cstring>
#include <iterator>

namespace console
{
    void ConsoleHandler::init()
    {
        log_.i("== init() ==");
        if (xTaskCreate(readUserInputTask, "console_read", 3072, this, 5, nullptr) != pdPASS)
        {
            log_.e("Error while running task.");
            abort();
        }
    }

    void ConsoleHandler::readUserInputTask(void *pvParams)
    {
        auto *self = static_cast<ConsoleHandler *>(pvParams);
        if (self)
        {
            self->readUserInputLoop();
        }
        vTaskDelete(NULL);
    }

    void ConsoleHandler::readUserInputLoop()
    {
        char line[LINE_BUFFER_SIZE];
        size_t index = 0;

        while (true)
        {
            const int ch = std::fgetc(stdin);
            if (ch == EOF)
            {
                std::clearerr(stdin);
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }

            if (ch == '\r' || ch == '\n')
            {
                std::printf("\r\n");
                std::fflush(stdout);
                line[index] = '\0';
                handleConsoleLine(line);
                index = 0;
                continue;
            }

            if ((ch == '\b' || ch == 0x7F) && index > 0)
            {
                index--;
                std::printf("\b \b");
                std::fflush(stdout);
                continue;
            }

            if (index < LINE_BUFFER_SIZE - 1 && ch >= ' ')
            {
                line[index++] = static_cast<char>(ch);
                std::putchar(ch);
                std::fflush(stdout);
            }
        }
    }

    void ConsoleHandler::setInputMode(InputMode mode)
    {
        inputMode_ = mode;
    }

    void ConsoleHandler::setCallbackOnCommand(CommandCallback cb)
    {
        callbackOnCommand_ = cb;
    }

    void ConsoleHandler::setCallbackOnInput(InputCallback cb)
    {
        callbackOnInput_ = cb;
    }

    void ConsoleHandler::handleConsoleLine(char *line)
    {
        line[std::strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0')
        {
            return;
        }

        if (inputMode_ == InputMode::INPUT)
        {
            if (callbackOnInput_)
            {
                callbackOnInput_(line);
            }
            inputMode_ = InputMode::COMMAND;
            return;
        }

        Command cmd = parseCommand(line);
        if (cmd == Command::UNKNOWN)
        {
            log_.e("Unknown command %s", line);
            return;
        }
        if (callbackOnCommand_)
        {
            callbackOnCommand_(cmd);
        }
    }

    Command ConsoleHandler::parseCommand(const char *line)
    {
        if (line == nullptr)
        {
            return Command::UNKNOWN;
        }

        for (size_t i = 0; i < std::size(COMMAND_TABLE); ++i)
        {
            if (std::strcmp(line, COMMAND_TABLE[i].name) == 0)
            {
                return COMMAND_TABLE[i].command;
            }
        }
        return Command::UNKNOWN;
    }
}