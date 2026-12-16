// include/log.hpp
#pragma once

#include <stdio.h>
#include <utility>
#include "esp_log.h"

namespace logger
{

    enum class LogLevel
    {
        ALL,
        ERRORS,
        SILENT
    };

    class Logger
    {
    public:
        constexpr Logger(const char *tag, LogLevel level)
            : tag_(tag), level_(level) {}

        void i(const char *msg) const
        {
            if (level_ != LogLevel::ALL)
            {
                return;
            }
            esp_log_write(ESP_LOG_INFO, tag_, "I (%lu) %s: %s\n", (unsigned long)esp_log_timestamp(), tag_, msg);
        }

        template <typename... Args>
        void i(const char *fmt, Args &&...args) const
        {
            if (level_ != LogLevel::ALL)
            {
                return;
            }
            char buf[256];
            snprintf(buf, sizeof(buf), fmt, std::forward<Args>(args)...);
            esp_log_write(ESP_LOG_INFO, tag_, "I (%lu) %s: %s\n", (unsigned long)esp_log_timestamp(), tag_, buf);
        }

        void e(const char *msg) const
        {
            if (level_ == LogLevel::SILENT)
            {
                return;
            }
            esp_log_write(ESP_LOG_ERROR, tag_, "E (%lu) %s: %s\n", (unsigned long)esp_log_timestamp(), tag_, msg);
        }

        template <typename... Args>
        void e(const char *fmt, Args &&...args) const
        {
            if (level_ == LogLevel::SILENT)
            {
                return;
            }
            char buf[256];
            snprintf(buf, sizeof(buf), fmt, std::forward<Args>(args)...);
            esp_log_write(ESP_LOG_ERROR, tag_, "E (%lu) %s: %s\n", (unsigned long)esp_log_timestamp(), tag_, buf);
        }

        void i_always(const char *msg) const
        {
            esp_log_write(ESP_LOG_INFO, tag_, "I (%lu) %s: %s\n", (unsigned long)esp_log_timestamp(), tag_, msg);
        }

        template <typename... Args>
        void i_always(const char *fmt, Args &&...args) const
        {
            char buf[256];
            snprintf(buf, sizeof(buf), fmt, std::forward<Args>(args)...);
            esp_log_write(ESP_LOG_INFO, tag_, "I (%lu) %s: %s\n", (unsigned long)esp_log_timestamp(), tag_, buf);
        }

    private:
        const char *tag_;
        LogLevel level_;
    };
} // log